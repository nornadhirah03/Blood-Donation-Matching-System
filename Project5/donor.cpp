#include "donor.h"
#include <iostream>
#include <iomanip>
#include <cppconn/prepared_statement.h>
#include <cppconn/exception.h>

using namespace std;
using namespace sql;
void Donor::addDonor(Connection* con) {
    string name, bloodType, phone, lastDonation, totalStr;
    system("cls");
    cout << "Enter Donor Name: ";
    getline(cin, name);
    cout << "Enter Blood Type (e.g., O+): ";
    getline(cin, bloodType);
    cout << "Enter Phone Number: ";
    getline(cin, phone);
    cout << "Enter Last Donation Date (YYYY-MM-DD) or press ENTER if none: ";
    getline(cin, lastDonation);
    cout << "Enter Total Donated Bags or press ENTER if 0: ";
    getline(cin, totalStr);

    bool hasDonation = !lastDonation.empty();
    int totalDonated = totalStr.empty() ? 0 : stoi(totalStr);

    try {
        unique_ptr<PreparedStatement> pstmt(con->prepareStatement(
            "INSERT INTO donor (donorName, donorBloodType, contactNum, lastDonation, nextDonation, totalDonated, eligibleStatus) "
            "VALUES (?, ?, ?, ?, DATE_ADD(?, INTERVAL 90 DAY), ?, "
            "IF(DATEDIFF(CURDATE(), ?) >= 90, 'Eligible', 'Not Eligible'))"
        ));

        pstmt->setString(1, name);
        pstmt->setString(2, bloodType);
        pstmt->setString(3, phone);

        if (hasDonation) {
            pstmt->setString(4, lastDonation);
            pstmt->setString(5, lastDonation); // Digunakan oleh DATE_ADD dalam SQL
            pstmt->setInt(6, totalDonated);
            pstmt->setString(7, lastDonation); // Digunakan oleh DATEDIFF dalam SQL
        }
        else {
            pstmt->setNull(4, sql::DataType::DATE);
            pstmt->setNull(5, sql::DataType::DATE);
            pstmt->setInt(6, 0);
            pstmt->setNull(7, sql::DataType::DATE); // Supaya IF dalam SQL hasilkan 'Eligible'
        }

        pstmt->executeUpdate();
        cout << "\nDonor successfully added with calculated eligibility!\n";
    }
    catch (SQLException& e) {
        cout << "SQL ERROR: " << e.what() << endl;
    }
}

void Donor::updateDonor(Connection* con){
    try {
        // STEP 1: Select donor with paging (10 per page)
        int donorID = selectDonorPaged(con);
        if (donorID == -1) {
            cout << "Update cancelled.\n";
            return;
        }

        // STEP 2: Get existing donor data
        unique_ptr<PreparedStatement> getStmt(
            con->prepareStatement(
                "SELECT donorName, donorBloodType, contactNum, lastDonation, totalDonated "
                "FROM donor WHERE donorID = ?"
            )
        );
        getStmt->setInt(1, donorID);

        unique_ptr<ResultSet> res(getStmt->executeQuery());

        if (!res->next()) {
            cout << "Donor not found.\n";
            return;
        }

        // OLD DATA
        string oldName = res->getString("donorName");
        string oldBlood = res->getString("donorBloodType");
        string oldPhone = res->getString("contactNum");
        string oldLast;
        if (res->isNull("lastDonation"))
            oldLast = "";
        else
            oldLast = res->getString("lastDonation");

        int oldTotal = res->getInt("totalDonated");

        // STEP 3: Display current donor info
        system("cls");
        cout << "===== UPDATE DONOR =====\n\n";
        cout << "Current Donor Information:\n";
        cout << "Name          : " << oldName << endl;
        cout << "Blood Type    : " << oldBlood << endl;
        cout << "Phone         : " << oldPhone << endl;
        cout << "Last Donation : " << oldLast << endl;
        cout << "Total Donated : " << oldTotal << endl;

        cout << "\nPress ENTER to skip and keep existing value.\n\n";

        // STEP 4: Input new data (ENTER = skip)
        string name, blood, phone, lastDonation, totalStr;

        cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');


        cout << "New Name (" << oldName << "): ";
        getline(cin, name);
        if (name.empty()) name = oldName;

        cout << "New Blood Type (" << oldBlood << "): ";
        getline(cin, blood);
        if (blood.empty()) blood = oldBlood;

        cout << "New Phone (" << oldPhone << "): ";
        getline(cin, phone);
        if (phone.empty()) phone = oldPhone;

        cout << "New Last Donation (" << oldLast << "): ";
        getline(cin, lastDonation);
        if (lastDonation.empty()) lastDonation = oldLast;

        cout << "New Total Donated (" << oldTotal << "): ";
        getline(cin, totalStr);
        int totalDonated = totalStr.empty() ? oldTotal : stoi(totalStr);

        // STEP 5: Update donor
        unique_ptr<PreparedStatement> updateStmt(
            con->prepareStatement(
                "UPDATE donor SET "
                "donorName = ?, donorBloodType = ?, contactNum = ?, "
                "lastDonation = ?, "
                "nextDonation = DATE_ADD(?, INTERVAL 3 MONTH), "
                "totalDonated = ? "
                "WHERE donorID = ?"
            )
        );

        updateStmt->setString(1, name);
        updateStmt->setString(2, blood);
        updateStmt->setString(3, phone);
        if (lastDonation.empty()) {
            updateStmt->setNull(4, sql::DataType::DATE);
            updateStmt->setNull(5, sql::DataType::DATE);
        }
        else {
            updateStmt->setString(4, lastDonation);
            updateStmt->setString(5, lastDonation);
        }

        updateStmt->setInt(6, totalDonated);
        updateStmt->setInt(7, donorID);

        updateStmt->executeUpdate();

        cout << "\nDonor updated successfully!\n";
    }
    catch (sql::SQLException& e) {
        cout << "SQL Error: " << e.what() << endl;
    }
}

