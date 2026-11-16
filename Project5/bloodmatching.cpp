#include "bloodmatching.h"
#include <iostream>
#include <iomanip>
#include <cppconn/prepared_statement.h>
#include <cppconn/exception.h>
#include <vector>
#include <utility>

using namespace std;
using namespace sql;
string fit(const string& s, int width) {
    if (s.length() <= width) return s;
    return s.substr(0, width - 3) + "...";
}

void BloodMatching::bloodRequestMenu(sql::Connection* con, int staffID) {
    int choice;

    do {
        system("cls");
        cout << "===== MY BLOOD REQUEST =====\n\n";
        cout << "1. Edit Blood Request\n";
        cout << "2. Cancel Blood Request\n";
        cout << "3. View My Request Status\n";
        cout << "0. Back\n\n";
        cout << "Choice: ";
        cin >> choice;

        switch (choice) {
        case 1:
            editBloodRequest(con, staffID);
            break;
        case 2:
            cancelBloodRequest(con, staffID);
            break;
        case 3:
            viewMyRequestStatus(con, staffID);
            break;
        case 0:
            break;
        default:
            cout << "Invalid choice.\n";
            system("pause");
        }
    } while (choice != 0);
}

void BloodMatching::patientMenu(sql::Connection* con) {
    int choice;

    do {
        system("cls");
        cout << "===== PATIENT MANAGEMENT =====\n\n";
        cout << "1. Register New Patient\n";
        cout << "2. View Patient List\n";
        cout << "3. Delete Patient\n";
        cout << "0. Back\n\n";
        cout << "Choice: ";

        cin >> choice;
        cin.ignore();

        switch (choice) {
        case 1:
            addPatient(con);
            break;
        case 2:
            viewPatients(con);
            break;
        case 3:
            deletePatient(con);
            break;
        case 0:
            break;
        default:
            cout << "Invalid choice.\n";
            system("pause");
        }

    } while (choice != 0);
}


