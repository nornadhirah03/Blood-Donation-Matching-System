#include <iostream>
#include "blood.h"
#include <cppconn/prepared_statement.h>
#include <cppconn/resultset.h>
#include <cppconn/exception.h>
#include <iomanip>
#include <algorithm> // remove
#include <cctype>    // toupper
#include <regex>
#include <string>
using namespace std;
using namespace sql;

static inline string trim(const string& s) {
    size_t start = s.find_first_not_of(" \t\r\n");
    if (start == string::npos) return "";
    size_t end = s.find_last_not_of(" \t\r\n");
    return s.substr(start, end - start + 1);
}

static inline string cleanBloodType(string bt) {
    // remove spaces
    bt.erase(remove(bt.begin(), bt.end(), ' '), bt.end());
    // uppercase
    for (char& c : bt) c = toupper((unsigned char)c);
    return bt;
}

// Helper: validate date YYYY-MM-DD (basic check with regex)
static inline bool looksLikeDate(const string& d) {
    if (d.empty()) return false;
    static const regex date_re(R"(^\d{4}-\d{2}-\d{2}$)");
    return regex_match(d, date_re);
}

static pair<string, string> splitTypeRh(const string& full) {
    string ft = cleanBloodType(trim(full));
    if (ft.size() < 2) return { "","" };
    char last = ft.back();
    if (last != '+' && last != '-') return { "","" };
    string rh(1, last);
    string type = ft.substr(0, ft.size() - 1);
    // Accept only valid types A,B,AB,O
    if (type == "A" || type == "B" || type == "AB" || type == "O")
        return { type, rh };
    // maybe user wrote "0" for O? we ignore that complexity for now
    return { "","" };
}

