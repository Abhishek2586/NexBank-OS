/*
 * attendance.h — Attendance Manager
 * OS Concept: Mutex per attendance record
 */
#pragma once
#include "employee.h"
#include "audit_logger.h"
#include <string>
#include <unordered_map>
#include <vector>
#include <pthread.h>
#include <ctime>

enum class AttStatus { PRESENT, ABSENT, HALF_DAY, ON_LEAVE };

struct AttendanceRecord {
    std::string emp_id;
    std::string date;
    AttStatus   status;
    std::string in_time;
    std::string out_time;
    std::string remarks;
};

class AttendanceManager {
public:
    AttendanceManager(EmployeeStore* empStore, AuditLogger* logger);
    ~AttendanceManager();

    bool markAttendance(const std::string& emp_id, const std::string& date,
                        AttStatus status, const std::string& in_time,
                        const std::string& out_time, const std::string& by_emp);

    std::vector<AttendanceRecord> getByDate(const std::string& date);
    std::vector<AttendanceRecord> getByEmployee(const std::string& emp_id);

    void loadTodaySample();

private:
    EmployeeStore* empStore_;
    AuditLogger*   logger_;
    std::vector<AttendanceRecord> records_;
    pthread_mutex_t mutex_; // OS Concept: mutex protects records vector
};