void Donor::viewAllDonors(sql::Connection* con) {
    if (!con) {
        cout << "No DB connection.\n";
        return;
    }

    const int pageSize = 20;
    int page = 0;
    char choice;

    while (true) {
        system("cls");

        cout << "=========== ALL DONORS (PAGE " << page + 1 << ") ===========\n\n";

        unique_ptr<PreparedStatement> pstmt(
            con->prepareStatement(
                "SELECT donorID, donorName, donorBloodType, contactNum, "
                "lastDonation, nextDonation, totalDonated, "
                "CASE "
                "   WHEN lastDonation IS NULL THEN 'Eligible' "
                "   WHEN CURDATE() >= nextDonation THEN 'Eligible' "
                "   ELSE 'Not Eligible' "
                "END AS eligibility "
                "FROM donor "
                "ORDER BY donorID "
                "LIMIT ? OFFSET ?"
            )
        );

        pstmt->setInt(1, pageSize);
        pstmt->setInt(2, page * pageSize);

        unique_ptr<ResultSet> res(pstmt->executeQuery());

        bool hasData = false;

        cout << left
            << setw(5) << "ID"
            << setw(18) << "Name"
            << setw(8) << "Blood"
            << setw(15) << "Phone"
            << setw(15) << "Last Donate"
            << setw(15) << "Next Donate"
            << setw(8) << "Total"
            << setw(15) << "Status"
            << endl;

        cout << string(99, '-') << endl;

        while (res->next()) {
            hasData = true;

            cout << left
                << setw(5) << res->getInt("donorID")
                << setw(18) << res->getString("donorName")
                << setw(8) << res->getString("donorBloodType")
                << setw(15) << res->getString("contactNum")
                << setw(15) << (res->isNull("lastDonation") ? "-" : res->getString("lastDonation"))
                << setw(15) << (res->isNull("nextDonation") ? "-" : res->getString("nextDonation"))
                << setw(8) << res->getInt("totalDonated")
                << setw(15) << res->getString("eligibility")
                << endl;
        }

        cout << string(99, '-') << endl;

        if (!hasData && page > 0) {
            page--;
            continue;
        }

        cout << "\n[N] Next Page  [P] Previous Page  [Q] Quit\n";
        cout << "Choice: ";
        cin >> choice;
        choice = toupper(choice);

        if (choice == 'N') {
            page++;
        }
        else if (choice == 'P' && page > 0) {
            page--;
        }
        else if (choice == 'Q') {
            break;
        }
    }
}