void Blood::addBloodPack(sql::Connection* con) {
    if (!con) {
        cout << "No DB connection.\n";
        return;
    }

    system("cls");
    cout << "=========== REGISTER BLOOD TO INVENTORY ===========\n";
    cout << "1. Donation from Local Donor\n";
    cout << "2. External Blood Supply\n";
    cout << "Enter choice: ";

    int choice;
    cin >> choice;
    cin.ignore();

    bool isExternal = (choice == 2);
    int donorID = 0;
    int quantity = 0;
    string donationDate;
    string bloodType, rhFactor;

    try {
        if (!isExternal) {
            const int pageSize = 20;
            int page = 0;
            char nav;

            while (true) {
                system("cls");
                cout << "===== SELECT ELIGIBLE DONOR (PAGE " << page + 1 << ") =====\n\n";

                unique_ptr<PreparedStatement> pstmt(
                    con->prepareStatement(
                        "SELECT donorID, donorName, donorBloodType "
                        "FROM donor "
                        "WHERE lastDonation IS NULL OR CURDATE() >= nextDonation "
                        "ORDER BY donorID "
                        "LIMIT ? OFFSET ?"
                    )
                );

                pstmt->setInt(1, pageSize);
                pstmt->setInt(2, page * pageSize);

                unique_ptr<ResultSet> res(pstmt->executeQuery());

                bool hasData = false;
                cout << left << setw(6) << "ID" << setw(22) << "Name" << "Blood\n";
                cout << string(40, '-') << endl;

                while (res->next()) {
                    hasData = true;
                    cout << left
                        << setw(6) << res->getInt("donorID")
                        << setw(22) << res->getString("donorName")
                        << res->getString("donorBloodType") << endl;
                }

                if (!hasData && page > 0) { page--; continue; }

                cout << "\n[S] Select  [N] Next  [P] Prev  [Q] Quit\nChoice: ";
                cin >> nav;
                nav = toupper(nav);

                if (nav == 'N') page++;
                else if (nav == 'P' && page > 0) page--;
                else if (nav == 'Q') return;
                else if (nav == 'S') break;
            }

            cout << "Enter Donor ID: ";
            cin >> donorID;
            cin.ignore();

            unique_ptr<PreparedStatement> dpstmt(
                con->prepareStatement(
                    "SELECT donorBloodType FROM donor WHERE donorID = ?"
                )
            );
            dpstmt->setInt(1, donorID);

            unique_ptr<ResultSet> dres(dpstmt->executeQuery());
            if (!dres->next()) {
                cout << "Donor not found.\n";
                system("pause");
                return;
            }

            auto pr = splitTypeRh(dres->getString("donorBloodType"));
            bloodType = pr.first;
            rhFactor = pr.second;

            cout << "Donation Date (YYYY-MM-DD) or ENTER for today: ";
            getline(cin, donationDate);
            if (!looksLikeDate(donationDate)) donationDate = "";
        }
        else {
            cout << "Blood Type (A/B/AB/O): ";
            getline(cin, bloodType);

            cout << "Rh Factor (+/-): ";
            getline(cin, rhFactor);

            cout << "Received Date (YYYY-MM-DD) or ENTER for today: ";
            getline(cin, donationDate);
            if (!looksLikeDate(donationDate)) donationDate = "";
        }

        cout << "Quantity (number of packs): ";
        cin >> quantity;
        cin.ignore();

        if (quantity <= 0) {
            cout << "Invalid quantity.\n";
            return;
        }

        string sql =
            "INSERT INTO blood (DonorID, Source, BloodType, RhFactor, Quantity, DonationDate, ExpiryDate) "
            "VALUES (?, ?, ?, ?, ?, "
            + string(donationDate == "" ? "CURDATE()" : "?") +
            ", " + string(donationDate == "" ?
                "DATE_ADD(CURDATE(), INTERVAL 42 DAY)" :
                "DATE_ADD(?, INTERVAL 42 DAY)") + ")";

        unique_ptr<PreparedStatement> pstmt(con->prepareStatement(sql));

        int idx = 1;
        if (isExternal)
            pstmt->setNull(idx++, sql::DataType::INTEGER);
        else
            pstmt->setInt(idx++, donorID);

        pstmt->setString(idx++, isExternal ? "External" : "Donor");
        pstmt->setString(idx++, bloodType);
        pstmt->setString(idx++, rhFactor);
        pstmt->setInt(idx++, quantity);

        if (donationDate != "") {
            pstmt->setString(idx++, donationDate);
            pstmt->setString(idx++, donationDate);
        }

        pstmt->executeUpdate();

        unique_ptr<Statement> stmt(con->createStatement());
        unique_ptr<ResultSet> rid(stmt->executeQuery("SELECT LAST_INSERT_ID()"));
        int bloodID = rid->next() ? rid->getInt(1) : 0;

        string packSQL =
            "INSERT INTO bloodpack (BloodID, DonorID, collectionDate, expiryDate, packStatus) "
            "VALUES (?, ?, "
            + string(donationDate == "" ? "CURDATE()" : "?") +
            ", " + string(donationDate == "" ?
                "DATE_ADD(CURDATE(), INTERVAL 42 DAY)" :
                "DATE_ADD(?, INTERVAL 42 DAY)") +
            ", 'Available')";

        unique_ptr<PreparedStatement> packStmt(con->prepareStatement(packSQL));

        for (int i = 0; i < quantity; i++) {
            packStmt->setInt(1, bloodID);
            if (isExternal)
                packStmt->setNull(2, sql::DataType::INTEGER);
            else
                packStmt->setInt(2, donorID);

            if (donationDate != "") {
                packStmt->setString(3, donationDate);
                packStmt->setString(4, donationDate);
            }

            packStmt->executeUpdate();
        }

        if (!isExternal) {
            string usedDate = (donationDate == "" ? "" : donationDate);
            string updateSQL = "UPDATE donor SET totalDonated = totalDonated + ?, ";

            if (usedDate == "") {
                updateSQL += "lastDonation = CURDATE(), nextDonation = DATE_ADD(CURDATE(), INTERVAL 3 MONTH), ";
            }
            else {
                updateSQL += "lastDonation = ?, nextDonation = DATE_ADD(?, INTERVAL 3 MONTH), ";
            }

            updateSQL += "eligibleStatus = 'Not Eligible' WHERE donorID = ?";

            unique_ptr<PreparedStatement> upd(con->prepareStatement(updateSQL));

            int uIdx = 1;
            upd->setInt(uIdx++, quantity);

            if (usedDate != "") {
                upd->setString(uIdx++, usedDate);
                upd->setString(uIdx++, usedDate);
            }

            upd->setInt(uIdx++, donorID);
            upd->executeUpdate();
        }
        cout << "\nSUCCESS: " << quantity << " blood pack(s) added.\n";
        /* =====================================================
                    PROACTIVE MATCH SUGGESTION
           ===================================================== */
        unique_ptr<PreparedStatement> matchStmt(
            con->prepareStatement(
                "SELECT br.RequestID, p.PatientName, br.priority "
                "FROM BloodRequest br "
                "JOIN patient p ON br.PatientID = p.PatientID "
                "WHERE br.status = 'Pending' "
                "AND p.PatientBloodType = ? "
                "AND p.PatientRhesus = ? "
                "ORDER BY "
                "CASE WHEN br.priority = 'Urgent' THEN 1 ELSE 2 END, "
                "br.requestDate ASC "
                "LIMIT 1"
            )
        );

        matchStmt->setString(1, bloodType);
        matchStmt->setString(2, rhFactor);

        unique_ptr<ResultSet> matchRes(matchStmt->executeQuery());

        if (matchRes->next()) {
            cout << "\n==============================================";
            cout << "\n  PROACTIVE MATCH FOUND!";
            cout << "\nPatient : " << matchRes->getString("PatientName");
            cout << "\nRequest : #" << matchRes->getInt("RequestID");
            cout << "\nPriority: " << matchRes->getString("priority");
            cout << "\nAction  : Assign newly added blood packs.";
            cout << "\n==============================================\n";
        }
        else {
            cout << "\n(No pending matching blood requests found.)\n";
        }

    }
    catch (sql::SQLException& e) {
        cout << "SQL ERROR: " << e.what() << endl;
    }
}

