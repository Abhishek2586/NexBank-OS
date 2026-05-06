/*
 * employee.h — Employee Store
 * OS Concepts: Mutex (per-employee), Memory Pool, POSIX Threads (sessions)
 */
#pragma once
#include "memory_pool.h"
#include "audit_logger.h"
#include <string>
#include <unordered_map>
#include <vector>
#include <pthread.h>

enum class EmpRole   { BRANCH_MANAGER, ASST_MANAGER, TELLER, HR, IT_SUPPORT };
enum class EmpStatus { ACTIVE, INACTIVE, SUSPENDED };

struct Employee {
    std::string id;
    std::string name;
    std::string password_hash; // SHA-like simple hash for demo
    EmpRole     role;
    EmpStatus   status;
    std::string branch;
    std::string joined_date;
    double      basic_salary;
    std::string email;
    pthread_mutex_t mutex; // OS Concept: per-employee mutex
};

// Active session: created per login, runs in its own thread
struct Session {
    std::string   session_id;
    std::string   emp_id;
    EmpRole       role;
    pthread_t     thread_id;
    time_t        created_at;
    bool          active;
};

class EmployeeStore {
public:
    EmployeeStore(MemoryPool* pool, AuditLogger* logger);
    ~EmployeeStore();

    // Auth
    Session*    login(const std::string& emp_id, const std::string& password);
    bool        logout(const std::string& session_id);
    Session*    getSession(const std::string& session_id);

    // CRUD
    Employee*   getEmployee(const std::string& id);
    bool        addEmployee(const std::string& id, const std::string& name,
                            const std::string& password, EmpRole role,
                            double basic_salary, const std::string& branch);
    bool        updateStatus(const std::string& id, EmpStatus status);
    std::vector<Employee*> getAllEmployees();

    void        loadSampleData();

private:
    MemoryPool*  pool_;
    AuditLogger* logger_;

    std::unordered_map<std::string, Employee*> employees_;
    std::unordered_map<std::string, Session*>  sessions_;

    // OS Concept: Global mutex protecting maps
    pthread_mutex_t emp_map_mutex_;
    pthread_mutex_t session_map_mutex_;

    std::string hashPassword(const std::string& pw);
    std::string generateSessionId();
    int session_counter_ = 0;
};
