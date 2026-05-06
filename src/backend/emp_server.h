/*
 * emp_server.h — Employee Portal TCP Server
 * OS Concept: IPC via TCP Sockets + Thread per client
 */
#pragma once
#include "employee.h"
#include "customer.h"
#include "attendance.h"
#include "payroll.h"
#include "approval.h"
#include "audit_logger.h"
#include "database.h"
#include <string>
#include <pthread.h>

struct EmpClientCtx {
    int              fd;
    EmployeeStore*   empStore;
    CustomerStore*   custStore;
    AttendanceManager* attendance;
    PayrollEngine*   payroll;
    ApprovalQueue*   approvals;
    AuditLogger*     logger;
    Database*        db;
};

class EmpServer {
public:
    EmpServer(EmployeeStore* emp, CustomerStore* cust,
              AttendanceManager* att, PayrollEngine* pay,
              ApprovalQueue* appr, AuditLogger* log, int port);
    ~EmpServer();
    void run();
    void stop();
    void setDatabase(Database* db) { db_ = db; }

private:
    EmployeeStore*    empStore_;
    CustomerStore*    custStore_;
    AttendanceManager* attendance_;
    PayrollEngine*    payroll_;
    ApprovalQueue*    approvals_;
    AuditLogger*      logger_;
    Database*         db_ = nullptr;
    int port_, server_fd_;
    bool running_;

    static void* handleClient(void* arg);
    static std::string route(const std::string& json, EmpClientCtx* ctx);
    static std::string ok(const std::string& data);
    static std::string err(const std::string& msg);
    static std::string empToJson(Employee* e);
    static std::string custToJson(CustomerAccount* a);
    static std::string approvalToJson(const ApprovalRequest& r);
    static std::string payToJson(const PayrollRecord& r);
    static std::string extract(const std::string& json, const std::string& key);
    static double      extractNum(const std::string& json, const std::string& key);
};