void Blood::viewStockSummary(sql::Connection* con) {
    if (!con) {
        cout << "No DB connection.\n";
        return;
    }

    system("cls");
    cout << "===== CURRENT BLOOD STOCK (SUMMARY) =====\n\n";

    try {
        unique_ptr<sql::PreparedStatement> pstmt(
            con->prepareStatement(
                "SELECT BloodType, RhFactor, SUM(Quantity) AS totalQty "
                "FROM blood "
                "GROUP BY BloodType, RhFactor "
                "ORDER BY BloodType, RhFactor"
            )
        );

        unique_ptr<sql::ResultSet> res(pstmt->executeQuery());

        cout << left
            << setw(12) << "Blood Type"
            << setw(10) << "Total Qty"
            << "\n";
        cout << string(22, '-') << "\n";

        bool any = false;

        while (res->next()) {
            any = true;

            string fullType =
                res->getString("BloodType") +
                res->getString("RhFactor");

            cout << left
                << setw(12) << fullType
                << setw(10) << res->getInt("totalQty")
                << "\n";
        }

        if (!any) {
            cout << "No blood stock available.\n";
        }

        cout << string(22, '-') << "\n";
    }
    catch (sql::SQLException& e) {
        cout << "SQL ERROR: " << e.what() << endl;
    }
}

