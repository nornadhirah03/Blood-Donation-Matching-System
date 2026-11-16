#pragma once
#ifndef BLOODMATCHING_H
#define BLOODMATCHING_H

#include <iostream>
#include <cppconn/connection.h>
using namespace std;
using namespace sql;

class BloodMatching {
public:

	void bloodRequestMenu(sql::Connection* con, int staffID);

	void patientMenu(sql::Connection* con);

	void addPatient(Connection* con);

	void deletePatient(Connection* con);

	void viewPatients(sql::Connection* con);

	void matchBloodForPatient(sql::Connection* con, int staffID);

	void suggestCompatibleBloodTypes(Connection* con, string patientType, string patientRh);

	void createBloodRequestForPatient(Connection* con, int patientID, int quantityReq, int releasedQty, int pendingQty, string priority, int staffID);

	int selectPatientPaged(sql::Connection* con);

	void processBloodRequest(sql::Connection* con, int staffID, const string& position);

	void editBloodRequest(sql::Connection* con, int staffID);

	void cancelBloodRequest(sql::Connection* con, int staffID);

	void searchBloodRequest(sql::Connection* con);

	int getAvailableStock(Connection* con, string bloodType, string rh);

	void deductBloodStock(sql::Connection* con, string bloodType, string rh, int quantityNeeded);

	int getTotalCompatibleStock(sql::Connection* con, string type, string rh);

	void deductCompatibleBloodStock(sql::Connection* con, string type, string rh, int qtyNeeded);

	void updateCollectionStatus(sql::Connection* con, const string& position);

	void viewMyRequestStatus(sql::Connection* con, int staffID);

};

#endif