void Donor::deleteDonor(Connection* con) {
    try {
        int id = selectDonorPaged(con);
        if (id == -1) {
            cout << "Delete cancelled.\n";
            return;
        }

        char confirm;
        cout << "Are you sure you want to delete donor ID " << id << "? (y/n): ";
        cin >> confirm;
        cin.ignore();

        if (confirm != 'y' && confirm != 'Y') {
            cout << "Delete cancelled.\n";
            return;
        }

        unique_ptr<PreparedStatement> pstmt(
            con->prepareStatement("DELETE FROM donor WHERE donorID = ?")
        );

        pstmt->setInt(1, id);
        int rows = pstmt->executeUpdate();

        if (rows > 0) {
            cout << "\nDonor deleted successfully!\n";
        }
        else {
            cout << "\nDonor ID not found!\n";
        }
    }
    catch (sql::SQLException& e) {
        cout << "SQL Error: " << e.what() << endl;
    }
}
void Donor::checkEligibility(Connection* con) {
    try {
        int id = selectDonorPaged(con);
        if (id == -1) {
            cout << "Operation cancelled.\n";
            return;
        }

        unique_ptr<PreparedStatement> pstmt(
            con->prepareStatement(
                "SELECT donorName, lastDonation, nextDonation, "
                "CASE "
                "WHEN lastDonation IS NULL THEN 'Eligible' "
                "WHEN CURDATE() >= DATE_ADD(lastDonation, INTERVAL 3 MONTH) "
                "THEN 'Eligible' "
                "ELSE 'Not Eligible' "
                "END AS eligibleStatus "
                "FROM donor WHERE donorID = ?"
            )
        );

        pstmt->setInt(1, id);

        unique_ptr<ResultSet> res(pstmt->executeQuery());

        if (!res->next()) {
            cout << "Donor not found.\n";
            return;
        }

        string name = res->getString("donorName");
        string last = res->getString("lastDonation");
        string next = res->getString("nextDonation");
        string status = res->getString("eligibleStatus");

        cout << "\n===== DONOR ELIGIBILITY =====\n";
        cout << "Name: " << name << endl;
        cout << "Last Donation: " << last << endl;
        cout << "Next Eligible Date: " << next << endl;

        if (status == "Eligible") {
            cout << "Status: Eligible to donate now\n";
        }
        else {
            cout << "Status: Not eligible to donate yet\n";
            cout << "Can donate after: " << next << endl;
        }
    }
    catch (SQLException& e) {
        cout << "SQL Error: " << e.what() << endl;
    }
}

void Donor::urgentEligibleDonors(Connection* con) {
    try {
        system("cls");
        cout << "\n===== URGENT DONOR ELIGIBILITY ALERT =====\n";

        unique_ptr<PreparedStatement> pstmt(
            con->prepareStatement(
                "SELECT donorID, donorName, donorBloodType, contactNum "
                "FROM donor "
                "WHERE eligibleStatus = 'Eligible'"
            )
        );

        unique_ptr<ResultSet> res(pstmt->executeQuery());

        bool hasData = false;

        cout << left
            << setw(5) << "ID"
            << setw(15) << "Name"
            << setw(10) << "Blood"
            << setw(15) << "Phone"
            << endl;

        cout << string(45, '-') << endl;

        while (res->next()) {
            hasData = true;

            cout << left
                << setw(5) << res->getInt("donorID")
                << setw(15) << res->getString("donorName")
                << setw(10) << res->getString("donorBloodType")
                << setw(15) << res->getString("contactNum")
                << endl;
        }

        if (!hasData) {
            cout << "\nNo donors are currently eligible to donate.\n";
        }
        else {
            cout << "\nPlease contact these donors for urgent donation.\n";
        }

        cout << string(45, '-') << endl;

    }
    catch (SQLException& e) {
        cout << "SQL Error: " << e.what() << endl;
    }
}
void Donor::searchMenu(Connection* con) {
    int choice;

    do {
        system("cls"); 

        cout << "===== SEARCH DONOR MENU =====\n";
        cout << "1. Search By Keyword\n";
        cout << "2. Search By Blood Type\n";
        cout << "3. Exit Search Menu\n";
        cout << "Enter choice: ";
        cin >> choice;
        cin.ignore();

        switch (choice) {
        case 1:
            searchByKeyword(con);
            break;
        case 2:
            searchByBlood(con);
            break;
        case 3:
            cout << "Returning...\n";
            break;
        default:
            cout << "Invalid choice.\n";
        }

        if (choice != 3) {
            cout << "\nPress ENTER to continue...";
            cin.get();
        }

    } while (choice != 3);
}
void Donor::searchByKeyword(Connection* con) {
    string keyword;

    cout << "Enter keyword to search (partial allowed): ";
    getline(cin, keyword);

    try {
        unique_ptr<PreparedStatement> pstmt(
            con->prepareStatement(
                "SELECT * FROM donor WHERE "
                "donorName LIKE ? OR "
                "contactNum LIKE ? OR "
                "donorBloodType LIKE ? OR "
                "eligibleStatus LIKE ? OR "
                "CAST(donorID AS CHAR) LIKE ?"
            )
        );

        string pattern = "%" + keyword + "%";

        for (int i = 1; i <= 5; i++) {
            pstmt->setString(i, pattern);
        }

        unique_ptr<ResultSet> res(pstmt->executeQuery());

        bool found = false;

        cout << "\n===== SEARCH RESULT =====\n";

        while (res->next()) {
            found = true;
            cout << "ID: " << res->getInt("donorID") << endl;
            cout << "Name: " << res->getString("donorName") << endl;
            cout << "Phone: " << res->getString("contactNum") << endl;
            cout << "-------------------------\n";
        }

        if (!found) {
            cout << "No donor matched your search.\n";
        }
    }
    catch (SQLException& e) {
        cout << "SQL Error: " << e.what() << endl;
    }
}