void Blood::removeBloodPack(Connection* con) {
    int pageSize = 10;
    int offset = 0;
    char nav = 'n';

    while (true) {
        system("cls");
        cout << "=============================================\n";
        cout << "       REMOVE BLOOD PACK        \n";
        cout << "=============================================\n\n";

        try {
            unique_ptr<PreparedStatement> pstmt(con->prepareStatement(
                "SELECT BloodID, BloodType, RhFactor, Quantity, ExpiryDate "
                "FROM blood LIMIT ? OFFSET ?"
            ));
            pstmt->setInt(1, pageSize);
            pstmt->setInt(2, offset);
            unique_ptr<ResultSet> res(pstmt->executeQuery());

            cout << left << setw(8) << "ID" << setw(10) << "Type" << setw(8) << "Qty" << "Expiry Date\n";
            cout << string(45, '-') << "\n";

            bool hasData = false;
            while (res->next()) {
                hasData = true;
                string fullType = res->getString("BloodType") + res->getString("RhFactor");
                cout << left << setw(8) << res->getInt("BloodID")
                    << setw(10) << fullType
                    << setw(8) << res->getInt("Quantity")
                    << res->getString("ExpiryDate") << "\n";
            }

            if (!hasData && offset > 0) {
                cout << "\n--- No more records found. ---\n";
            }

            cout << "\n[N] Next | [P] Previous | [R] Remove by ID | [E] Exit: ";
            cin >> nav;
            nav = toupper(nav);

            if (nav == 'N') {
                offset += pageSize;
            }
            else if (nav == 'P') {
                if (offset >= pageSize) offset -= pageSize;
            }
            else if (nav == 'E') {
                break;
            }
            else if (nav == 'R') {
                int id;
                cout << "\nEnter BloodID to remove: ";

                // Input validation: check if user entered a number
                if (!(cin >> id)) {
                    cout << "\n>> ERROR: Invalid input. Please enter a numeric ID.\n";
                    cin.clear();
                    cin.ignore(numeric_limits<streamsize>::max(), '\n');
                }
                else {
                    // 2. Check if ID exists before deleting
                    unique_ptr<PreparedStatement> check(con->prepareStatement(
                        "SELECT BloodID FROM blood WHERE BloodID = ?"
                    ));
                    check->setInt(1, id);
                    unique_ptr<ResultSet> checkRes(check->executeQuery());

                    if (checkRes->next()) {
                        // ID exists, proceed to delete
                        unique_ptr<PreparedStatement> del(con->prepareStatement(
                            "DELETE FROM blood WHERE BloodID = ?"
                        ));
                        del->setInt(1, id);
                        del->executeUpdate();

                        cout << "\nSUCCESS: Blood pack " << id << " removed from database.\n";
                    }
                    else {
                        cout << " ERROR: BloodID [" << id << "] not found!\n";
                    }
                }
                cout << "\nPress Enter to continue...";
                cin.ignore(numeric_limits<streamsize>::max(), '\n');
                cin.get();
            }
        }
        catch (SQLException& e) {
            cout << "\nSQL Error: " << e.what() << endl;
            system("pause");
            break;
        }
    }
}

