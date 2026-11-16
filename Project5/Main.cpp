#include <iostream>
#include <cppconn/driver.h>
#include <cppconn/connection.h>
#include <cppconn/prepared_statement.h>
#include <cppconn/resultset.h>
#include <cppconn/exception.h>
#include <functional>
#include <conio.h>
#include <limits>
#include <iomanip>

#include "donor.h"
#include "blood.h"
#include "bloodmatching.h"
#include "report.h"

using namespace std;
using namespace sql;

string hashPassword(const string& password) {
    hash<string> hasher;
    return to_string(hasher(password));
}

int loginStaff(Connection* con, string& position, string& staffName);
void updateStaff(sql::Connection* con);
void adminMenu(sql::Connection* con, int adminID, string adminName);
void addStaff(sql::Connection* con);
void deleteStaff(sql::Connection* con, int adminID);
void viewStaff(sql::Connection* con);
void donorMenu(sql::Connection* con, Donor& donor);

void displayBloodMenu(sql::Connection* con, Blood& blood);
void displayMatchingMenu(sql::Connection* con, BloodMatching& bloodmatching, string position, int staffID);
void displayReportMenu(sql::Connection* con, Report& report);


int main() {
    const string server = "tcp://127.0.0.1:3306";
    const string username = "root";
    const string password = "n@dhirah10594";
    const string schema = "blooddonationdb";

    Driver* driver;
    Connection* con = nullptr;

    try {
        driver = get_driver_instance();
        con = driver->connect(server, username, password);
        con->setSchema(schema);
        cout << "Database connection successful!\n";
    }
    catch (SQLException& e) {
        cout << "Could not connect to server. Error: " << e.what() << endl;
        system("pause");
        return 1;
    }

    bool systemExit = false;

    while (!systemExit) {
        int staffID = 0;
        string position = "";
        string staffName = "";

        // 1. LOGIN SECTION (Will return staffID if successful)
        staffID = loginStaff(con, position, staffName);
        if (staffID == -1) continue;

        // 2. MAIN MENU SECTION (Instant transition)
        bool logout = false;
        Donor donor;
        Blood blood;
        BloodMatching bloodmatching;
        Report report;
        if (position == "Administrator") {
            adminMenu(con, staffID, staffName);
            logout = true; 
        }
        else {
            
            do {
                system("cls");
                cout << "================================================\n";
                cout << "        BLOOD BANK SUPPLY CHAIN SYSTEM          \n";
                cout << "================================================\n";
                cout << " WELCOME, " << staffName << " (" << position << ")\n";
                cout << " ID: " << staffID << "\n";
                cout << "------------------------------------------------\n";

                // --- NOTIFICATION FEED FOR MEDICAL STAFF ---
                if (position == "Nurse" || position == "Doctor") {
                    try {
                        unique_ptr<PreparedStatement> feedPstmt(con->prepareStatement(
                            "SELECT r.RequestID, p.PatientName, "
                            "CONCAT(p.PatientBloodType, p.PatientRhesus) AS BloodType "
                            "FROM BloodRequest r "
                            "JOIN patient p ON r.PatientID = p.PatientID "
                            "WHERE r.StaffID = ? AND r.status IN ('Approved', 'Partial') " 
                            "ORDER BY r.requestDate DESC "
                            "LIMIT 5"
                        ));
                        feedPstmt->setInt(1, staffID);

                        unique_ptr<ResultSet> feedRes(feedPstmt->executeQuery());

                        if (feedRes->next()) {
                            cout << " [!] NOTIFICATION: APPROVED BLOOD REQUESTS\n";
                            do {
                                cout << "  - REQ #" << feedRes->getInt("RequestID") << ": "
                                    << feedRes->getString("PatientName") << " ["
                                    << feedRes->getString("BloodType") << "]\n";
                            } while (feedRes->next());

                            cout << "------------------------------------------------\n";
                        }
                    }
                    catch (SQLException& e) {
                        cout << "[DEBUG] Notification error: " << e.what() << endl;
                    }
                }

                cout << "1. Donor Management\n";
                cout << "2. Blood Stock Organisation\n";
                cout << "3. Blood Matching & Request\n";
                cout << "4. Generate Reports\n";
                cout << "5. Logout\n";
                cout << "6. Shutdown System\n";
                cout << "------------------------------------------------\n";
                cout << "Enter your choice: ";

                int choice;
                if (!(cin >> choice)) {
                    cin.clear();
                    cin.ignore(numeric_limits<streamsize>::max(), '\n');
                    continue;
                }
                cin.ignore(numeric_limits<streamsize>::max(), '\n');

                switch (choice) {
                case 1: { // DONOR MANAGEMENT
                    donorMenu(con, donor);
                    break;
                }
                case 2: { // STOCK MANAGEMENT
                    displayBloodMenu(con, blood);
                    break;
                }
                case 3: { // MATCHING & REQUEST
                    displayMatchingMenu(con, bloodmatching, position, staffID);
                    break;
                }
                case 4: { // REPORTS
                    displayReportMenu(con, report);
                    break;
                }
                case 5: // LOGOUT
                    logout = true;
                    break;
                case 6: // SHUTDOWN
                    logout = true;
                    systemExit = true;
                    break;
                default:
                    cout << "Invalid selection.\n";
                    system("pause");
                }
            } while (!logout);
        }
    }

    if (con) delete con;
    return 0;
}

