/*
 * employee.cpp
 * OS Concepts:
 *   - pthread_mutex_t per employee (concurrent profile edits are safe)
 *   - pthread_mutex_t on maps (thread-safe lookup/insert)
 *   - Session uses pthread_self() to record which thread is serving user
 */
#include "employee.h"
#include <iostream>
#include <sstream>
#include <ctime>
#include <numeric>

EmployeeStore::EmployeeStore(MemoryPool* pool, AuditLogger* logger)
    : pool_(pool), logger_(logger) {
    pthread_mutex_init(&emp_map_mutex_, nullptr);
    pthread_mutex_init(&session_map_mutex_, nullptr);
}

EmployeeStore::~EmployeeStore() {
    for (auto& [k, e] : employees_) pthread_mutex_destroy(&e->mutex);
    pthread_mutex_destroy(&emp_map_mutex_);
    pthread_mutex_destroy(&session_map_mutex_);
}

// ─── Auth ────────────────────────────────────────────────────────────────────
Session* EmployeeStore::login(const std::string& emp_id,
                              const std::string& password) {
    Employee* emp = getEmployee(emp_id);
    if (!emp || emp->status != EmpStatus::ACTIVE) {
        std::cout << "[Auth] Login failed for: " << emp_id << "\n";
        return nullptr;
    }

    // OS Concept: Lock employee record during auth check
    pthread_mutex_lock(&emp->mutex);
    bool ok = (emp->password_hash == hashPassword(password));
    pthread_mutex_unlock(&emp->mutex);

    if (!ok) {
        std::cout << "[Auth] Wrong password for: " << emp_id << "\n";
        return nullptr;
    }

    // OS Concept: Memory Pool — session object from pool
    Session* sess = pool_->allocate<Session>();
    sess->session_id = generateSessionId();
    sess->emp_id     = emp_id;
    sess->role       = emp->role;
    sess->thread_id  = pthread_self(); // OS: which thread owns this session
    sess->created_at = time(nullptr);
    sess->active     = true;

    pthread_mutex_lock(&session_map_mutex_);
    sessions_[sess->session_id] = sess;
    pthread_mutex_unlock(&session_map_mutex_);

    logger_->log("LOGIN", emp_id, "Employee logged in, session: " + sess->session_id);
    std::cout << "[Auth] Login OK: " << emp_id
              << " | Session: " << sess->session_id
              << " | Thread: " << pthread_self() << "\n";
    return sess;
}

bool EmployeeStore::logout(const std::string& session_id) {
    pthread_mutex_lock(&session_map_mutex_);
    auto it = sessions_.find(session_id);
    if (it != sessions_.end()) {
        logger_->log("LOGOUT", it->second->emp_id, "Session ended");
        it->second->active = false;
    }
    pthread_mutex_unlock(&session_map_mutex_);
    return true;
}

Session* EmployeeStore::getSession(const std::string& session_id) {
    pthread_mutex_lock(&session_map_mutex_);
    auto it = sessions_.find(session_id);
    Session* s = (it != sessions_.end() && it->second->active)
                 ? it->second : nullptr;
    pthread_mutex_unlock(&session_map_mutex_);
    return s;
}

// ─── CRUD ────────────────────────────────────────────────────────────────────
bool EmployeeStore::addEmployee(const std::string& id,
                                const std::string& name,
                                const std::string& password,
                                EmpRole role,
                                double basic_salary,
                                const std::string& branch) {
    pthread_mutex_lock(&emp_map_mutex_);
    if (employees_.count(id)) {
        pthread_mutex_unlock(&emp_map_mutex_);
        return false;
    }

    // OS Concept: Memory Pool allocation
    Employee* emp       = pool_->allocate<Employee>();
    emp->id             = id;
    emp->name           = name;
    emp->password_hash  = hashPassword(password);
    emp->role           = role;
    emp->status         = EmpStatus::ACTIVE;
    emp->branch         = branch;
    emp->basic_salary   = basic_salary;
    emp->joined_date    = ""; // Set by loadSampleData or caller
    emp->email          = ""; // Set by loadSampleData or caller

    // OS Concept: per-employee mutex init
    pthread_mutex_init(&emp->mutex, nullptr);

    employees_[id] = emp;
    pthread_mutex_unlock(&emp_map_mutex_);

    logger_->log("ADD_EMP", id, "Employee added: " + name);
    std::cout << "[EmpStore] Added: " << id << " — " << name << "\n";
    return true;
}