void Blood::viewLowStock(sql::Connection* con) {
    system("cls");
    cout << "=============================================\n";
    cout << "            CRITICAL STOCK\n";
    cout << "=============================================\n\n";

    // Constant threshold
    const int THRESHOLD = 5;
    cout << "Critical Stock Threshold: < " << THRESHOLD << " bags\n\n";

    try {
        // Get low stock types
        unique_ptr<sql::PreparedStatement> pstmt(
            con->prepareStatement(
                "SELECT BloodType, RhFactor, SUM(Quantity) AS totalQty "
                "FROM blood "
                "GROUP BY BloodType, RhFactor "
                "HAVING totalQty < ? "
                "ORDER BY BloodType, RhFactor"
            )
        );
        pstmt->setInt(1, THRESHOLD);
        unique_ptr<sql::ResultSet> res(pstmt->executeQuery());

        // Display header
        cout << left << setw(5) << "#"
            << setw(15) << "Blood Type"
            << setw(12) << "Stock"
            << setw(15) << "Donors Available"
            << "\n";
        cout << string(47, '-') << "\n";

        int count = 0;
        vector<tuple<string, string, int, int>> lowTypes; // type, rh, qty, donorCount
        vector<string> bloodTypeOptions;

        while (res->next()) {
            count++;
            string type = res->getString("BloodType");
            string rh = res->getString("RhFactor");
            int qty = res->getInt("totalQty");
            string fullType = type + rh;

            // Count eligible donors
            unique_ptr<sql::PreparedStatement> countStmt(
                con->prepareStatement(
                    "SELECT COUNT(*) as donorCount "
                    "FROM donor "
                    "WHERE donorBloodType = ? AND eligibleStatus = 'Eligible'"
                )
            );
            countStmt->setString(1, fullType);
            unique_ptr<sql::ResultSet> countRes(countStmt->executeQuery());
            countRes->next();
            int donorCount = countRes->getInt("donorCount");

            cout << left << setw(5) << to_string(count) + "."
                << setw(15) << fullType
                << setw(12) << qty
                << setw(15) << donorCount
                << "\n";

            lowTypes.push_back(make_tuple(type, rh, qty, donorCount));
            bloodTypeOptions.push_back(fullType);
        }

        if (count == 0) {
            cout << "✓ All blood types are sufficiently stocked.\n";
            cout << "\n════════════════════════════════════\n";
            cout << "Press Enter to continue...";
            cin.get();
            return;
        }

        cout << string(47, '-') << "\n";
        cout << "Total low stock types: " << count << "\n\n";

        // Ask user if they want to see donor details
        char viewChoice;
        cout << "View donor contact list? (y/n): ";
        cin >> viewChoice;
        cin.ignore();

        if (tolower(viewChoice) == 'y') {
            // Show blood type selection menu
            system("cls");
            cout << "=============================================\n";
            cout << "    SELECT BLOOD TYPE FOR DONOR LIST\n";
            cout << "=============================================\n\n";

            cout << "Available low stock blood types:\n";
            cout << string(35, '-') << "\n";

            for (int i = 0; i < bloodTypeOptions.size(); i++) {
                auto& item = lowTypes[i];
                string type = get<0>(item);
                string rh = get<1>(item);
                int qty = get<2>(item);
                int donorCount = get<3>(item);

                cout << left << setw(5) << to_string(i + 1) + "."
                    << setw(15) << bloodTypeOptions[i]
                    << setw(10) << "Stock: " + to_string(qty)
                    << setw(15) << "Donors: " + to_string(donorCount)
                    << "\n";
            }

            cout << string(35, '-') << "\n";
            cout << "0. Cancel\n\n";

            int selection;
            cout << "Select blood type number (1-" << bloodTypeOptions.size() << "): ";
            if (!(cin >> selection)) {
                cin.clear();
                cin.ignore(1000, '\n');
                cout << "Invalid input! Press Enter to continue...";
                cin.get();
                return;
            }
            cin.ignore();

            if (selection == 0) {
                cout << "Cancelled. Press Enter to continue...";
                cin.get();
                return;
            }

            if (selection < 1 || selection > bloodTypeOptions.size()) {
                cout << "Invalid selection! Press Enter to continue...";
                cin.get();
                return;
            }

            // Show donor list for selected blood type
            int idx = selection - 1;
            viewDonorListForBloodType(con, lowTypes[idx]);
        }

    }
    catch (sql::SQLException& e) {
        cout << "\n SQL Error: " << e.what() << endl;
    }

    cout << "\nPress Enter to continue...";
    cin.get();
}

// Helper function to display donor list for a specific blood type
void Blood::viewDonorListForBloodType(sql::Connection* con, const tuple<string, string, int, int>& bloodTypeInfo) {
    string type = get<0>(bloodTypeInfo);
    string rh = get<1>(bloodTypeInfo);
    int qty = get<2>(bloodTypeInfo);
    int donorCount = get<3>(bloodTypeInfo);
    string fullType = type + rh;

    system("cls");
    cout << "=============================================\n";
    cout << "     DONOR LIST FOR BLOOD TYPE: " << fullType << "\n";
    cout << "=============================================\n\n";

    cout << "Current Stock: " << qty << " bags\n";
    cout << "Available Eligible Donors: " << donorCount << "\n";
    cout << string(50, '-') << "\n\n";

    if (donorCount == 0) {
        cout << "❌ No eligible donors available for " << fullType << " blood type.\n";
        return;
    }

    try {
        unique_ptr<sql::PreparedStatement> dstmt(
            con->prepareStatement(
                "SELECT donorID, donorName, contactNum, lastDonation, totalDonated "
                "FROM donor "
                "WHERE donorBloodType = ? AND eligibleStatus = 'Eligible' "
                "ORDER BY totalDonated DESC"
            )
        );
        dstmt->setString(1, fullType);
        unique_ptr<sql::ResultSet> donors(dstmt->executeQuery());

        // Table header
        cout << left
            << setw(8) << "ID"
            << setw(25) << "Name"
            << setw(15) << "Phone"
            << setw(15) << "Last Donation"
            << setw(10) << "Total"
            << "\n";
        cout << string(73, '-') << "\n";

        int displayed = 0;
        while (donors->next()) {
            displayed++;
            cout << left
                << setw(8) << donors->getInt("donorID")
                << setw(25) << donors->getString("donorName")
                << setw(15) << donors->getString("contactNum")
                << setw(15) << donors->getString("lastDonation")
                << setw(10) << donors->getInt("totalDonated")
                << "\n";
        }

        cout << string(73, '-') << "\n";
        cout << "\nTotal donors displayed: " << displayed << "\n";

    }
    catch (sql::SQLException& e) {
        cout << "SQL Error: " << e.what() << "\n";
    }
}

