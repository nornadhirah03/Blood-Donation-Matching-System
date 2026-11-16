#pragma once
#ifndef DONOR_H
#define DONOR_H

#include <iostream>
#include <cppconn/connection.h>
using namespace std;

class Donor {
public:
    void addDonor(sql::Connection* con);
    void updateDonor(sql::Connection* con);
    void viewAllDonors(sql::Connection* con);
    void deleteDonor(sql::Connection* con);
    void checkEligibility(sql::Connection* con);
    void urgentEligibleDonors(sql::Connection* con);
    void searchMenu(sql::Connection* con);
    void searchByKeyword(sql::Connection* con);
    void searchByBlood(sql::Connection* con);
    int selectDonorPaged(sql::Connection* con);
};

#endif

