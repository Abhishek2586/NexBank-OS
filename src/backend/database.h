#pragma once
#include <string>
#include <vector>
#include <fstream>
#include <iostream>
#include <sstream>

class EmployeeStore;
class CustomerStore;
class AttendanceManager;
class PayrollEngine;

class Database {
public:
    Database(const std::string& filename,
             EmployeeStore* e, CustomerStore* c,
             AttendanceManager* a, PayrollEngine* p);
    
    bool load();
    bool save();

private:
    std::string filename_;
    EmployeeStore*    empStore_;
    CustomerStore*    custStore_;
    AttendanceManager* attendance_;
    PayrollEngine*    payroll_;

    // Simple helpers for JSON-like parsing of the one big file
    std::string extract(const std::string& json, const std::string& key);
};