// --- Login Implementation (Instant Transition Updated) ---

int loginStaff(Connection* con, string& position, string& staffName) {
    system("cls");
    cout << "==========================================\n";
    cout << "               STAFF LOGIN                \n";
    cout << "==========================================\n";

    int idInput;
    string password = "";

    cout << "Enter Staff ID (or 0 to exit): ";
    if (!(cin >> idInput)) {
        cin.clear();
        cin.ignore(numeric_limits<streamsize>::max(), '\n');
        return -1;
    }
    if (idInput == 0) exit(0);
    cin.ignore(numeric_limits<streamsize>::max(), '\n');

    cout << "Enter Password: ";
    char ch;
    while ((ch = _getch()) != '\r') {
        if (ch == '\b') {
            if (!password.empty()) {
                password.pop_back();
                cout << "\b \b";
            }
        }
        else {
            password += ch;
            cout << "*";
        }
    }
    cout << endl;

    string hashedPassword = hashPassword(password);

    try {
        unique_ptr<PreparedStatement> pstmt(con->prepareStatement(
            "SELECT StaffName, Position FROM staff WHERE StaffID = ? AND PasswordHash = ?"
        ));
        pstmt->setInt(1, idInput);
        pstmt->setString(2, hashedPassword);

        unique_ptr<ResultSet> res(pstmt->executeQuery());

        if (res->next()) {
            staffName = res->getString("StaffName");
            position = res->getString("Position");
            // TIADA redirecting/pause di sini untuk kelajuan
            return idInput;
        }
        else {
            cout << "\n Invalid ID or Password!\n";
            system("pause");
            return -1;
        }
    }
    catch (SQLException& e) {
        cout << "\nDatabase Error: " << e.what() << endl;
        system("pause");
        return -1;
    }
}
void adminMenu(sql::Connection* con, int adminID, string adminName) {
    int choice;
    do {
        system("cls");
        cout << "==========================================\n";
        cout << "        ADMINISTRATOR DASHBOARD           \n";
        cout << "        Welcome, " << adminName << "\n";
        cout << "==========================================\n";
        cout << "1. Add New Staff\n";
        cout << "2. View All Staff\n";
        cout << "3. Update Staff\n";
        cout << "4. Delete Staff\n";
        cout << "5. Logout\n";
        cout << "Enter choice: ";
        cin >> choice;

        switch (choice) {
        case 1: addStaff(con); break;
        case 2: viewStaff(con); break;
        case 3: updateStaff(con); break;
        case 4: deleteStaff(con, adminID); break;
        case 5: cout << "Logging out...\n"; break;
        default: cout << "Invalid choice!\n"; system("pause");
        }
    } while (choice != 5);
}
void addStaff(sql::Connection* con) {
    string name, pos, password;
    cout << "\n--- ADD NEW STAFF ---\n";
    cin.ignore();
    cout << "Enter Full Name: "; getline(cin, name);
    cout << "Enter Position (Lab Officer/Medical Assistant): "; getline(cin, pos);
    cout << "Enter Password: "; cin >> password;

    string hashed = hashPassword(password); // Using your existing hash function

    try {
        unique_ptr<sql::PreparedStatement> pstmt(con->prepareStatement(
            "INSERT INTO staff (StaffName, Position, PasswordHash) VALUES (?, ?, ?)"
        ));
        pstmt->setString(1, name);
        pstmt->setString(2, pos);
        pstmt->setString(3, hashed);
        pstmt->executeUpdate();

        cout << "\n[SUCCESS] New staff registered successfully!\n";
    }
    catch (sql::SQLException& e) {
        cout << "\n[ERROR] Could not add staff: " << e.what() << endl;
    }
    system("pause");
}