void Blood::expiryAlert(Connection* con) {
    if (!con) return;

    system("cls");
    cout << "===== BLOOD EXPIRY ALERT (EXPIRED & EXPIRING SOON) =====\n\n";

    string type, rh;
    int days;

    // INPUT
    cout << "Enter Blood Type (A/B/AB/O): ";
    getline(cin, type);

    cout << "Enter Rh Factor (+/-): ";
    getline(cin, rh);

    cout << "Alert for blood expiring within how many days: ";
    cin >> days;
    cin.ignore(); // clear buffer

    // CLEAN INPUT
    type = cleanBloodType(trim(type));
    rh = trim(rh);

    if (days < 0) {
        cout << "Invalid day interval.\n";
        return;
    }

    try {
        unique_ptr<PreparedStatement> pstmt(
            con->prepareStatement(
                "SELECT BloodID, Quantity, DonationDate, ExpiryDate, "
                "DATEDIFF(ExpiryDate, CURDATE()) AS DaysDiff "
                "FROM blood "
                "WHERE ExpiryDate <= CURDATE() + INTERVAL ? DAY "
                "AND BloodType = ? AND RhFactor = ? "
                "ORDER BY ExpiryDate ASC"
            )
        );

        // BIND
        pstmt->setInt(1, days);
        pstmt->setString(2, type);
        pstmt->setString(3, rh);

        unique_ptr<ResultSet> res(pstmt->executeQuery());

        // OUTPUT
        cout << "\nBlood Expiry Alert for " << type << rh
            << " (Next " << days << " days)\n";
        cout << string(70, '-') << "\n";
        cout << left
            << setw(10) << "ID"
            << setw(10) << "Qty"
            << setw(15) << "Expiry"
            << "Status\n";

        bool found = false;
        while (res->next()) {
            found = true;
            int diff = res->getInt("DaysDiff");

            cout << left
                << setw(10) << res->getInt("BloodID")
                << setw(10) << res->getInt("Quantity")
                << setw(15) << res->getString("ExpiryDate");

            if (diff < 0)
                cout << "EXPIRED (" << -diff << " days ago)";
            else
                cout << "Expiring in " << diff << " days";

            cout << endl;
        }

        if (!found) {
            cout << "No expired or expiring blood found.\n";
        }
    }
    catch (SQLException& e) {
        cout << "SQL ERROR: " << e.what() << endl;
    }
}