Employee* EmployeeStore::getEmployee(const std::string& id) {
    pthread_mutex_lock(&emp_map_mutex_);
    auto it = employees_.find(id);
    Employee* e = (it != employees_.end()) ? it->second : nullptr;
    pthread_mutex_unlock(&emp_map_mutex_);
    return e;
}

bool EmployeeStore::updateStatus(const std::string& id, EmpStatus status) {
    Employee* emp = getEmployee(id);
    if (!emp) return false;
    pthread_mutex_lock(&emp->mutex);
    emp->status = status;
    pthread_mutex_unlock(&emp->mutex);
    logger_->log("UPDATE_EMP", id, "Status changed");
    return true;
}

std::vector<Employee*> EmployeeStore::getAllEmployees() {
    pthread_mutex_lock(&emp_map_mutex_);
    std::vector<Employee*> result;
    for (auto& [k, v] : employees_) result.push_back(v);
    pthread_mutex_unlock(&emp_map_mutex_);
    return result;
}

// ─── Sample Data ─────────────────────────────────────────────────────────────
void EmployeeStore::loadSampleData() {
    addEmployee("EMP-001", "Anjali Kapoor", "pass123", EmpRole::BRANCH_MANAGER, 85000, "Pune-MG");
    addEmployee("EMP-002", "Rohit Desai",   "pass123", EmpRole::ASST_MANAGER,   62000, "Pune-MG");
    addEmployee("EMP-003", "Pooja Nair",    "pass123", EmpRole::HR,             48000, "Pune-MG");
    addEmployee("EMP-004", "Suresh Mehta",  "pass123", EmpRole::TELLER,         38000, "Pune-MG");
    addEmployee("EMP-005", "Kavita Rao",    "pass123", EmpRole::TELLER,         38000, "Pune-MG");
    addEmployee("EMP-006", "Rajan Pillai",  "pass123", EmpRole::IT_SUPPORT,     42000, "Pune-MG");

    // Populate joined_date and email for all sample employees
    struct { const char* id; const char* date; const char* email; } meta[] = {
        {"EMP-001", "12-Jan-2018", "anjali.kapoor@nexbank.in"},
        {"EMP-002", "05-Mar-2019", "rohit.desai@nexbank.in"},
        {"EMP-003", "18-Jul-2020", "pooja.nair@nexbank.in"},
        {"EMP-004", "02-Nov-2021", "suresh.mehta@nexbank.in"},
        {"EMP-005", "15-Apr-2022", "kavita.rao@nexbank.in"},
        {"EMP-006", "20-Sep-2020", "rajan.pillai@nexbank.in"},
    };
    for (auto& m : meta) {
        Employee* e = getEmployee(m.id);
        if (e) {
            pthread_mutex_lock(&e->mutex);
            e->joined_date = m.date;
            e->email = m.email;
            pthread_mutex_unlock(&e->mutex);
        }
    }
}

// ─── Helpers ─────────────────────────────────────────────────────────────────
std::string EmployeeStore::hashPassword(const std::string& pw) {
    // Simple demo hash (use bcrypt in production)
    size_t h = std::hash<std::string>{}(pw + "nexbank_salt");
    std::ostringstream oss;
    oss << std::hex << h;
    return oss.str();
}

std::string EmployeeStore::generateSessionId() {
    std::ostringstream oss;
    oss << "SESS-" << std::hex << time(nullptr) << "-" << ++session_counter_;
    return oss.str();
}