void BloodMatching::addPatient(Connection* con) {
    if (!con) return;

    string name, bType, rhesus;
    system("cls");
    cout << "===== REGISTER NEW PATIENT =====\n\n";

    cout << "Enter Patient Name: ";
    getline(cin >> ws, name); // Menggunakan ws untuk mengelakkan masalah buffer cin

    cout << "Enter Blood Type (A/B/AB/O): ";
    cin >> bType;
    for (auto& c : bType) c = toupper(c); // Pastikan uppercase

    cout << "Enter Rhesus (+/-): ";
    cin >> rhesus;

    try {
        unique_ptr<PreparedStatement> pstmt(con->prepareStatement(
            "INSERT INTO patient (PatientName, PatientBloodType, PatientRhesus) VALUES (?, ?, ?)"
        ));
        pstmt->setString(1, name);
        pstmt->setString(2, bType);
        pstmt->setString(3, rhesus);

        pstmt->executeUpdate();
        cout << "\n[SUCCESS] Patient " << name << " registered successfully!\n";
    }
    catch (SQLException& e) {
        cout << "\n[ERROR] SQL Error: " << e.what() << endl;
    }
    system("pause");
}
void BloodMatching::deletePatient(Connection* con) {
    if (!con) return;

    const int pageSize = 10;
    int page = 0;
    string input; // Use string to handle both 'N/P/Q' and Numeric IDs

    while (true) {
        system("cls");
        cout << "===== DELETE PATIENT RECORD (PAGE " << page + 1 << ") =====\n\n";

        try {
            // STEP 1: Fetch Paged Data
            unique_ptr<PreparedStatement> pstmt(
                con->prepareStatement(
                    "SELECT PatientID, PatientName, PatientBloodType "
                    "FROM patient ORDER BY PatientID LIMIT ? OFFSET ?"
                )
            );
            pstmt->setInt(1, pageSize);
            pstmt->setInt(2, page * pageSize);

            unique_ptr<ResultSet> res(pstmt->executeQuery());

            // STEP 2: Display Table
            cout << left << setw(8) << "ID" << setw(25) << "Name" << "Blood Type" << endl;
            cout << string(45, '-') << endl;

            bool hasData = false;
            while (res->next()) {
                hasData = true;
                cout << left << setw(8) << res->getInt("PatientID")
                    << setw(25) << res->getString("PatientName")
                    << res->getString("PatientBloodType") << endl;
            }

            if (!hasData && page > 0) {
                cout << "\nNo more records found. Returning to previous page.\n";
                system("pause");
                page--;
                continue;
            }

            // STEP 3: User Interaction
            cout << "\n[N] Next Page  [P] Previous Page  [Q] Back to Menu" << endl;
            cout << "Enter Patient ID to DELETE: ";
            cin >> input;

            // Handle Navigation
            if (toupper(input[0]) == 'N') { page++; continue; }
            if (toupper(input[0]) == 'P') { if (page > 0) page--; continue; }
            if (toupper(input[0]) == 'Q') break;

            // Handle Deletion Logic
            int targetID = stoi(input); // Convert string input to ID

            char confirm;
            cout << "Are you sure you want to delete ID " << targetID << "? (y/n): ";
            cin >> confirm;

            if (tolower(confirm) == 'y') {
                unique_ptr<PreparedStatement> delStmt(con->prepareStatement(
                    "DELETE FROM patient WHERE PatientID = ?"
                ));
                delStmt->setInt(1, targetID);

                int rowsDeleted = delStmt->executeUpdate();
                if (rowsDeleted > 0) {
                    cout << "\n[SUCCESS] Patient record deleted.\n";
                }
                else {
                    cout << "\n[WARNING] Patient ID not found.\n";
                }
                system("pause");
            }

        }
        catch (const std::invalid_argument&) {
            cout << "\n[ERROR] Invalid input. Please enter a valid ID or navigation key.\n";
            system("pause");
        }
        catch (SQLException& e) {
            cout << "\n[ERROR] SQL Error: " << e.what() << endl;
            cout << "Note: Cannot delete patient if they have existing Blood Requests.\n";
            system("pause");
        }
    }
}
void BloodMatching::viewPatients(sql::Connection* con) {
    const int pageSize = 10;
    int page = 0;
    char choice;

    while (true) {
        system("cls");
        cout << "===== PATIENT LIST (PAGE " << page + 1 << ") =====\n\n";

        unique_ptr<PreparedStatement> pstmt(
            con->prepareStatement(
                "SELECT PatientID, PatientName, PatientBloodType, PatientRhesus "
                "FROM patient ORDER BY PatientID LIMIT ? OFFSET ?"
            )
        );

        pstmt->setInt(1, pageSize);
        pstmt->setInt(2, page * pageSize);

        unique_ptr<ResultSet> res(pstmt->executeQuery());

        cout << left
            << setw(6) << "ID"
            << setw(25) << "Name"
            << setw(10) << "Type"
            << "Rh\n";
        cout << string(50, '-') << endl;

        bool hasData = false;
        while (res->next()) {
            hasData = true;
            cout << left
                << setw(6) << res->getInt("PatientID")
                << setw(25) << res->getString("PatientName")
                << setw(10) << res->getString("PatientBloodType")
                << res->getString("PatientRhesus") << endl;
        }

        if (!hasData && page > 0) page--;

        cout << "\n[N] Next  [P] Previous  [Q] Quit\n";
        cout << "Choice: ";
        cin >> choice;
        choice = toupper(choice);

        if (choice == 'N') page++;
        else if (choice == 'P' && page > 0) page--;
        else if (choice == 'Q') break;
    }
}
void BloodMatching::matchBloodForPatient(sql::Connection* con, int staffID)
{
    if (!con) return;

    system("cls");
    cout << "========================================================\n";
    cout << "           BLOOD MATCHING & REQUEST SYSTEM              \n";
    cout << "========================================================\n\n";

    try {
        int pid = selectPatientPaged(con);
        if (pid == -1) return;

        unique_ptr<PreparedStatement> pinfo(
            con->prepareStatement(
                "SELECT PatientName, PatientBloodType, PatientRhesus "
                "FROM patient WHERE PatientID=?"
            )
        );
        pinfo->setInt(1, pid);

        unique_ptr<ResultSet> p(pinfo->executeQuery());
        if (!p->next()) {
            cout << "Patient not found.\n";
            system("pause");
            return;
        }

        string pName = p->getString("PatientName");
        string pType = p->getString("PatientBloodType");
        string pRh = p->getString("PatientRhesus");

        system("cls");
        cout << "========================================================\n";
        cout << "                PATIENT MATCHING SUMMARY                \n";
        cout << "========================================================\n";
        cout << " PATIENT: " << pName << " (ID: " << pid << ")\n";
        cout << " TARGET : " << pType << pRh << "\n";
        cout << "--------------------------------------------------------\n";

        suggestCompatibleBloodTypes(con, pType, pRh);

        char choice;
        cout << "\nCreate blood request for this patient? (Y/N): ";
        cin >> choice;
        if (toupper(choice) != 'Y') return;

        int quantity;
        cout << "Enter quantity needed: ";
        cin >> quantity;
        if (quantity <= 0) return;

        string priority;
        cout << "Enter priority (Low/Medium/High): ";
        cin.ignore();
        getline(cin, priority);

        int releasedQty = 0;
        int pendingQty = quantity;

        createBloodRequestForPatient(
            con,
            pid,
            quantity,
            releasedQty,
            pendingQty,
            priority,
            staffID
        );

        cout << "\n[SUCCESS] Request submitted to Lab Officer.\n";
        cout << "Summary:\n";
        cout << " - Total Requested : " << quantity << "\n";
        cout << " - Status          : Pending approval\n";
    }
    catch (SQLException& e) {
        cout << "SQL Error: " << e.what() << endl;
    }

    system("pause");
}