void Donor::searchByBlood(Connection* con) {
    string bloodType;

    cout << "Enter Blood Type (e.g., O+, A-, AB): ";
    getline(cin, bloodType);

    unique_ptr<PreparedStatement> pstmt(
        con->prepareStatement("SELECT * FROM donor WHERE donorBloodType LIKE ?")
    );

    pstmt->setString(1, bloodType + "%");

    unique_ptr<ResultSet> res(pstmt->executeQuery());

    bool found = false;

    cout << "\n===== DONORS WITH BLOOD TYPE " << bloodType << " =====\n\n";

    while (res->next()) {
        found = true;

        cout << "ID: " << res->getInt("donorID") << endl;
        cout << "Name: " << res->getString("donorName") << endl;
        cout << "Phone: " << res->getString("contactNum") << endl;
        cout << "Eligible: " << res->getString("eligibleStatus") << endl;
        cout << "-----------------------------\n";
    }

    if (!found) {
        cout << "No donors found for that blood type.\n";
    }
}
int Donor::selectDonorPaged(sql::Connection* con) {
    const int pageSize = 15;
    int page = 0;
    char choice;

    int totalRecords = 0;
    int totalPages = 0;

    {
        unique_ptr<sql::PreparedStatement> cntStmt(
            con->prepareStatement("SELECT COUNT(*) FROM donor")
        );
        unique_ptr<sql::ResultSet> cntRes(cntStmt->executeQuery());

        if (cntRes->next())
            totalRecords = cntRes->getInt(1);

        totalPages = (totalRecords + pageSize - 1) / pageSize;
    }

    while (true) {
        system("cls");

        cout << "===== SELECT DONOR (PAGE "
            << page + 1 << " / " << totalPages
            << ") =====\n\n";

        int donorID[pageSize];
        string donorName[pageSize];
        string phone[pageSize];
        int count = 0;

        unique_ptr<sql::PreparedStatement> pstmt(
            con->prepareStatement(
                "SELECT donorID, donorName, contactNum "
                "FROM donor "
                "ORDER BY donorID "
                "LIMIT ? OFFSET ?"
            )
        );

        pstmt->setInt(1, pageSize);
        pstmt->setInt(2, page * pageSize);

        unique_ptr<sql::ResultSet> res(pstmt->executeQuery());

        cout << left
            << setw(5) << "ID"
            << setw(20) << "Name"
            << setw(15) << "Phone"
            << endl;
        cout << string(45, '-') << endl;

        while (res->next() && count < pageSize) {
            donorID[count] = res->getInt("donorID");
            donorName[count] = res->getString("donorName");
            phone[count] = res->getString("contactNum");

            cout << left
                << setw(5) << donorID[count]
                << setw(20) << donorName[count]
                << setw(15) << phone[count]
                << endl;

            count++;
        }

        if (count == 0 && page > 0) {
            page--;
            continue;
        }

        cout << "\n[N] Next  [P] Prev  [S] Select  [Q] Cancel\n";
        cout << "Choice: ";
        cin >> choice;
        choice = toupper(choice);

        if (choice == 'N') {
            if (page + 1 < totalPages)
                page++;
        }
        else if (choice == 'P') {
            if (page > 0)
                page--;
        }
        else if (choice == 'S') {
            int id;
            cout << "Enter Donor ID: ";
            cin >> id;

            // ---------------- VALIDATE USING ARRAY ----------------
            for (int i = 0; i < count; i++) {
                if (donorID[i] == id) {
                    return id;   // ✅ VALID SELECTION
                }
            }

            cout << "Invalid Donor ID (not on this page).\n";
            system("pause");
        }
        else if (choice == 'Q') {
            return -1;
        }
    }
}