void Blood::searchBloodPack(sql::Connection* con) {
    system("cls");
    cout << "===== SEARCH BLOOD PACK =====\n";
    cout << "1. Search by Blood Type\n";
    cout << "2. Search by Expiry Window (Months)\n";
    cout << "Enter choice: ";

    int choice;
    if (!(cin >> choice)) { // Prevent crash if user enters a letter here
        cin.clear();
        cin.ignore(numeric_limits<streamsize>::max(), '\n');
        return;
    }
    cin.ignore();

    system("cls");

    try {
        if (choice == 1) {
            string type, rh;
            cout << "===== SEARCH BY BLOOD TYPE =====\n\n";
            cout << "Enter Blood Type (A/B/AB/O): ";
            getline(cin, type);
            cout << "Enter Rh Factor (+/-): ";
            getline(cin, rh);

            for (auto& c : type) c = toupper(c);
            type.erase(remove(type.begin(), type.end(), ' '), type.end());
            rh.erase(remove(rh.begin(), rh.end(), ' '), rh.end());

            if ((type != "A" && type != "B" && type != "AB" && type != "O") || (rh != "+" && rh != "-")) {
                cout << "\nInvalid Blood Type or Rh Factor.\n";
                
                return;
            }

            unique_ptr<sql::PreparedStatement> pstmt(con->prepareStatement(
                "SELECT BloodID, BloodType, RhFactor, Quantity, Source, DonationDate, ExpiryDate "
                "FROM blood WHERE BloodType = ? AND RhFactor = ?"
            ));
            pstmt->setString(1, type);
            pstmt->setString(2, rh);
            unique_ptr<sql::ResultSet> res(pstmt->executeQuery());

            cout << "\nResults for: " << type << rh << "\n";
            cout << string(65, '-') << "\n";
            cout << left << setw(5) << "ID" << setw(8) << "Type" << setw(5) << "Rh" << setw(6) << "Qty" << setw(12) << "Source" << setw(12) << "Expiry" << "\n";
            cout << string(65, '-') << "\n";

            bool found = false;
            while (res->next()) {
                found = true;
                cout << left << setw(5) << res->getInt("BloodID") << setw(8) << res->getString("BloodType") << setw(5) << res->getString("RhFactor") << setw(6) << res->getInt("Quantity") << setw(12) << res->getString("Source") << setw(12) << res->getString("ExpiryDate") << "\n";
            }
            if (!found) cout << "No records found.\n";
            
        }
        else if (choice == 2) {
            string startDate, endDate;

            cout << "===== SEARCH BY EXPIRY DATE RANGE =====\n\n";
            cout << "Enter START date (YYYY-MM-DD): ";
            getline(cin, startDate);
            cout << "Enter END date   (YYYY-MM-DD): ";
            getline(cin, endDate);

            if (!looksLikeDate(startDate) || !looksLikeDate(endDate)) {
                cout << "\n Invalid date format. Use YYYY-MM-DD.\n";
                
                return;
            }

            // Ensure start <= end
            if (startDate > endDate) {
                cout << "\n Start date cannot be after end date.\n";
              
                return;
            }

            unique_ptr<sql::PreparedStatement> pstmt(
                con->prepareStatement(
                    "SELECT BloodID, BloodType, RhFactor, Quantity, Source, DonationDate, ExpiryDate "
                    "FROM blood "
                    "WHERE ExpiryDate BETWEEN ? AND ? "
                    "ORDER BY ExpiryDate ASC"
                )
            );

            pstmt->setString(1, startDate);
            pstmt->setString(2, endDate);

            unique_ptr<sql::ResultSet> res(pstmt->executeQuery());

            cout << "\nBlood packs expiring between "
                << startDate << " and " << endDate << ":\n";
            cout << string(70, '-') << "\n";
            cout << left
                << setw(5) << "ID"
                << setw(8) << "Type"
                << setw(5) << "Rh"
                << setw(6) << "Qty"
                << setw(12) << "Source"
                << setw(12) << "Expiry"
                << "\n";
            cout << string(70, '-') << "\n";

            bool found = false;
            while (res->next()) {
                found = true;
                cout << left
                    << setw(5) << res->getInt("BloodID")
                    << setw(8) << res->getString("BloodType")
                    << setw(5) << res->getString("RhFactor")
                    << setw(6) << res->getInt("Quantity")
                    << setw(12) << res->getString("Source")
                    << setw(12) << res->getString("ExpiryDate")
                    << "\n";
            }

            if (!found) {
                cout << "No blood packs found within this range.\n";
            }

        }
        else {
            cout << "Invalid choice.\n";
        }
    }
    catch (sql::SQLException& e) {
        cout << "\nSQL Error: " << e.what() << "\n";
    }
}