void BloodMatching::suggestCompatibleBloodTypes(sql::Connection* con, string pType, string pRh) {
    cout << "========================================================\n";
    cout << "           LIVE COMPATIBILITY CHECK RESULTS             \n";
    cout << "========================================================\n";
    cout << "Patient Type: " << pType << pRh << "\n\n";

    int totalCompatibleBags = 0;
    int currentStock = 0;

    // 1. O- is the Universal Donor (Every patient can receive O-)
    currentStock = getAvailableStock(con, "O", "-"); //
    if (currentStock > 0) {
        cout << "  [O-]: " << currentStock << " bag(s) available\n";
        totalCompatibleBags += currentStock;
    }
    else {
        cout << "  [O-]: No stock\n";
    }

    // 2. Add O+ if the patient is Rhesus Positive
    if (pRh == "+") {
        currentStock = getAvailableStock(con, "O", "+"); //
        if (currentStock > 0) {
            cout << "  [O+]: " << currentStock << " bag(s) available\n";
            totalCompatibleBags += currentStock;
        }
    }

    // 3. Logic for Specific Groups (A, B, AB)
    if (pType == "A") {
        // A- check
        currentStock = getAvailableStock(con, "A", "-"); //
        if (currentStock > 0) {
            cout << "  [A-]: " << currentStock << " bag(s) available\n";
            totalCompatibleBags += currentStock;
        }
        // A+ check
        if (pRh == "+") {
            currentStock = getAvailableStock(con, "A", "+"); //
            if (currentStock > 0) {
                cout << "  [A+]: " << currentStock << " bag(s) available\n";
                totalCompatibleBags += currentStock;
            }
        }
    }
    else if (pType == "B") {
        // B- check
        currentStock = getAvailableStock(con, "B", "-"); //
        if (currentStock > 0) {
            cout << "  [B-]: " << currentStock << " bag(s) available\n";
            totalCompatibleBags += currentStock;
        }
        // B+ check
        if (pRh == "+") {
            currentStock = getAvailableStock(con, "B", "+"); //
            if (currentStock > 0) {
                cout << "  [B+]: " << currentStock << " bag(s) available\n";
                totalCompatibleBags += currentStock;
            }
        }
    }
    else if (pType == "AB") {
        // AB- check
        currentStock = getAvailableStock(con, "A", "-"); //
        totalCompatibleBags += currentStock;
        currentStock = getAvailableStock(con, "B", "-"); //
        totalCompatibleBags += currentStock;
        currentStock = getAvailableStock(con, "AB", "-"); //
        if (currentStock > 0) {
            cout << "  [AB-]: " << currentStock << " bag(s) available\n";
            totalCompatibleBags += currentStock;
        }
        // AB+ check
        if (pRh == "+") {
            currentStock = getAvailableStock(con, "A", "+");
            totalCompatibleBags += currentStock;
            currentStock = getAvailableStock(con, "B", "+");
            totalCompatibleBags += currentStock;
            currentStock = getAvailableStock(con, "AB", "+"); //
            if (currentStock > 0) {
                cout << "  [AB+]: " << currentStock << " bag(s) available\n";
                totalCompatibleBags += currentStock;
            }
        }
    }

    cout << "--------------------------------------------------------\n";
    if (totalCompatibleBags > 0) {
        cout << " TOTAL COMPATIBLE STOCK: " << totalCompatibleBags << " bag(s)\n";
    }
    else {
        cout << " NO COMPATIBLE BLOOD AVAILABLE IN INVENTORY.\n";
    }
    cout << "========================================================\n";
}

void BloodMatching::createBloodRequestForPatient(
    Connection* con,
    int patientID,
    int quantityReq,
    int releasedQty,
    int pendingQty,
    string priority,
    int staffID
) {
    try {
        string status = "Pending";

        unique_ptr<PreparedStatement> pstmt(con->prepareStatement(
            "INSERT INTO BloodRequest "
            "(PatientID, StaffID, quantityReq, releasedQty, pendingQty, requestDate, priority, status, collectionStatus) "
            "VALUES (?, ?, ?, ?, ?, CURDATE(), ?, ?, 'Not Collected')"
        ));

        pstmt->setInt(1, patientID);
        pstmt->setInt(2, staffID);
        pstmt->setInt(3, quantityReq);
        pstmt->setInt(4, releasedQty);
        pstmt->setInt(5, pendingQty);
        pstmt->setString(6, priority);
        pstmt->setString(7, status);

        pstmt->executeUpdate();
    }
    catch (SQLException& e) {
        cout << "SQL Error: " << e.what() << endl;
    }
}

int BloodMatching::selectPatientPaged(sql::Connection* con) {
    const int pageSize = 10;
    int page = 0;
    char nav;

    while (true) {
        system("cls");
        cout << "===== SELECT PATIENT (PAGE " << page + 1 << ") =====\n\n";

        unique_ptr<sql::PreparedStatement> pstmt(
            con->prepareStatement(
                "SELECT PatientID, PatientName, PatientBloodType, PatientRhesus "
                "FROM patient "
                "ORDER BY PatientID "
                "LIMIT ? OFFSET ?"
            )
        );

        pstmt->setInt(1, pageSize);
        pstmt->setInt(2, page * pageSize);

        unique_ptr<sql::ResultSet> res(pstmt->executeQuery());

        bool hasData = false;

        cout << left
            << setw(6) << "ID"
            << setw(25) << "Name"
            << setw(10) << "Type"
            << "Rh\n";
        cout << string(50, '-') << endl;

        while (res->next()) {
            hasData = true;
            cout << left
                << setw(6) << res->getInt("PatientID")
                << setw(25) << res->getString("PatientName")
                << setw(10) << res->getString("PatientBloodType")
                << res->getString("PatientRhesus") << endl;
        }

        if (!hasData && page > 0) {
            page--;
            continue;
        }

        cout << "\n[N] Next  [P] Prev  [S] Select by ID  [Q] Cancel\n";
        cout << "Choice: ";
        cin >> nav;
        nav = toupper(nav);

        if (nav == 'N') page++;
        else if (nav == 'P' && page > 0) page--;
        else if (nav == 'S') {
            int id;
            cout << "Enter Patient ID: ";
            cin >> id;

            // Validate ID
            unique_ptr<sql::PreparedStatement> checkStmt(
                con->prepareStatement(
                    "SELECT PatientID FROM patient WHERE PatientID = ?"
                )
            );
            checkStmt->setInt(1, id);

            unique_ptr<sql::ResultSet> checkRes(checkStmt->executeQuery());

            if (checkRes->next()) {
                return id;   // ✅ VALID PATIENT
            }
            else {
                cout << "Patient ID not found.\n";
                system("pause");
            }
        }
        else if (nav == 'Q') {
            return -1;
        }
    }
}

