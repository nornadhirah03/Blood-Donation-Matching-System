#pragma once
#ifndef BLOOD_H
#define BLOOD_H

#include <iostream>
#include <cppconn/connection.h>
using namespace std;
using namespace sql;

class Blood {
public:
    void addBloodPack(Connection* con);
    void viewStockSummary(Connection* con);
    void removeBloodPack(Connection* con);
    void viewLowStock(sql::Connection* con); 
    void expiryAlert(Connection* con);
    void searchBloodPack(Connection* con);
    void updateBloodPack(Connection* con);
    void viewDonorListForBloodType(Connection* con, const tuple<string, string, int, int>& bloodTypeInfo);

};

#endif