void Blood::updateBloodPack(sql::Connection* con) {
    if (!con) return;

    int offset = 0;
    const int pageSize = 10;
    int selectedID = 0;

    // --- PHASE 1: PAGING LOOP ---
    while (true) {
        system("cls");
        cout << "====== SELECT BLOOD ENTRY TO EDIT ======\n\n";

        try {
            unique_ptr<PreparedStatement> pstmt(
                con->prepareStatement("SELECT BloodID, BloodType, RhFactor, Quantity, DonationDate FROM blood LIMIT ? OFFSET ?")
            );
            pstmt->setInt(1, pageSize);
            pstmt->setInt(2, offset);
            unique_ptr<ResultSet> res(pstmt->executeQuery());

            cout << left << setw(8) << "ID" << setw(10) << "Group" << setw(10) << "Qty" << "Collection Date" << endl;
            cout << "------------------------------------------------------------\n";

            bool hasData = false;
            while (res->next()) {
                string fullGroup = res->getString("BloodType") + res->getString("RhFactor");
                cout << left << setw(8) << res->getInt("BloodID")
                    << setw(10) << fullGroup
                    << setw(10) << res->getString("Quantity")
                    << res->getString("DonationDate") << endl;
                hasData = true;
            }

            cout << "------------------------------------------------------------\n";
            cout << "[N] Next | [P] Previous | [ID] Select ID | [0] Back\nChoice: ";

            string input;
            cin >> input;

            if (input == "n" || input == "N") { offset += pageSize; continue; }
            if (input == "p" || input == "P") { if (offset >= pageSize) offset -= pageSize; continue; }
            if (input == "0") return;

            try {
                selectedID = stoi(input);
                unique_ptr<PreparedStatement> chk(con->prepareStatement("SELECT BloodID FROM blood WHERE BloodID = ?"));
                chk->setInt(1, selectedID);
                unique_ptr<ResultSet> chkRes(chk->executeQuery());
                if (chkRes->next()) break;
                else { cout << "Invalid ID.\n";  }
            }
            catch (...) { cout << "Invalid input.\n"; }
        }
        catch (sql::SQLException& e) { return; }
    }

    // --- PHASE 2: EDIT MENU ---
    while (true) {
        system("cls");
        cout << "====== EDITING RECORD: " << selectedID << " ======\n";
        cout << "1. Update Quantity\n";
        cout << "2. Update Collection Date (DonationDate)\n";
        cout << "0. Cancel & Go Back\n";
        cout << "Choice: ";

        int choice;
        cin >> choice;

        if (choice == 0) break; // Exit to main loop

        if (choice == 1) {
            cout << "Enter New Quantity (or -1 to cancel): ";
            int newQty;
            cin >> newQty;
            if (newQty == -1) continue;

            unique_ptr<PreparedStatement> upd(con->prepareStatement("UPDATE blood SET Quantity = ? WHERE BloodID = ?"));
            upd->setInt(1, newQty);
            upd->setInt(2, selectedID);
            upd->executeUpdate();
            cout << "Quantity updated successfully!\n";
            system("pause");
            break;
        }
        else if (choice == 2) {
            cout << "Enter New Collection Date (YYYY-MM-DD) or '0' to cancel: ";
            string newDate;
            cin >> newDate;
            if (newDate == "0") continue;

            // Note: Since you update DonationDate, we also update ExpiryDate 
            // automatically (+42 days) to keep data consistent.
            unique_ptr<PreparedStatement> upd(con->prepareStatement(
                "UPDATE blood SET DonationDate = ?, ExpiryDate = DATE_ADD(?, INTERVAL 42 DAY) WHERE BloodID = ?"
            ));
            upd->setString(1, newDate);
            upd->setString(2, newDate);
            upd->setInt(3, selectedID);
            upd->executeUpdate();

            cout << "Collection Date and Expiry Date updated!\n";
            break;
        }
    }
}