void BloodMatching::processBloodRequest(sql::Connection* con, int staffID, const string& position)
{
    if (position != "Lab Officer") {
        cout << "\n[ACCESS DENIED] This function is restricted to Lab Officers only.\n";
        system("pause");
        return;
    }

    system("cls");
    cout << "=====================================================\n";
    cout << "          BLOOD REQUEST PROCESSING CENTER            \n";
    cout << "=====================================================\n\n";

    try {
        // 1. Show ONLY Pending / Partial requests
        unique_ptr<PreparedStatement> pstmt(con->prepareStatement(
            "SELECT br.RequestID, p.PatientName, p.PatientBloodType, p.PatientRhesus, "
            "br.quantityReq, br.releasedQty, br.pendingQty, br.priority, br.status "
            "FROM BloodRequest br "
            "JOIN patient p ON br.PatientID = p.PatientID "
            "WHERE br.status IN ('Pending', 'Partial') "
            "ORDER BY FIELD(br.priority, 'High', 'Medium', 'Low'), br.RequestID"
        ));

        unique_ptr<ResultSet> res(pstmt->executeQuery());

        bool found = false;
        cout << left << setw(6) << "ID"
            << setw(18) << "Patient"
            << setw(10) << "Type/Rh"
            << setw(10) << "Pending"
            << setw(12) << "Priority"
            << setw(12) << "Status" << endl;
        cout << string(75, '-') << endl;

        while (res->next()) {
            found = true;
            cout << left
                << setw(6) << res->getInt("RequestID")
                << setw(18) << res->getString("PatientName").substr(0, 17)
                << res->getString("PatientBloodType") << " " << setw(5) << res->getString("PatientRhesus")
                << setw(10) << res->getInt("pendingQty")
                << setw(12) << res->getString("priority")
                << setw(12) << res->getString("status") << endl;
        }

        if (!found) {
            cout << "\n[INFO] No pending blood requests found.\n";
            system("pause");
            return;
        }

        // 2. Select Request
        int requestID;
        cout << "\n> Enter Request ID to process (0 to cancel): ";
        cin >> requestID;
        if (requestID == 0) return;

        // 3. Fetch details for the chosen request
        unique_ptr<PreparedStatement> check(con->prepareStatement(
            "SELECT br.*, p.PatientBloodType, p.PatientRhesus "
            "FROM BloodRequest br JOIN patient p ON br.PatientID = p.PatientID "
            "WHERE br.RequestID = ?"
        ));
        check->setInt(1, requestID);
        unique_ptr<ResultSet> resReq(check->executeQuery());

        if (!resReq->next()) {
            cout << "❌ Invalid Request ID.\n";
            system("pause");
            return;
        }

        string patientType = resReq->getString("PatientBloodType");
        string patientRh = resReq->getString("PatientRhesus");
        int pending = resReq->getInt("pendingQty");
        int released = resReq->getInt("releasedQty");

        cout << "\n[ACTION] Approve available bags (A) / Back (B): ";
        char choice;
        cin >> choice;
        choice = toupper(choice);

        if (choice == 'A') {
            // --- SAFETY DOUBLE-VERIFICATION PROTOCOL ---
            string confirmType, confirmRh;
            cout << "\n-----------------------------------------------------";
            cout << "\n[LAB SAFETY VERIFICATION REQUIRED]";
            cout << "\nPatient requires: " << patientType << " " << patientRh;
            cout << "\n-----------------------------------------------------";
            cout << "\nRe-enter Blood Type for Cross-match: "; cin >> confirmType;
            cout << "\nRe-enter Rhesus (+/-) for Cross-match: "; cin >> confirmRh;

            if (confirmType != patientType || confirmRh != patientRh) {
                cout << "\nERROR: Data Mismatch! Safety protocol has blocked this approval.\n";
                cout << "Please verify the physical lab sample and try again.\n";
                system("pause");
                return;
            }

            // --- PROCEED WITH ALLOCATION ---
            int available = getAvailableStock(con, patientType, patientRh);

            if (available <= 0) {
                cout << "\n⚠️  OUT OF STOCK: No " << patientType << patientRh << " bags available in inventory.\n";
                cout << "Request status will remain 'Pending'.\n";
                system("pause");
                return;
            }

            int toApprove = (available >= pending) ? pending : available;

            // Update Inventory (Deduct using FIFO)
            unique_ptr<PreparedStatement> deduct(con->prepareStatement(
                "UPDATE blood SET quantity = quantity - ? "
                "WHERE bloodType = ? AND rhFactor = ? AND quantity > 0 "
                "ORDER BY ExpiryDate ASC LIMIT 1"
            ));
            deduct->setInt(1, toApprove);
            deduct->setString(2, patientType);
            deduct->setString(3, patientRh);
            deduct->executeUpdate();

            // Update Request Table
            int newReleased = released + toApprove;
            int newPending = pending - toApprove;
            string newStatus = (newPending == 0) ? "Approved" : "Partial";

            unique_ptr<PreparedStatement> updateReq(con->prepareStatement(
                "UPDATE bloodrequest SET releasedQty=?, pendingQty=?, status=? WHERE RequestID=?"
            ));
            updateReq->setInt(1, newReleased);
            updateReq->setInt(2, newPending);
            updateReq->setString(3, newStatus);
            updateReq->setInt(4, requestID);
            updateReq->executeUpdate();

            cout << "\n[SUCCESS] Verification passed. " << toApprove << " bag(s) allocated.\n";
            cout << "New Status: " << newStatus << endl;
        }
        else {
            cout << "\n[INFO] Operation cancelled.\n";
        }

    }
    catch (sql::SQLException& e) {
        cout << "\nDatabase Error: " << e.what() << endl;
    }
    system("pause");
}
void BloodMatching::editBloodRequest(sql::Connection* con, int staffID) {
    if (!con) return;
    int page = 0; const int pageSize = 10;

    while (true) {
        system("cls");
        cout << "========================================================\n";
        cout << "             EDIT MY PENDING REQUESTS                   \n";
        cout << "========================================================\n\n";

        unique_ptr<sql::PreparedStatement> pstmt(
            con->prepareStatement(
                "SELECT r.RequestID, p.PatientName, r.quantityReq, r.priority "
                "FROM BloodRequest r JOIN Patient p ON r.PatientID = p.PatientID "
                "WHERE r.staffID = ? AND r.status = 'Pending' "
                "ORDER BY r.requestDate DESC LIMIT ? OFFSET ?"
            )
        );
        pstmt->setInt(1, staffID);
        pstmt->setInt(2, pageSize);
        pstmt->setInt(3, page * pageSize);

        unique_ptr<sql::ResultSet> res(pstmt->executeQuery());
        cout << left << setw(6) << "ID" << setw(20) << "Patient" << setw(6) << "Qty" << "Priority\n";
        cout << string(50, '-') << endl;

        bool hasData = false;
        while (res->next()) {
            hasData = true;
            cout << left << setw(6) << res->getInt("RequestID")
                << setw(20) << res->getString("PatientName").substr(0, 19)
                << setw(6) << res->getInt("quantityReq")
                << res->getString("priority") << endl;
        }

        if (!hasData && page == 0) { cout << "No editable requests found.\n"; system("pause"); return; }

        cout << "\n[N] Next  [P] Prev  [S] Select  [Q] Exit\nChoice: ";
        char nav; cin >> nav; nav = toupper(nav);
        if (nav == 'Q') return;
        if (nav == 'N') { page++; continue; }
        if (nav == 'P' && page > 0) { page--; continue; }
        if (nav == 'S') {
            int reqID; cout << "Enter ID: "; cin >> reqID; cin.ignore();

            unique_ptr<sql::PreparedStatement> get(
                con->prepareStatement(
                    "SELECT r.quantityReq, r.releasedQty, r.priority, p.PatientBloodType, p.PatientRhesus "
                    "FROM BloodRequest r JOIN Patient p ON r.PatientID = p.PatientID "
                    "WHERE r.RequestID = ? AND r.staffID = ? AND r.status = 'Pending'"
                )
            );
            get->setInt(1, reqID); get->setInt(2, staffID);
            unique_ptr<sql::ResultSet> r(get->executeQuery());

            if (!r->next()) { cout << "Invalid ID.\n"; system("pause"); continue; }

            int oldQty = r->getInt("quantityReq");
            int relQty = r->getInt("releasedQty");
            string bType = r->getString("PatientBloodType");
            string bRh = r->getString("PatientRhesus");

            int newQty = oldQty; string input;
            cout << "New Quantity (Current " << oldQty << "): ";
            getline(cin, input); if (!input.empty()) newQty = stoi(input);

            // If reducing quantity below what was already released, restock the difference
            if (newQty < relQty) {
                int diff = relQty - newQty;
                unique_ptr<sql::PreparedStatement> restock(
                    con->prepareStatement("INSERT INTO Blood (BloodType, RhFactor, Quantity, ExpiryDate) VALUES (?, ?, ?, DATE_ADD(CURDATE(), INTERVAL 30 DAY))")
                );
                restock->setString(1, bType); restock->setString(2, bRh); restock->setInt(3, diff);
                restock->executeUpdate();

                unique_ptr<sql::PreparedStatement> up(con->prepareStatement("UPDATE BloodRequest SET quantityReq = ?, releasedQty = ? WHERE RequestID = ?"));
                up->setInt(1, newQty); up->setInt(2, newQty); up->setInt(3, reqID);
                up->executeUpdate();
                cout << "\n✅ Quantity reduced. " << diff << " bags returned to stock.\n";
            }
            else {
                unique_ptr<sql::PreparedStatement> up(con->prepareStatement("UPDATE BloodRequest SET quantityReq = ? WHERE RequestID = ?"));
                up->setInt(1, newQty); up->setInt(2, reqID);
                up->executeUpdate();
                cout << "\n✅ Request updated.\n";
            }
            system("pause");
        }
    }
}
void BloodMatching::cancelBloodRequest(sql::Connection* con, int staffID) {
    if (!con) return;

    system("cls");
    cout << "========================================================\n";
    cout << "             MY PENDING CANCELLATIONS                   \n";
    cout << "========================================================\n\n";

    try {
        // 1. Display ONLY requests created by this staff member
        unique_ptr<sql::PreparedStatement> pstmt(
            con->prepareStatement(
                "SELECT r.RequestID, p.PatientName, p.PatientBloodType, p.PatientRhesus, "
                "r.quantityReq, r.releasedQty, r.status "
                "FROM BloodRequest r "
                "JOIN Patient p ON r.PatientID = p.PatientID "
                "WHERE r.staffID = ? AND r.status IN ('Pending', 'Partial') "
                "ORDER BY r.requestDate DESC"
            )
        );
        pstmt->setInt(1, staffID);
        unique_ptr<sql::ResultSet> res(pstmt->executeQuery());

        cout << left << setw(6) << "ID" << setw(18) << "Patient" << setw(8) << "Type"
            << setw(6) << "Req" << setw(6) << "Rel" << "Status\n";
        cout << string(60, '-') << endl;

        bool found = false;
        while (res->next()) {
            found = true;
            string type = res->getString("PatientBloodType") + res->getString("PatientRhesus");
            cout << left << setw(6) << res->getInt("RequestID")
                << setw(18) << res->getString("PatientName").substr(0, 17)
                << setw(8) << type
                << setw(6) << res->getInt("quantityReq")
                << setw(6) << res->getInt("releasedQty")
                << res->getString("status") << endl;
        }

        if (!found) {
            cout << "\nYou have no pending requests to cancel.\n";
            system("pause"); return;
        }

        int reqID;
        cout << "\nEnter Request ID to cancel (0 to exit): ";
        cin >> reqID;
        if (reqID == 0) return;

        // 2. Double check ownership and get restock info
        unique_ptr<sql::PreparedStatement> check(
            con->prepareStatement(
                "SELECT r.releasedQty, p.PatientBloodType, p.PatientRhesus "
                "FROM BloodRequest r JOIN Patient p ON r.PatientID = p.PatientID "
                "WHERE r.RequestID = ? AND r.staffID = ?"
            )
        );
        check->setInt(1, reqID);
        check->setInt(2, staffID);
        unique_ptr<sql::ResultSet> details(check->executeQuery());

        if (!details->next()) {
            cout << "❌ Error: Request not found or not created by you.\n";
            system("pause"); return;
        }

        int qtyToReturn = details->getInt("releasedQty");
        string bType = details->getString("PatientBloodType");
        string bRh = details->getString("PatientRhesus");

        // 3. Execution
        unique_ptr<sql::PreparedStatement> up(
            con->prepareStatement("UPDATE BloodRequest SET status = 'Cancelled' WHERE RequestID = ?")
        );
        up->setInt(1, reqID);
        up->executeUpdate();

        if (qtyToReturn > 0) {
            unique_ptr<sql::PreparedStatement> restock(
                con->prepareStatement(
                    "INSERT INTO Blood (BloodType, RhFactor, Quantity, ExpiryDate) "
                    "VALUES (?, ?, ?, DATE_ADD(CURDATE(), INTERVAL 30 DAY))"
                )
            );
            restock->setString(1, bType);
            restock->setString(2, bRh);
            restock->setInt(3, qtyToReturn);
            restock->executeUpdate();
            cout << "\n✅ Request cancelled. " << qtyToReturn << " bags returned to stock.\n";
        }
        else {
            cout << "\n✅ Request cancelled successfully.\n";
        }

    }
    catch (sql::SQLException& e) { cout << "SQL Error: " << e.what() << endl; }
    system("pause");
}
void BloodMatching::searchBloodRequest(sql::Connection* con) {
    if (!con) return;

    int choice;
    system("cls");
    cout << "========================================================\n";
    cout << "               SEARCH BLOOD REQUESTS                    \n";
    cout << "========================================================\n";
    cout << " 1. Search by Request ID\n";
    cout << " 2. Search by Patient Name\n";
    cout << " 3. Search by Status\n";
    cout << " 0. Back\n";
    cout << "--------------------------------------------------------\n";
    cout << " Choice: ";
    cin >> choice;

    if (choice == 0) return;

    try {
        unique_ptr<sql::PreparedStatement> pstmt;
        string input;

        // Base Query String - Note the spaces at the end of each line
        string query = "SELECT r.RequestID, p.PatientName, r.quantityReq, "
            "r.priority, r.status, r.collectionStatus, r.requestDate "
            "FROM BloodRequest r "
            "JOIN Patient p ON r.PatientID = p.PatientID ";

        if (choice == 1) {
            int id;
            cout << "\n> Enter Request ID: ";
            cin >> id;
            pstmt.reset(con->prepareStatement(query + "WHERE r.RequestID = ?"));
            pstmt->setInt(1, id);
        }
        else if (choice == 2) {
            cout << "\n> Enter Patient Name (keyword): ";
            getline(cin >> ws, input);
            pstmt.reset(con->prepareStatement(query + "WHERE p.PatientName LIKE ?"));
            pstmt->setString(1, "%" + input + "%");
        }
        else if (choice == 3) {
            cout << "\n> Enter Status (Pending/Approved/Rejected): ";
            cin >> input;
            pstmt.reset(con->prepareStatement(query + "WHERE r.status = ?"));
            pstmt->setString(1, input);
        }

        unique_ptr<sql::ResultSet> res(pstmt->executeQuery());

        system("cls");
        cout << "========================== SEARCH RESULTS ==========================\n";
        cout << left << setw(6) << "ID"
            << setw(18) << "Patient"
            << setw(6) << "Qty"
            << setw(10) << "Priority"
            << setw(12) << "Status"
            << "Date\n";
        cout << string(70, '-') << endl;

        bool found = false;
        int count = 0;
        const int PAGE_SIZE = 10; // Smaller page size for better visibility

        while (res->next()) {
            found = true;
            if (count > 0 && count % PAGE_SIZE == 0) {
                cout << "\n[More results available] Press ENTER for next page...";
                cin.ignore(numeric_limits<streamsize>::max(), '\n');
                cin.get();
                system("cls");
                // Repeat Header
                cout << left << setw(6) << "ID" << setw(18) << "Patient" << setw(6) << "Qty"
                    << setw(10) << "Priority" << setw(12) << "Status" << "Date\n";
                cout << string(70, '-') << endl;
            }

            cout << left
                << setw(6) << res->getInt("RequestID")
                << setw(18) << res->getString("PatientName").substr(0, 17) // Truncate long names
                << setw(6) << res->getInt("quantityReq")
                << setw(10) << res->getString("priority")
                << setw(12) << res->getString("status")
                << res->getString("requestDate") << endl;
            count++;
        }

        if (!found) cout << "\n❌ No matching records found.\n";
        else cout << "\nTotal records found: " << count << endl;

    }
    catch (sql::SQLException& e) {
        cout << "\a\n  SQL Error: " << e.what() << endl;
    }

    system("pause");
}
int BloodMatching::getAvailableStock(Connection* con, string bloodType, string rh) {
    unique_ptr<PreparedStatement> stmt(
        con->prepareStatement(
            "SELECT SUM(Quantity) AS total FROM Blood "
            "WHERE BloodType = ? AND RhFactor = ? AND ExpiryDate > CURDATE() AND Quantity > 0"
        )
    );

    stmt->setString(1, bloodType);
    stmt->setString(2, rh);

    unique_ptr<ResultSet> res(stmt->executeQuery());

    if (res->next() && !res->isNull("total"))
        return res->getInt("total");

    return 0;
}
void BloodMatching::deductBloodStock(
    sql::Connection* con,
    string bloodType,
    string rh,
    int quantityNeeded
) {
    unique_ptr<PreparedStatement> stmt(
        con->prepareStatement(
            "SELECT BloodID, Quantity "
            "FROM Blood "
            "WHERE BloodType = ? AND RhFactor = ? AND ExpiryDate > CURDATE() "
            "ORDER BY ExpiryDate ASC"
        )
    );

    stmt->setString(1, bloodType);
    stmt->setString(2, rh);

    unique_ptr<ResultSet> res(stmt->executeQuery());

    int remaining = quantityNeeded;

    while (res->next() && remaining > 0) {
        int bloodID = res->getInt("BloodID");
        int qty = res->getInt("Quantity");

        if (qty <= remaining) {
            // delete row
            unique_ptr<PreparedStatement> del(
                con->prepareStatement(
                    "DELETE FROM Blood WHERE BloodID = ?"
                )
            );
            del->setInt(1, bloodID);
            del->executeUpdate();

            remaining -= qty;
        }
        else {
            // update quantity
            unique_ptr<PreparedStatement> upd(
                con->prepareStatement(
                    "UPDATE Blood SET Quantity = Quantity - ? "
                    "WHERE BloodID = ?"
                )
            );
            upd->setInt(1, remaining);
            upd->setInt(2, bloodID);
            upd->executeUpdate();

            remaining = 0;
        }
    }
}
int BloodMatching::getTotalCompatibleStock(sql::Connection* con, string type, string rh) {
    int total = 0;

    // Create a simple helper inside the function to reuse getAvailableStock
    auto add = [&](string t, string r) {
        total += getAvailableStock(con, t, r);
        };

    // Universal Donor
    add("O", "-");

    if (rh == "+") add("O", "+");

    if (type == "A") {
        add("A", "-");
        if (rh == "+") add("A", "+");
    }
    else if (type == "B") {
        add("B", "-");
        if (rh == "+") add("B", "+");
    }
    else if (type == "AB") {
        add("A", "-");
        add("B", "-");
        add("AB", "-");
        if (rh == "+") {
            add("A", "+");
            add("B", "+");
            add("AB", "+");
        }
    }

    return total;
}

