/*
 * payroll.cpp
 */
#include "payroll.h"
#include <iostream>
#include <cmath>

// ─── PAYROLL ─────────────────────────────────────────────────────────────────
PayrollEngine::PayrollEngine(EmployeeStore* e, AuditLogger* l)
    : empStore_(e), logger_(l) {
    pthread_mutex_init(&mutex_, nullptr);
}
PayrollEngine::~PayrollEngine() { pthread_mutex_destroy(&mutex_); }

void PayrollEngine::loadAprilPayroll() {
    auto emps = empStore_->getAllEmployees();
    pthread_mutex_lock(&mutex_);
    for (auto* e : emps) {
        PayrollRecord r;
        r.emp_id     = e->id;
        r.name       = e->name;
        switch(e->role) {
            case EmpRole::BRANCH_MANAGER: r.role = "Branch Manager"; break;
            case EmpRole::ASST_MANAGER:   r.role = "Asst. Manager"; break;
            case EmpRole::TELLER:         r.role = "Teller"; break;
            case EmpRole::HR:             r.role = "HR"; break;
            case EmpRole::IT_SUPPORT:     r.role = "IT Support"; break;
        }
        r.basic      = e->basic_salary;
        r.hra        = e->basic_salary * 0.40;
        r.da         = e->basic_salary * 0.10;
        r.deductions = calcDeductions(e->basic_salary);
        r.net_pay    = r.basic + r.hra + r.da - r.deductions;
        r.month      = "April 2026";
        r.status     = (e->id == "EMP-003") ? "pending" : "paid";
        records_[e->id] = r;
    }
    pthread_mutex_unlock(&mutex_);
    std::cout << "[Payroll] April payroll computed for "
              << emps.size() << " employees\n";
}

bool PayrollEngine::processPayroll(const std::string& emp_id,
                                   const std::string& by_emp) {
    // OS Concept: mutex lock + log which thread processed it
    pthread_mutex_lock(&mutex_);
    auto it = records_.find(emp_id);
    if (it == records_.end()) { pthread_mutex_unlock(&mutex_); return false; }
    it->second.status = "paid";
    pthread_mutex_unlock(&mutex_);

    logger_->log("PAYROLL", emp_id,
                 "Processed by " + by_emp + " thread:" +
                 std::to_string((long)pthread_self()));
    std::cout << "[Payroll] Processed for " << emp_id
              << " by thread " << pthread_self() << "\n";
    return true;
}

bool PayrollEngine::processAll(const std::string& by_emp) {
    pthread_mutex_lock(&mutex_);
    for (auto& [k, r] : records_) r.status = "paid";
    pthread_mutex_unlock(&mutex_);
    logger_->log("PAYROLL_ALL", "ALL", "Bulk processed by " + by_emp);
    return true;
}

std::vector<PayrollRecord> PayrollEngine::getAll() {
    pthread_mutex_lock(&mutex_);
    std::vector<PayrollRecord> result;
    for (auto& [k, v] : records_) result.push_back(v);
    pthread_mutex_unlock(&mutex_);
    return result;
}

PayrollRecord* PayrollEngine::getRecord(const std::string& emp_id) {
    pthread_mutex_lock(&mutex_);
    auto it = records_.find(emp_id);
    PayrollRecord* r = (it != records_.end()) ? &it->second : nullptr;
    pthread_mutex_unlock(&mutex_);
    return r;
}

double PayrollEngine::calcDeductions(double basic) {
    double pf  = basic * 0.12; // 12% PF
    double tax = (basic > 50000) ? basic * 0.10 : basic * 0.05;
    return std::round(pf + tax);
}
