#pragma once
#ifndef REPORT_H
#define REPORT_H

#include <iostream>
#include <cppconn/connection.h>
using namespace std;
using namespace sql;

class Report {
public:
	void monthlyStockMovement(sql::Connection* con);
	void mostRequestedBloodTypes(sql::Connection* con);
	void annualSystemPerformance(sql::Connection* con);
	void advancedDonorAnalytics(sql::Connection* con);
	void viewDetailedRequestsByBloodType(sql::Connection* con, int targetYear);
	void writeHTMLHeader(ofstream& file, string reportTitle);
	void viewApprovedNotCollected(sql::Connection* con);
};

#endif