void BloodMatching::deductCompatibleBloodStock(
    sql::Connection* con,
    string type,
    string rh,
    int qtyNeeded
) {
    int remaining = qtyNeeded;

    auto deduct = [&](string t, string r) {
        if (remaining <= 0) return;

        unique_ptr<sql::PreparedStatement> stmt(
            con->prepareStatement(
                "SELECT BloodID, Quantity FROM Blood "
                "WHERE BloodType=? AND RhFactor=? AND ExpiryDate > CURDATE() "
                "ORDER BY ExpiryDate ASC"
            )
        );
        stmt->setString(1, t);
        stmt->setString(2, r);

        unique_ptr<sql::ResultSet> res(stmt->executeQuery());

        while (res->next() && remaining > 0) {
            int id = res->getInt("BloodID");
            int qty = res->getInt("Quantity");

            if (qty <= remaining) {
                remaining -= qty;
                unique_ptr<sql::PreparedStatement> del(
                    con->prepareStatement(
                        "DELETE FROM Blood WHERE BloodID=?"
                    )
                );
                del->setInt(1, id);
                del->executeUpdate();
            }
            else {
                unique_ptr<sql::PreparedStatement> upd(
                    con->prepareStatement(
                        "UPDATE Blood SET Quantity = Quantity - ? WHERE BloodID=?"
                    )
                );
                upd->setInt(1, remaining);
                upd->setInt(2, id);
                upd->executeUpdate();
                remaining = 0;
            }
        }
        };

    if (type == "O" && rh == "-") {
        deduct("O", "-");
    }
    else if (type == "O" && rh == "+") {
        deduct("O", "-");
        deduct("O", "+");
    }
    else if (type == "A" && rh == "-") {
        deduct("O", "-");
        deduct("A", "-");
    }
    else if (type == "A" && rh == "+") {
        deduct("O", "-");
        deduct("O", "+");
        deduct("A", "-");
        deduct("A", "+");
    }
    else if (type == "B" && rh == "-") {
        deduct("O", "-");
        deduct("B", "-");
    }
    else if (type == "B" && rh == "+") {
        deduct("O", "-");
        deduct("O", "+");
        deduct("B", "-");
        deduct("B", "+");
    }
    else if (type == "AB" && rh == "-") {
        deduct("O", "-");
        deduct("A", "-");
        deduct("B", "-");
        deduct("AB", "-");
    }
    else if (type == "AB" && rh == "+") {
        deduct("O", "-"); deduct("O", "+");
        deduct("A", "-"); deduct("A", "+");
        deduct("B", "-"); deduct("B", "+");
        deduct("AB", "-"); deduct("AB", "+");
    }
}