void updateStaff(sql::Connection* con) {
    int offset = 0;
    const int PAGE_SIZE = 10;

    while (true) {
        system("cls");
        cout << "=====================================================\n";
        cout << "             STAFF MANAGEMENT (UPDATE)               \n";
        cout << "=====================================================\n";

        try {
            // 1. Dapatkan jumlah total staff untuk kira total pages
            unique_ptr<sql::Statement> stmtCount(con->createStatement());
            unique_ptr<sql::ResultSet> resCount(stmtCount->executeQuery("SELECT COUNT(*) AS total FROM staff"));
            resCount->next();
            int totalStaff = resCount->getInt("total");
            int totalPages = (totalStaff + PAGE_SIZE - 1) / PAGE_SIZE;

            // 2. Query dengan LIMIT dan OFFSET
            unique_ptr<sql::PreparedStatement> pstmt(con->prepareStatement(
                "SELECT StaffID, StaffName, Position FROM staff ORDER BY StaffID ASC LIMIT ? OFFSET ?"
            ));
            pstmt->setInt(1, PAGE_SIZE);
            pstmt->setInt(2, offset);
            unique_ptr<sql::ResultSet> res(pstmt->executeQuery());

            cout << left << setw(10) << "ID" << setw(25) << "Staff Name" << setw(20) << "Position" << endl;
            cout << string(55, '-') << endl;

            bool hasData = false;
            while (res->next()) {
                hasData = true;
                cout << left << setw(10) << res->getInt("StaffID")
                    << setw(25) << res->getString("StaffName")
                    << setw(20) << res->getString("Position") << endl;
            }

            cout << string(55, '-') << endl;
            cout << " Page " << (offset / PAGE_SIZE + 1) << " of " << totalPages << endl;
            cout << " [N] Next | [P] Previous | [ID] Select ID | [Q] Quit: ";

            string input;
            cin >> input;

            if (toupper(input[0]) == 'N') {
                if (offset + PAGE_SIZE < totalStaff) offset += PAGE_SIZE;
            }
            else if (toupper(input[0]) == 'P') {
                if (offset - PAGE_SIZE >= 0) offset -= PAGE_SIZE;
            }
            else if (toupper(input[0]) == 'Q') {
                return;
            }
            else {
                // Input adalah StaffID
                int targetID = stoi(input);

                // Semak jika ID wujud
                unique_ptr<PreparedStatement> check(con->prepareStatement("SELECT StaffName, Position FROM staff WHERE StaffID = ?"));
                check->setInt(1, targetID);
                unique_ptr<ResultSet> resCheck(check->executeQuery());

                if (resCheck->next()) {
                    // --- PROSES UPDATE ---
                    system("cls");
                    cout << "UPDATING ID: " << targetID << endl;
                    cout << "1. Update Position\n2. Reset Password\n3. Back\nChoice: ";
                    int choice; cin >> choice;

                    if (choice == 1) {
                        string newPos;
                        cout << "New Position: "; cin.ignore(); getline(cin, newPos);
                        unique_ptr<PreparedStatement> up(con->prepareStatement("UPDATE staff SET Position = ? WHERE StaffID = ?"));
                        up->setString(1, newPos); up->setInt(2, targetID);
                        up->executeUpdate();
                        cout << "Updated!\n"; system("pause");
                    }
                    else if (choice == 2) {
                        string newPass;
                        cout << "New Password: "; cin >> newPass;
                        unique_ptr<PreparedStatement> up(con->prepareStatement("UPDATE staff SET PasswordHash = ? WHERE StaffID = ?"));
                        up->setString(1, hashPassword(newPass)); up->setInt(2, targetID);
                        up->executeUpdate();
                        cout << "Password Reset!\n"; system("pause");
                    }
                }
                else {
                    cout << "❌ Invalid ID!\n"; system("pause");
                }
            }
        }
        catch (sql::SQLException& e) {
            cout << "Error: " << e.what() << endl;
            system("pause");
            break;
        }
    }
}
void deleteStaff(sql::Connection* con, int adminID) {
    int targetID;
    cout << "\n--- DELETE STAFF ACCOUNT ---" << endl;
    cout << "Enter Staff ID to delete: ";
    cin >> targetID;

    // 1. Safety Check: Prevent self-deletion
    if (targetID == adminID) {
        cout << "❌ Error: You cannot delete your own administrator account!\n";
        system("pause");
        return;
    }

    try {
        // 2. Check if staff exists
        unique_ptr<sql::PreparedStatement> check(con->prepareStatement(
            "SELECT StaffName, Position FROM staff WHERE StaffID = ?"
        ));
        check->setInt(1, targetID);
        unique_ptr<sql::ResultSet> res(check->executeQuery());

        if (res->next()) {
            string name = res->getString("StaffName");
            string pos = res->getString("Position");

            cout << "WARNING: You are about to delete " << name << " (" << pos << ").\n";
            cout << "Are you sure? (Y/N): ";
            char confirm;
            cin >> confirm;

            if (toupper(confirm) == 'Y') {
                unique_ptr<sql::PreparedStatement> delStmt(con->prepareStatement(
                    "DELETE FROM staff WHERE StaffID = ?"
                ));
                delStmt->setInt(1, targetID);
                delStmt->executeUpdate();

                cout << "Staff member successfully removed from the system.\n";
            }
            else {
                cout << "Operation cancelled.\n";
            }
        }
        else {
            cout << "Error: Staff ID " << targetID << " not found.\n";
        }
    }
    catch (sql::SQLException& e) {
        // Handle Foreign Key constraints (e.g., if staff has processed requests)
        cout << "\nDatabase Error: Cannot delete staff. They may have linked records in the system.\n";
        cout << "Details: " << e.what() << endl;
    }
    system("pause");
}
void viewStaff(sql::Connection* con) {
    system("cls");
    cout << "=====================================================\n";
    cout << "                LIST OF REGISTERED STAFF             \n";
    cout << "=====================================================\n\n";

    try {
        unique_ptr<sql::Statement> stmt(con->createStatement());
        unique_ptr<sql::ResultSet> res(stmt->executeQuery("SELECT StaffID, StaffName, Position FROM staff ORDER BY StaffID ASC"));

        cout << left << setw(10) << "ID"
            << setw(25) << "Staff Name"
            << setw(20) << "Position" << endl;
        cout << string(55, '-') << endl;

        bool found = false;
        while (res->next()) {
            found = true;
            cout << left << setw(10) << res->getInt("StaffID")
                << setw(25) << res->getString("StaffName")
                << setw(20) << res->getString("Position") << endl;
        }

        if (!found) {
            cout << "\n[INFO] No staff members registered in the system.\n";
        }

    }
    catch (sql::SQLException& e) {
        cout << "\n❌ Database Error: " << e.what() << endl;
    }

    cout << "\n-----------------------------------------------------\n";
    system("pause");
}
void donorMenu(sql::Connection* con, Donor& donor) {
    int dChoice;
    do {
        system("cls");
        cout << "===== DONOR MANAGEMENT =====\n";
        cout << "1. Add Donor\n";
        cout << "2. Update Info\n";
        cout << "3. View All\n";
        cout << "4. Delete\n";
        cout << "5. Verify Eligibility\n";
        cout << "6. Identify Urgent Donors\n";
        cout << "7. Search\n";
        cout << "0. Back\n";
        cout << "Choice: ";

        if (!(cin >> dChoice)) {
            cin.clear();
            cin.ignore(1000, '\n');
            continue;
        }
        cin.ignore();

        switch (dChoice) {
        case 1: donor.addDonor(con); break;
        case 2: donor.updateDonor(con); break;
        case 3: donor.viewAllDonors(con); break;
        case 4: donor.deleteDonor(con); break;
        case 5: donor.checkEligibility(con); break;
        case 6: donor.urgentEligibleDonors(con); break;
        case 7: donor.searchMenu(con); break;
        case 0: return; // Exit menu
        default: cout << "Invalid choice!\n"; break;
        }

        if (dChoice >= 1 && dChoice <= 7) {
            system("pause");
        }
    } while (dChoice != 0);
}
void displayBloodMenu(sql::Connection* con, Blood& blood) {
    int sChoice;
    do {
        system("cls");
        cout << "===== 3.0 BLOOD STOCK MANAGEMENT =====\n";
        cout << "1. Register Blood Pack\n";
        cout << "2. Monitor Stock\n";
        cout << "3. Edit Blood Pack\n";
        cout << "4. Remove Pack\n";
        cout << "5. Critical Stock Alert\n";
        cout << "6. Expiry Check\n";
        cout << "7. Search\n";
        cout << "0. Back\n";
        cout << "Choice: ";

        if (!(cin >> sChoice)) {
            cin.clear();
            cin.ignore(1000, '\n');
            continue;
        }
        cin.ignore();

        switch (sChoice) {
        case 1: blood.addBloodPack(con); break;
        case 2: blood.viewStockSummary(con); break;
        case 3: blood.updateBloodPack(con); break;
        case 4: blood.removeBloodPack(con); break;
        case 5: blood.viewLowStock(con); break;
        case 6: blood.expiryAlert(con); break;
        case 7: blood.searchBloodPack(con); break;
        case 0: return; // Returns to the main menu
        default: cout << "Invalid choice!\n"; break;
        }

        if (sChoice >= 1 && sChoice <= 7) {
            system("pause");
        }
    } while (sChoice != 0);
}
void displayMatchingMenu(sql::Connection* con, BloodMatching& bloodmatching, string position, int staffID) {
    int rChoice;
    do {
        system("cls");
        cout << "===== 4.0 BLOOD MATCHING & REQUEST =====\n";

        // Role-Based Menu Display
        if (position == "Nurse" || position == "Doctor") {
            cout << "1. Patient Management\n";
            cout << "2. Create Request\n";
            cout << "3. My Requests\n";
            cout << "0. Back\n";
            cout << "Choice: ";

            if (!(cin >> rChoice)) { cin.clear(); cin.ignore(1000, '\n'); continue; }
            cin.ignore();

            switch (rChoice) {
            case 1: bloodmatching.patientMenu(con); break;
            case 2: bloodmatching.matchBloodForPatient(con, staffID); break;
            case 3: bloodmatching.bloodRequestMenu(con, staffID); break;
            case 0: return;
            default: cout << "Invalid choice!\n"; system("pause"); break;
            }
        }
        else {
            // Options for Admin/Management/Other Roles
            cout << "1. Process Requests\n";
            cout << "2. Update Collection\n";
            cout << "3. Search\n";
            cout << "0. Back\n";
            cout << "Choice: ";

            if (!(cin >> rChoice)) { cin.clear(); cin.ignore(1000, '\n'); continue; }
            cin.ignore();

            switch (rChoice) {
            case 1: bloodmatching.processBloodRequest(con, staffID, position); break;
            case 2: bloodmatching.updateCollectionStatus(con, position); break;
            case 3: bloodmatching.searchBloodRequest(con); break;
            case 0: return;
            default: cout << "Invalid choice!\n"; system("pause"); break;
            }
        }
    } while (rChoice != 0);
}
void displayReportMenu(sql::Connection* con, Report& report) {
    int repChoice;
    do {
        system("cls");
        cout << "================================================\n";
        cout << "            ANALYTICS & REPORTS                 \n";
        cout << "================================================\n";
        cout << "1. Monthly Supply VS Demand\n";
        cout << "2. Annual Blood Type Demand\n";
        cout << "3. Donor Activity Report\n";
        cout << "0. Back to Main Menu\n";
        cout << "------------------------------------------------\n";
        cout << "Choice: ";

        if (!(cin >> repChoice)) {
            cin.clear();
            cin.ignore(1000, '\n');
            continue;
        }
        cin.ignore();

        switch (repChoice) {
        case 1: report.monthlyStockMovement(con); break;
        case 2: report.mostRequestedBloodTypes(con); break;
        case 3: report.advancedDonorAnalytics(con); break;
        case 0: return; // Returns to main menu
        default: cout << "Invalid choice!\n"; break;
        }

        if (repChoice != 0) {
            system("pause");
        }
    } while (repChoice != 0);
}