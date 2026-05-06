/*
 * attendance.cpp + payroll.cpp
 * OS Concepts:
 *   - pthread_mutex_t on records (thread-safe read/write)
 *   - pthread_self() in payroll processing to log which thread ran it
 */
#include "attendance.h"
#include <iostream>
#include <algorithm>

// ─── ATTENDANCE ──────────────────────────────────────────────────────────────
AttendanceManager::AttendanceManager(EmployeeStore* e, AuditLogger* l)
    : empStore_(e), logger_(l) {
    pthread_mutex_init(&mutex_, nullptr);
    loadTodaySample();
}
AttendanceManager::~AttendanceManager() {
    pthread_mutex_destroy(&mutex_);
}

bool AttendanceManager::markAttendance(const std::string& emp_id,
                                       const std::string& date,
                                       AttStatus status,
                                       const std::string& in_time,
                                       const std::string& out_time,
                                       const std::string& by_emp) {
    // OS Concept: lock before modifying shared records
    pthread_mutex_lock(&mutex_);
    AttendanceRecord rec;
    rec.emp_id   = emp_id;
    rec.date     = date;
    rec.status   = status;
    rec.in_time  = in_time;
    rec.out_time = out_time;
    records_.push_back(rec);
    pthread_mutex_unlock(&mutex_);

    logger_->log("ATTENDANCE", emp_id, "Marked by " + by_emp + " date: " + date);
    std::cout << "[Attendance] Marked " << emp_id << " on " << date << "\n";
    return true;
}

std::vector<AttendanceRecord> AttendanceManager::getByDate(const std::string& date) {
    pthread_mutex_lock(&mutex_);
    std::vector<AttendanceRecord> result;
    for (auto& r : records_)
        if (r.date == date) result.push_back(r);
    pthread_mutex_unlock(&mutex_);
    return result;
}

std::vector<AttendanceRecord> AttendanceManager::getByEmployee(const std::string& id) {
    pthread_mutex_lock(&mutex_);
    std::vector<AttendanceRecord> result;
    for (auto& r : records_)
        if (r.emp_id == id) result.push_back(r);
    pthread_mutex_unlock(&mutex_);
    return result;
}

void AttendanceManager::loadTodaySample() {
    markAttendance("EMP-001","18-Apr-2026",AttStatus::PRESENT,"08:55","18:10","SYSTEM");
    markAttendance("EMP-002","18-Apr-2026",AttStatus::PRESENT,"09:10","18:00","SYSTEM");
    markAttendance("EMP-003","18-Apr-2026",AttStatus::ON_LEAVE,"—","—","SYSTEM");
    markAttendance("EMP-004","18-Apr-2026",AttStatus::PRESENT,"09:05","18:00","SYSTEM");
    markAttendance("EMP-005","18-Apr-2026",AttStatus::PRESENT,"09:00","18:00","SYSTEM");
    markAttendance("EMP-006","18-Apr-2026",AttStatus::ABSENT,"—","—","SYSTEM");
}
