#include "report.h"
#include <iostream>
#include <iomanip>
#include <sstream>
#include <vector>
#include <string>
#include <algorithm>
#include <cppconn/prepared_statement.h>
#include <cppconn/resultset.h>
#include <cppconn/exception.h>
#include <fstream>
#include <windows.h>
#include <shellapi.h>

using namespace std;
using namespace sql;

void setHeader() {
    cout << "============================================================\n";
}
void Report::monthlyStockMovement(sql::Connection* con) {
    system("cls");
    cout << "============================================================\n";
    cout << "           SUPPLY & DEMAND OPERATIONAL AUDIT\n";
    cout << "============================================================\n";

    int month, year;
    cout << "Enter Month (1-12): "; cin >> month;
    cout << "Enter Year (YYYY): "; cin >> year;
    cin.ignore();

    string fileName = "Monthly_Audit_Report_" + to_string(month) + "_" + to_string(year) + ".html";
    ofstream html(fileName);

    // HTML Styling and Header
    html << "<html><head><style>body{font-family:Arial; margin:40px;} table{border-collapse:collapse;width:100%;} "
        << "th,td{border:1px solid #ddd;padding:12px;text-align:left;} th{background-color:#b30000;color:white;} "
        << ".stats-box{padding:20px;background:#f4f4f4;margin-bottom:20px;border-left:8px solid #b30000;}"
        << ".footer{margin-top:30px; font-size:0.8em; color:#666;}</style></head><body>";
    html << "<h1>Blood Bank Supply Operational Audit</h1>";

    try {
        // SQL optimized for your specific column values: 'Collected' and 'Not Collected'
        unique_ptr<PreparedStatement> stmt(con->prepareStatement(
            "SELECT "
            "(SELECT IFNULL(SUM(Quantity), 0) FROM blood "
            " WHERE MONTH(DonationDate) = ? AND YEAR(DonationDate) = ?) AS TotalSupply, "

            "(SELECT IFNULL(SUM(quantityReq), 0) FROM bloodrequest "
            " WHERE MONTH(requestDate) = ? AND YEAR(requestDate) = ?) AS TotalRequested, "

            "(SELECT IFNULL(SUM(CASE WHEN collectionStatus = 'Collected' THEN releasedQty ELSE 0 END), 0) "
            " FROM bloodrequest WHERE MONTH(requestDate) = ? AND YEAR(requestDate) = ?) AS TotalCollected, "

            "(SELECT IFNULL(SUM(CASE WHEN collectionStatus = 'Not Collected' AND releasedQty > 0 THEN releasedQty ELSE 0 END), 0) "
            " FROM bloodrequest WHERE MONTH(requestDate) = ? AND YEAR(requestDate) = ?) AS TotalAwaiting, "

            "(SELECT IFNULL(SUM(pendingQty), 0) FROM bloodrequest "
            " WHERE MONTH(requestDate) = ? AND YEAR(requestDate) = ?) AS TotalStillWaiting, "

            "(SELECT IFNULL(SUM(CASE WHEN status = 'Cancelled' THEN quantityReq ELSE 0 END), 0) "
            " FROM bloodrequest WHERE MONTH(requestDate) = ? AND YEAR(requestDate) = ?) AS TotalCancelled"
        ));

        // FIX: Loop through all 12 parameters (6 pairs of Month/Year)
        for (int i = 1; i <= 11; i += 2) {
            stmt->setInt(i, month);      // Sets Month for 1, 3, 5, 7, 9, 11
            stmt->setInt(i + 1, year);   // Sets Year for 2, 4, 6, 8, 10, 12
        }

        unique_ptr<ResultSet> res(stmt->executeQuery());
        res->next();

        double supply = res->getDouble("TotalSupply");
        double req = res->getDouble("TotalRequested");
        double collected = res->getDouble("TotalCollected");
        double awaiting = res->getDouble("TotalAwaiting");
        double wait = res->getDouble("TotalStillWaiting");
        double can = res->getDouble("TotalCancelled");

        // KPI Calculations
        double physicalFulfillment = (req > 0) ? (collected / req) * 100.0 : 0.0;
        double deficitRate = (req > 0) ? (wait / req) * 100.0 : 0.0;

        // --- CONSOLE OUTPUT ---
        cout << fixed << setprecision(2);
        cout << "\n[ PERIOD: " << month << "/" << year << " ]\n";
        cout << "------------------------------------------------------------\n";
        cout << left << setw(35) << "New Supply (Donations):" << supply << " bags\n";
        cout << left << setw(35) << "Gross Demand (Requested):" << req << " bags\n";
        cout << "------------------------------------------------------------\n";
        cout << " COLLECTION STATUS BREAKDOWN:\n";
        cout << "  - Physically Collected     :" << collected << " bags\n";
        cout << "  - Awaiting Pickup          :" << awaiting << " bags\n";
        cout << "  - Cancelled Requests       :" << can << " bags\n";
        cout << "  - Stock Deficit (Pending)  :" << wait << " bags\n";
        cout << "------------------------------------------------------------\n";
        cout << left << setw(35) << "Physical Fulfillment Rate:" << physicalFulfillment << " %\n";
        cout << left << setw(35) << "Stock Deficit Rate:" << deficitRate << " %\n";

        // --- HTML REPORT CONTENT ---
        html << "<div class='stats-box'>"
            << "<h3>Summary for " << month << "/" << year << "</h3>"
            << "<p>Total New Supply: <b>" << (int)supply << " bags</b></p>"
            << "<p>Total Gross Demand: <b>" << (int)req << " bags</b></p>"
            << "</div>";

        html << "<table>"
            << "<tr><th>Audit Category</th><th>Bags</th><th>Percentage of Demand</th></tr>"
            << "<tr><td>Approved and Collected</td><td>" << (int)collected << "</td><td>" << physicalFulfillment << "%</td></tr>"
            << "<tr><td>Approved (Not Collected)</td><td>" << (int)awaiting << "</td><td>" << (req > 0 ? (awaiting / req) * 100 : 0) << "%</td></tr>"
            << "<tr><td>Stock Deficit (Unfulfilled)</td><td>" << (int)wait << "</td><td>" << deficitRate << "%</td></tr>"
            << "<tr><td>Cancelled</td><td>" << (int)can << "</td><td>-</td></tr>"
            << "</table>";

        // --- STRATEGIC ANALYSIS LOGIC ---
        string analysisMsg;
        if (req == 0) analysisMsg = "No request activity recorded for this period.";
        else if (awaiting > (supply * 0.4)) analysisMsg = "LOGISTICS WARNING: High volume of blood is approved but not collected. Potential communication gap with wards.";
        else if (wait > 0) analysisMsg = "SUPPLY CRITICAL: Immediate donation drives required to address stock deficit.";
        else if (physicalFulfillment >= 85.0) analysisMsg = "OPTIMAL: High efficiency in both approval and physical collection workflows.";
        else analysisMsg = "STABLE: System is operating within normal parameters.";

        // Display Analysis in Console
        cout << "\n[ STRATEGIC ANALYSIS ]: " << analysisMsg << "\n";

        // Write Analysis to HTML
        html << "<h3>Strategic Analysis</h3>"
            << "<p style='padding:15px; background:#f9f9f9; border-left:5px solid #b30000; font-weight:bold;'>"
            << analysisMsg << "</p>";

        html << "<div class='footer'>Generated on 2026-01-11 | Blood Bank Supply Management System</div>"
            << "</body></html>";
        html.close();

        cout << "\nAudit Report successfully exported to: " << fileName << "\n";
        ShellExecuteA(NULL, "open", fileName.c_str(), NULL, NULL, SW_SHOWNORMAL);
        char choice;
        cout << "\nView detailed list of approved but not collected requests?\n";
        cout << "1. Yes\n0. No\nChoice: ";
        cin >> choice;

        if (choice == '1') {
            viewApprovedNotCollected(con);
        }


    }
    catch (SQLException& e) {
        cout << "Database Error: " << e.what() << endl;
    }
}
void Report::mostRequestedBloodTypes(sql::Connection* con) {
    system("cls");
    int targetYear;
    cout << "============================================================\n";
    cout << "            ANNUAL BLOOD TYPE DEMAND ANALYSIS               \n";
    cout << "============================================================\n";
    cout << "Enter Year for Analysis (e.g., 2025): ";

    if (!(cin >> targetYear)) {
        cin.clear();
        cin.ignore(1000, '\n');
        return;
    }

    string fileName = "Annual_Demand_Report_" + to_string(targetYear) + ".html";
    ofstream html(fileName);
    writeHTMLHeader(html, "Annual Blood Type Demand Analysis - " + to_string(targetYear));

    try {
        unique_ptr<PreparedStatement> totalStmt(con->prepareStatement(
            "SELECT SUM(quantityReq) as grand_total FROM bloodrequest "
            "WHERE status != 'Cancelled' AND YEAR(requestDate) = ?"
        ));
        totalStmt->setInt(1, targetYear);
        unique_ptr<ResultSet> totalRes(totalStmt->executeQuery());

        double grandTotal = 0;
        if (totalRes->next()) grandTotal = totalRes->getDouble("grand_total");

        if (grandTotal <= 0) {
            cout << "\n [!] No demand records found for " << targetYear << ".\n";
            html << "<p style='text-align:center; color:red;'>No demand records found for this year.</p>";
        }
        else {
            unique_ptr<PreparedStatement> pstmt(con->prepareStatement(
                "SELECT p.PatientBloodType, p.PatientRhesus, SUM(r.quantityReq) as total_qty "
                "FROM bloodrequest r JOIN patient p ON r.PatientID = p.PatientID "
                "WHERE r.status != 'Cancelled' AND YEAR(r.requestDate) = ? "
                "GROUP BY p.PatientBloodType, p.PatientRhesus "
                "ORDER BY total_qty DESC"
            ));
            pstmt->setInt(1, targetYear);
            unique_ptr<ResultSet> res(pstmt->executeQuery());

            // --- HEADER KONSOL ---
            cout << "\n Total Annual Demand: " << (int)grandTotal << " bags\n";
            cout << " Distribution: Blood Type vs Demand Percentage\n";
            cout << "-------------------------------------------------------------------------\n";

           
            html << "<div class='stats-box'><h3>Summary of Year " << targetYear << "</h3>"
                << "<p>Total Cumulative Demand: <b>" << (int)grandTotal << " bags</b></p></div>"
                << "<table><tr><th>Blood Type</th><th>Quantity</th><th>Distribution Graph</th></tr>";

            while (res->next()) {
                string type = res->getString("PatientBloodType") + res->getString("PatientRhesus");
                int qty = res->getInt("total_qty");
                double demandPct = (qty / grandTotal) * 100;

                // --- CONSOLE OUTPUT (Detailed & Spaced) ---
                // 1. Baris kosong atas
                cout << left << setw(6) << "" << " | " << endl;

                // 2. Baris Graf Utama
                cout << left << setw(6) << type << " | ";
                int barWidth = static_cast<int>(demandPct / 2); // 1 char = 2%

                cout << "\x1b[91m"; // Warna Merah
                for (int i = 0; i < barWidth; i++) cout << (char)219;
                cout << "\x1b[0m " << fixed << setprecision(1) << demandPct << "% (" << qty << " bags)\n";

                // 3. Baris kosong bawah
                cout << left << setw(6) << "" << " | " << endl;

                // --- HTML OUTPUT ---
                html << "<tr><td style='font-weight:bold;'>" << type << "</td><td>" << qty << " bags</td><td>"
                    << "<div style='background:#eee; width:100%; border-radius:10px;'>"
                    << "<div style='background:#b30000; color:white; text-align:right; padding:2px 10px; "
                    << "font-size:12px; border-radius:10px; width:" << (demandPct < 5 ? 5 : demandPct) << "%;'>"
                    << fixed << setprecision(1) << demandPct << "%</div></div></td></tr>";
            }

            // --- SKALA PERATUSAN (KONSOL) ---
            cout << "-------|-----------------------------------------------------------------\n";
            cout << " SCALE | 0%        20%       40%       60%       80%       100%\n";
            cout << "       | |---------|---------|---------|---------|---------|\n";
            cout << "-------------------------------------------------------------------------\n";

            html << "</table>";
        }

        html << "<div class='footer'>Generated by Blood Bank Management System Audit Tool</div></body></html>";
        html.close();

        cout << "\nVisual report generated: " << fileName << "\n";
        ShellExecuteA(NULL, "open", fileName.c_str(), NULL, NULL, SW_SHOWNORMAL);

    }
    catch (SQLException& e) { cout << "Database Error: " << e.what(); }

    cout << "\nView detailed list? (y/n): ";
    char c; cin >> c;
    if (tolower(c) == 'y') viewDetailedRequestsByBloodType(con, targetYear);
}
// 3. LAPORAN PRESTASI TAHUNAN (ANNUAL SUMMARY) - *BARU*
void Report::annualSystemPerformance(sql::Connection* con) {
    system("cls");
    int year;
    cout << "============================================================\n";
    cout << "             ANNUAL SYSTEM PERFORMANCE AUDIT\n";
    cout << "============================================================\n";
    cout << "Enter Year: "; cin >> year;

    string fileName = "Annual_Performance_" + to_string(year) + ".html";
    ofstream html(fileName);
    writeHTMLHeader(html, "System Performance Audit - " + to_string(year));

    string monthNames[] = { "", "Jan", "Feb", "Mar", "Apr", "May", "Jun",
                             "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };

    try {
        unique_ptr<PreparedStatement> pstmt(con->prepareStatement(
            "SELECT MONTH(requestDate) as m, "
            "SUM(quantityReq) as req, "
            "SUM(CASE WHEN status='Approved' THEN quantityReq ELSE 0 END) as app "
            "FROM bloodrequest WHERE YEAR(requestDate) = ? "
            "GROUP BY MONTH(requestDate) ORDER BY m ASC"
        ));
        pstmt->setInt(1, year);
        unique_ptr<ResultSet> res(pstmt->executeQuery());

        // --- HEADER KONSOL ---
        cout << "\n[ PERFORMANCE TREND: SUCCESS RATE BY MONTH ]\n";
        cout << "------------------------------------------------------------\n";

        // --- HEADER HTML ---
        html << "<h3>Fulfillment Performance Summary (" << year << ")</h3>";
        html << "<table><tr><th>Month</th><th>Demand</th><th>Fulfilled</th><th>Success Rate</th></tr>";

        bool hasData = false;
        while (res->next()) {
            hasData = true;
            int monthNum = res->getInt("m");
            int r = res->getInt("req");
            int a = res->getInt("app");
            double successRate = (r > 0) ? (static_cast<double>(a) / r) * 100 : 0;

            // --- OUTPUT KONSOL (DETAILED GRAPH) ---
            // 1. Selang atas
            cout << left << setw(6) << "" << " | " << endl;

            // 2. Baris Graf
            cout << left << setw(6) << monthNames[monthNum] << " | ";
            int barWidth = static_cast<int>(successRate / 2); // 1 blok = 2%

            cout << "\x1b[92m"; // Hijau untuk performance
            for (int i = 0; i < barWidth; i++) cout << (char)219;
            cout << "\x1b[0m " << fixed << setprecision(1) << successRate << "%\n";

            // 3. Selang bawah
            cout << left << setw(6) << "" << " | " << endl;

            // --- OUTPUT HTML ---
            html << "<tr><td>" << monthNames[monthNum] << "</td><td>" << r << "</td><td>" << a
                << "</td><td style='font-weight:bold; color:" << (successRate < 50 ? "red" : "green") << "'>"
                << fixed << setprecision(1) << successRate << "%</td></tr>";
        }

        if (hasData) {
            // 4. Skala Peratusan Konsol
            cout << "-------|-----------------------------------------------------------------\n";
            cout << " SCALE | 0%        20%       40%       60%       80%       100%\n";
            cout << "       | |---------|---------|---------|---------|---------|\n";
            cout << "-------------------------------------------------------------------------\n";
        }
        else {
            cout << "\n No records found for " << year << endl;
        }

        html << "</table></body></html>";
        html.close();

        cout << "\nReport generated: " << fileName << endl;
        ShellExecuteA(NULL, "open", fileName.c_str(), NULL, NULL, SW_SHOWNORMAL);

    }
    catch (SQLException& e) { cout << "Error: " << e.what(); }
    system("pause");
}
void Report::advancedDonorAnalytics(sql::Connection* con) {
    system("cls");
    int duration;
    cout << "============================================================\n";
    cout << "          DONOR ACTIVITY & STRATEGIC ANALYSIS\n";
    cout << "============================================================\n";
    cout << "Enter analysis window (last X months): ";
    cin >> duration;

    string fileName = "Strategic_Donor_Report.html";
    ofstream html(fileName);

    // HTML Header and Advanced Styling
    html << "<html><head><style>body{font-family:Arial; margin:40px;} table{border-collapse:collapse;width:100%;margin-bottom:25px;} "
        << "th,td{border:1px solid #ddd;padding:12px;text-align:left;} th{background-color:#004085;color:white;} "
        << ".stats-box{padding:20px;margin-bottom:20px;border-radius:8px;background:#f8f9fa;border-left:5px solid #004085;}"
        << ".urgent-box{padding:20px;margin-bottom:20px;border-radius:8px;background:#fff5f5;border-left:5px solid #b30000;}"
        << ".footer{margin-top:30px; font-size:0.8em; color:#666;}</style></head><body>"
        << "<h1>Blood Bank Supply Strategic Report</h1>";

    try {
        // [1] PERIOD STATISTICS (Historical summary from 'blood' table)
        unique_ptr<PreparedStatement> pstmtStats(con->prepareStatement(
            "SELECT COUNT(DISTINCT DonorID) as ActiveDonors, SUM(Quantity) as TotalBags "
            "FROM blood WHERE DonationDate >= DATE_SUB(CURDATE(), INTERVAL ? MONTH)"
        ));
        pstmtStats->setInt(1, duration);
        unique_ptr<ResultSet> resStats(pstmtStats->executeQuery());
        resStats->next();

        // Independent query for most active type combination
        unique_ptr<Statement> stmt(con->createStatement());
        unique_ptr<ResultSet> resMost(stmt->executeQuery(
            "SELECT BloodType, RhFactor FROM blood GROUP BY BloodType, RhFactor ORDER BY COUNT(*) DESC LIMIT 1"
        ));
        string mostActiveType = (resMost->next()) ? resMost->getString("BloodType") + resMost->getString("RhFactor") : "N/A";

        // [2] SUPPLY FORECAST (Checking eligibility from 'donor' table)
        unique_ptr<PreparedStatement> pstmtFore(con->prepareStatement(
            "SELECT COUNT(*) as Potential, "
            "SUM(CASE WHEN donorBloodType = 'O+' THEN 1 ELSE 0 END) as UrgentOPlus, "
            "SUM(CASE WHEN donorBloodType = 'AB+' THEN 1 ELSE 0 END) as StatsABPlus "
            "FROM donor WHERE nextDonation <= DATE_ADD(CURDATE(), INTERVAL 30 DAY)"
        ));
        unique_ptr<ResultSet> resFore(pstmtFore->executeQuery());
        resFore->next();

        unique_ptr<ResultSet> resMonth(stmt->executeQuery("SELECT DATE_FORMAT(DATE_ADD(CURDATE(), INTERVAL 1 MONTH), '%M %Y') as NextMonth"));
        resMonth->next();
        string nextMonthName = resMonth->getString("NextMonth");

        // --- CONSOLE OUTPUT: ACTIVITY REPORT ---
        cout << "\n============================================================\n";
        cout << "       DONOR ACTIVITY REPORT (LAST " << duration << " MONTHS)\n";
        cout << "============================================================\n";
        cout << " [PERIOD STATISTICS]\n";
        cout << left << setw(25) << " Total Active Donors:" << resStats->getInt("ActiveDonors") << endl;
        cout << left << setw(25) << " New Bags Collected:" << resStats->getInt("TotalBags") << endl;
        cout << left << setw(25) << " Most Active Type:" << mostActiveType << endl;
        cout << "------------------------------------------------------------\n";

        // [3] DETAILED ACTIVITY LIST
        cout << " [ACTIVE DONORS IN THIS PERIOD]\n";
        cout << left << setw(10) << "ID" << setw(10) << "Type" << setw(15) << "Date" << "Bags" << endl;
        cout << "------------------------------------------------------------\n";

        unique_ptr<PreparedStatement> pstmtList(con->prepareStatement(
            "SELECT DonorID, BloodType, RhFactor, DonationDate, Quantity "
            "FROM blood WHERE DonationDate >= DATE_SUB(CURDATE(), INTERVAL ? MONTH) ORDER BY DonationDate DESC"
        ));
        pstmtList->setInt(1, duration);
        unique_ptr<ResultSet> resList(pstmtList->executeQuery());

        html << "<h3>Active Donor List (Period Log)</h3><table><tr><th>Donor ID</th><th>Type</th><th>Donation Date</th><th>Bags</th></tr>";

        while (resList->next()) {
            string type = resList->getString("BloodType") + resList->getString("RhFactor");
            cout << left << setw(10) << resList->getString("DonorID")
                << setw(10) << type
                << setw(15) << resList->getString("DonationDate")
                << resList->getInt("Quantity") << endl;

            html << "<tr><td>" << resList->getString("DonorID") << "</td><td>" << type
                << "</td><td>" << resList->getString("DonationDate") << "</td><td>" << resList->getInt("Quantity") << "</td></tr>";
        }
        html << "</table>";

        // [4] STRATEGIC ANALYSIS & RETENTION
        unique_ptr<ResultSet> resRet(stmt->executeQuery(
            "SELECT SUM(CASE WHEN DATEDIFF(CURDATE(), lastDonation) > 365 THEN 1 ELSE 0 END) as AtRisk FROM donor"
        ));
        resRet->next();

        string analysisMsg;
        if (resFore->getInt("Potential") < 5) analysisMsg = "CRITICAL FORECAST: Eligible donor pool is low. Urgent recruitment needed.";
        else if (resRet->getInt("AtRisk") > 10) analysisMsg = "RETENTION WARNING: High number of inactive donors (>1 year). Plan a win-back campaign.";
        else analysisMsg = "STABLE: Donor activity and retention are within healthy parameters.";

        cout << "------------------------------------------------------------\n";
        cout << " [STRATEGIC ANALYSIS]\n";
        cout << " * Next Month Potential : " << resFore->getInt("Potential") << " donors\n";
        cout << " * Priority O+ Alerts   : " << resFore->getInt("UrgentOPlus") << "\n";
        cout << " * Strategic Status     : " << analysisMsg << "\n";

        // HTML Strategic Section
        html << "<div class='stats-box'><h3>Supply Forecast: " << nextMonthName << "</h3>"
            << "<p>Predicted Eligibility: <b>" << resFore->getInt("Potential") << " donors</b></p>"
            << "<p>Priority Call (O+): <b>" << resFore->getInt("UrgentOPlus") << "</b></p>"
            << "<p>Priority Call (AB+): <b>" << resFore->getInt("StatsABPlus") << "</b></p></div>";

        html << "<div class='urgent-box'><h3>Strategic Analysis</h3><p>" << analysisMsg << "</p></div>";
        html << "<div class='footer'>Generated on 2026-01-11 | Blood Bank Supply System</div></body></html>";

        html.close();
        cout << "\n✅ Report exported and opening: " << fileName << endl;
        ShellExecuteA(NULL, "open", fileName.c_str(), NULL, NULL, SW_SHOWNORMAL);

    }
    catch (SQLException& e) { cout << "\n[!] Database Error: " << e.what() << endl; }

    cout << "\n";
    system("pause");
}
void Report::viewDetailedRequestsByBloodType(sql::Connection* con, int targetYear) {
    system("cls");
    cout << "=============================================================\n";
    cout << "      DETAILED REQUEST VIEW BY BLOOD TYPE (" << targetYear << ")\n";
    cout << "=============================================================\n\n";

    try {
        // Ambil senarai jenis darah yang ada rekod pada tahun tersebut
        unique_ptr<sql::PreparedStatement> typeStmt(con->prepareStatement(
            "SELECT DISTINCT p.PatientBloodType, p.PatientRhesus "
            "FROM bloodrequest r JOIN patient p ON r.PatientID = p.PatientID "
            "WHERE YEAR(r.requestDate) = ? "
            "ORDER BY p.PatientBloodType, p.PatientRhesus"
        ));
        typeStmt->setInt(1, targetYear);

        unique_ptr<sql::ResultSet> typeRes(typeStmt->executeQuery());
        vector<string> availableTypes;
        int typeCount = 0;

        cout << "Select Blood Type to Drill Down:\n" << string(40, '-') << "\n";
        while (typeRes->next()) {
            string fullType = typeRes->getString("PatientBloodType") + typeRes->getString("PatientRhesus");
            availableTypes.push_back(fullType);
            cout << ++typeCount << ". " << fullType << "\n";
        }

        if (typeCount == 0) {
            cout << "No request history found for " << targetYear << ".\n";
            system("pause");
            return;
        }

        cout << "0. Return to Strategic Report\n" << string(40, '-') << "\nSelection: ";
        int selection;
        cin >> selection; cin.ignore();

        if (selection <= 0 || selection > typeCount) return;

        string selectedFullType = availableTypes[selection - 1];
        string bType = selectedFullType.substr(0, selectedFullType.length() - 1);
        string rhesus = selectedFullType.substr(selectedFullType.length() - 1, 1);

        // Sediakan fail HTML
        string fileName = "Detailed_Log_" + selectedFullType + "_" + to_string(targetYear) + ".html";
        ofstream html(fileName);
        writeHTMLHeader(html, "Detailed Request Log: " + selectedFullType + " (" + to_string(targetYear) + ")");

        system("cls");
        cout << "GENERATING DETAILED LOG: " << selectedFullType << " (" << targetYear << ")\n";
        cout << string(60, '=') << "\n";

        unique_ptr<sql::PreparedStatement> detailStmt(con->prepareStatement(
            "SELECT r.RequestID, p.PatientName, r.quantityReq, r.priority, r.status, r.requestDate "
            "FROM bloodrequest r JOIN patient p ON r.PatientID = p.PatientID "
            "WHERE p.PatientBloodType = ? AND p.PatientRhesus = ? AND YEAR(r.requestDate) = ? "
            "ORDER BY r.requestDate DESC"
        ));
        detailStmt->setString(1, bType);
        detailStmt->setString(2, rhesus);
        detailStmt->setInt(3, targetYear);

        unique_ptr<sql::ResultSet> detailRes(detailStmt->executeQuery());

        // Header Table dalam HTML
        html << "<h3>Full Request History List</h3>";
        html << "<table>"
            << "<tr><th>ID</th><th>Patient Name</th><th>Quantity</th><th>Priority</th><th>Status</th><th>Request Date</th></tr>";

        cout << left << setw(10) << "ID" << setw(20) << "Patient" << setw(8) << "Qty" << setw(12) << "Status" << "Date\n";
        cout << string(60, '-') << endl;

        while (detailRes->next()) {
            string pName = detailRes->getString("PatientName");
            string status = detailRes->getString("status");
            int qty = detailRes->getInt("quantityReq");
            string date = detailRes->getString("requestDate");
            string priority = detailRes->getString("priority");

            // Output Konsol
            cout << left << setw(10) << detailRes->getInt("RequestID")
                << setw(20) << pName.substr(0, 18)
                << setw(8) << qty
                << setw(12) << status
                << date << endl;

            // Logik Warna Status dalam HTML
            string statusStyle = "font-weight:bold;";
            if (status == "Approved") statusStyle += "color: #2e7d32;"; // Hijau
            else if (status == "Rejected") statusStyle += "color: #c62828;"; // Merah
            else statusStyle += "color: #ef6c00;"; // Jingga untuk Pending/Lain-lain

            // Output HTML
            html << "<tr>"
                << "<td>#" << detailRes->getInt("RequestID") << "</td>"
                << "<td>" << pName << "</td>"
                << "<td>" << qty << " bags</td>"
                << "<td>" << priority << "</td>"
                << "<td style='" << statusStyle << "'>" << status << "</td>"
                << "<td>" << date << "</td>"
                << "</tr>";
        }

        html << "</table>";
        html << "<div class='footer'>This document is for clinical audit purposes. Internal use only.</div>"
            << "</body></html>";
        html.close();

        cout << "\nDetailed log exported to: " << fileName << endl;

        // Buka secara automatik
        ShellExecuteA(NULL, "open", fileName.c_str(), NULL, NULL, SW_SHOWNORMAL);

    }
    catch (SQLException& e) { cout << "SQL Error: " << e.what(); }
}
void Report::writeHTMLHeader(ofstream& file, string reportTitle) {
    file << "<html><head><style>"
        // Basic page setup
        << "body { font-family: Arial, sans-serif; margin: 30px; line-height: 1.6; }"

        // Header section with a simple thick bottom border
        << ".header { text-align: center; border-bottom: 2px solid black; padding-bottom: 10px; }"

        // Using standard Red for blood bank theme
        << "h1 { color: red; }"

        // Table styling: Simple and clear
        << "table { width: 100%; border-collapse: collapse; margin-top: 20px; }"
        << "th, td { border: 1px solid black; padding: 10px; text-align: left; }"
        << "th { background-color: #f2f2f2; }" // Light grey for the header

        // A simple box for statistics
        << ".stats-box { border: 2px dashed red; padding: 15px; margin: 20px 0; }"

        // Simple footer
        << ".footer { margin-top: 30px; font-style: italic; text-align: center; }"
        << "</style></head><body>"

        << "<div class='header'>"
        << "<h1>BLOOD BANK SUPPLY SYSTEM</h1>"
        << "<h2>" << reportTitle << "</h2>"
        << "<p>Report Date: 2026-01-12</p>"
        << "</div>";
}
void Report::viewApprovedNotCollected(sql::Connection* con) {
    const int PAGE_SIZE = 10;
    const int TABLE_WIDTH = 70;

    int page = 0;
    char choice;

    while (true) {
        system("cls");
        cout << "============================================================\n";
        cout << "   APPROVED REQUESTS (NOT COLLECTED) – LOGISTICS VIEW\n";
        cout << "============================================================\n\n";

        try {
            unique_ptr<PreparedStatement> pstmt(
                con->prepareStatement(
                    "SELECT RequestID, StaffID, quantityReq, releasedQty, "
                    "requestDate, DATEDIFF(CURDATE(), requestDate) AS daysPending "
                    "FROM bloodrequest "
                    "WHERE status='Approved' AND collectionStatus='Not Collected' "
                    "ORDER BY requestDate ASC "
                    "LIMIT ? OFFSET ?"
                )
            );

            pstmt->setInt(1, PAGE_SIZE);
            pstmt->setInt(2, page * PAGE_SIZE);

            unique_ptr<ResultSet> res(pstmt->executeQuery());

            // Table header
            cout << string(TABLE_WIDTH, '=') << "\n";
            cout << left
                << setw(10) << "ReqID"
                << setw(10) << "Staff"
                << setw(12) << "Requested"
                << setw(12) << "Released"
                << setw(15) << "Req Date"
                << setw(10) << "Days"
                << "\n";
            cout << string(TABLE_WIDTH, '-') << "\n";

            bool hasData = false;
            while (res->next()) {
                hasData = true;
                cout << left
                    << setw(10) << res->getInt("RequestID")
                    << setw(10) << res->getInt("StaffID")
                    << setw(12) << res->getInt("quantityReq")
                    << setw(12) << res->getInt("releasedQty")
                    << setw(15) << res->getString("requestDate")
                    << setw(10) << res->getInt("daysPending")
                    << "\n";
            }

            if (!hasData) {
                cout << left << setw(TABLE_WIDTH)
                    << "No approved requests awaiting collection." << "\n";
            }

            cout << string(TABLE_WIDTH, '=') << "\n";

            cout << "\n[N] Next Page   [P] Previous Page   [Q] Back\n";
            cout << "Choice: ";
            cin >> choice;

            if ((choice == 'N' || choice == 'n')) {
                page++;
            }
            else if ((choice == 'P' || choice == 'p') && page > 0) {
                page--;
            }
            else if (choice == 'Q' || choice == 'q') {
                break;
            }
        }
        catch (SQLException& e) {
            cout << "Database Error: " << e.what() << endl;
            system("pause");
            break;
        }
    }
}