void BloodMatching::updateCollectionStatus(sql::Connection* con, const string& position) {
    if (position != "Lab Officer") {
        cout << "\a\n Access Denied: Lab Officer privileges required.\n";
        system("pause");
        return;
    }

    int pageSize = 5;
    int currentPage = 0;
    char nav = 'n';

    do {
        system("cls");
        cout << "========================================================\n";
        cout << "            BLOOD COLLECTION MANAGEMENT                \n";
        cout << "========================================================\n";
        cout << "  ID   |  Current Collection Status                     \n";
        cout << "-------|------------------------------------------------\n";

        try {
            // Paging Query
            unique_ptr<sql::PreparedStatement> pstmt(
                con->prepareStatement(
                    "SELECT RequestID, collectionStatus FROM BloodRequest "
                    "WHERE status='Approved' LIMIT ? OFFSET ?"
                )
            );
            pstmt->setInt(1, pageSize);
            pstmt->setInt(2, currentPage * pageSize);

            unique_ptr<sql::ResultSet> res(pstmt->executeQuery());

            bool found = false;
            while (res->next()) {
                found = true;
                printf("  %-4d |  %-20s\n", res->getInt("RequestID"), res->getString("collectionStatus").c_str());
            }

            if (!found && currentPage == 0) {
                cout << "         No approved requests found.            \n";
            }

            cout << "========================================================\n";
            cout << "[N] Next Page  [P] Prev Page  [U] Update ID  [B] Back\n";
            cout << "Selection: ";
            cin >> nav;
            nav = tolower(nav);

            if (nav == 'n') {
                currentPage++;
            }
            else if (nav == 'p' && currentPage > 0) {
                currentPage--;
            }
            else if (nav == 'u') {
                int id;
                cout << "\nEnter Request ID to update: ";
                cin >> id;

                cout << "Mark as [C]ollected or [N]ot Collected? ";
                char c;
                cin >> c;
                string newStatus = (toupper(c) == 'C') ? "Collected" : "Not Collected";

                unique_ptr<sql::PreparedStatement> up(
                    con->prepareStatement("UPDATE BloodRequest SET collectionStatus=? WHERE RequestID=?")
                );
                up->setString(1, newStatus);
                up->setInt(2, id);

                if (up->executeUpdate()) {
                    cout << "\n Status updated successfully!";
                    system("pause");
                }
            }

        }
        catch (sql::SQLException& e) {
            cout << "Error: " << e.what() << endl;
            system("pause");
            break;
        }

    } while (nav != 'b');
}
void BloodMatching::viewMyRequestStatus(sql::Connection* con, int staffID) {
    system("cls");
    cout << "===== MY ACTIVE BLOOD REQUESTS =====\n\n";

    try {
        // 1. Updated SQL to include p.bloodType (assuming that is your column name)
        unique_ptr<PreparedStatement> pstmt(con->prepareStatement(
            "SELECT br.RequestID, p.PatientName, "
            "CONCAT(p.PatientBloodType, p.PatientRhesus) as FullBloodType, "
            "br.quantityReq, br.releasedQty, br.status, br.collectionStatus "
            "FROM BloodRequest br "
            "JOIN patient p ON br.PatientID = p.PatientID "
            "WHERE br.StaffID = ? "
            "AND br.status NOT IN ('Completed', 'Cancelled') "
            "ORDER BY br.requestDate DESC"
        ));

        pstmt->setInt(1, staffID);
        unique_ptr<ResultSet> res(pstmt->executeQuery());

        bool found = false;
        cout << left << setw(6) << "ID"
            << setw(18) << "Patient Name"
            << setw(8) << "Type"
            << setw(8) << "Req"
            << setw(8) << "Avail"
            << setw(15) << "Status"
            << "Collection" << endl;
        cout << string(80, '-') << endl;

        while (res->next()) {
            found = true;

            // Pastikan ejaan di dalam getString() sama tepat dengan 'as' dalam SQL
            string bType = res->getString("FullBloodType");
            string pName = res->getString("PatientName");
            string status = res->getString("status");
            string collect = res->getString("collectionStatus");

            cout << left << setw(6) << res->getInt("RequestID")
                << setw(18) << fit(pName, 17)
                << setw(10) << bType
                << setw(8) << res->getInt("quantityReq")
                << setw(8) << res->getInt("releasedQty")
                << setw(15) << status
                << collect << endl;
        }

        if (!found) {
            cout << "\nNo active requests at the moment.\n";
            system("pause");
            return;
        }

        // 2. Kemas kini status kutipan (Collection)
        char opt;
        cout << "\nUpdate collection status? (Y/N): ";
        cin >> opt;

        if (toupper(opt) != 'Y') return;

        int reqID;
        cout << "Enter Request ID: ";
        cin >> reqID;

        // Validasi ID dan Status
        unique_ptr<sql::PreparedStatement> check(
            con->prepareStatement(
                "SELECT status, quantityReq, releasedQty FROM BloodRequest WHERE RequestID = ? AND StaffID = ?"
            )
        );
        check->setInt(1, reqID);
        check->setInt(2, staffID);
        unique_ptr<sql::ResultSet> r(check->executeQuery());

        if (!r->next()) {
            cout << "\n❌ Invalid Request ID or you do not have permission.\n";
            system("pause");
            return;
        }

        string currentStatus = r->getString("status");

        // Hanya benarkan 'Collected' jika request sudah di-Approved oleh Lab Officer
        if (currentStatus != "Approved") {
            cout << "\n❌ Blood can only be collected if status is 'Approved'.\n";
            cout << "Current status is: " << currentStatus << endl;
            system("pause");
            return;
        }

        char c;
        cout << "Has the blood been collected from the lab? (Y/N): ";
        cin >> c;

        if (toupper(c) == 'Y') {
            con->setAutoCommit(false);
            try {

                int qReq = r->getInt("quantityReq");
                int qAvail = r->getInt("releasedQty");

                string finalStatus = (qAvail >= qReq) ? "Completed" : "Partial";

                unique_ptr<sql::PreparedStatement> update(
                    con->prepareStatement(
                        "UPDATE BloodRequest "
                        "SET collectionStatus = 'Collected', status = ? "
                        "WHERE RequestID = ? AND StaffID = ?"
                    )
                );
                update->setString(1, finalStatus);
                update->setInt(2, reqID);
                update->setInt(3, staffID);
                update->executeUpdate();

                con->commit();
                cout << "\n [SUCCESS] Blood marked as Collected. Status updated to: " << finalStatus << endl;
            }
            catch (SQLException& e) {
                con->rollback();
                throw e;
            }
            con->setAutoCommit(true);
        }
    }
    catch (sql::SQLException& e) {
        cout << "SQL Error: " << e.what() << endl;
    }

    system("pause");
}

