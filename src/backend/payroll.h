/*
 * payroll.h — Payroll Engine
 * OS Concept: Mutex on payroll records, thread-safe processing
 */
#pragma once
#include "employee.h"
#include "audit_logger.h"
#include <string>
#include <unordered_map>
#include <vector>
#include <pthread.h>

struct PayrollRecord {
    std::string emp_id;
    std::string name;
    std::string role;
    double      basic;
    double      hra;
    double      da;
    double      deductions;
    double      net_pay;
    std::string month;
    std::string status;
};

class PayrollEngine {
public:
    PayrollEngine(EmployeeStore* empStore, AuditLogger* logger);
    ~PayrollEngine();

    void   loadAprilPayroll();
    bool   processPayroll(const std::string& emp_id, const std::string& by_emp);
    bool   processAll(const std::string& by_emp);
    std::vector<PayrollRecord> getAll();
    PayrollRecord* getRecord(const std::string& emp_id);

private:
    EmployeeStore* empStore_;
    AuditLogger*   logger_;
    std::unordered_map<std::string, PayrollRecord> records_;
    pthread_mutex_t mutex_;
    double calcDeductions(double basic);
};
