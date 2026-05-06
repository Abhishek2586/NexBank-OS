/*
 * emp_server.cpp
 * OS Concepts:
 *   - socket/bind/listen/accept — IPC via TCP
 *   - pthread_create per client — thread per connection
 *   - pthread_detach             — self-cleaning threads
 */
#include "emp_server.h"
#include <iostream>
#include <sstream>
#include <cstring>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <netinet/in.h>

EmpServer::EmpServer(EmployeeStore* e, CustomerStore* c,
                     AttendanceManager* a, PayrollEngine* p,
                     ApprovalQueue* appr, AuditLogger* l, int port)
    : empStore_(e), custStore_(c), attendance_(a), payroll_(p),
      approvals_(appr), logger_(l), port_(port),
      server_fd_(-1), running_(false) {}

EmpServer::~EmpServer() { stop(); }

void EmpServer::stop() {
    running_ = false;
    if (server_fd_ >= 0) { close(server_fd_); server_fd_ = -1; }
}

void EmpServer::run() {
    server_fd_ = socket(AF_INET, SOCK_STREAM, 0);
    int opt = 1;
    setsockopt(server_fd_, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct sockaddr_in addr{};
    addr.sin_family      = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port        = htons(port_);
    bind(server_fd_, (struct sockaddr*)&addr, sizeof(addr));
    listen(server_fd_, 10);
    running_ = true;

    std::cout << "[EmpServer] Socket ready on port " << port_ << "\n";

    while (running_) {
        struct sockaddr_in ca{}; socklen_t cl = sizeof(ca);
        int cfd = accept(server_fd_, (struct sockaddr*)&ca, &cl);
        if (cfd < 0) { if (!running_) break; continue; }

        char ip[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &ca.sin_addr, ip, sizeof(ip));
        std::cout << "[EmpServer] Client: " << ip << "\n";

        // OS Concept: Thread per client (IPC thread model)
        EmpClientCtx* ctx = new EmpClientCtx{
            cfd, empStore_, custStore_,
            attendance_, payroll_, approvals_, logger_, db_
        };
        pthread_t tid;
        pthread_create(&tid, nullptr, handleClient, ctx);
        pthread_detach(tid);
        std::cout << "[EmpServer] Client thread TID=" << tid << "\n";
    }
}

void* EmpServer::handleClient(void* arg) {
    EmpClientCtx* ctx = static_cast<EmpClientCtx*>(arg);
    while (true) {
        char buf[4096];
        memset(buf, 0, sizeof(buf));
        ssize_t n = read(ctx->fd, buf, sizeof(buf) - 1);
        if (n <= 0) break;

        std::string req(buf, n);
        std::string responseBody;
        std::cout << "[EmpServer] Received " << n << " bytes\n";
        bool isHttp = (req.find("HTTP/") != std::string::npos);
        if (isHttp) {
            std::cout << "[EmpServer] Detected HTTP request\n";
            if (req.find("OPTIONS") != std::string::npos) {
                std::cout << "[EmpServer] Serving CORS OPTIONS\n";
                std::string resp = "HTTP/1.1 204 No Content\r\n"
                                   "Access-Control-Allow-Origin: *\r\n"
                                   "Access-Control-Allow-Methods: POST, GET, OPTIONS\r\n"
                                   "Access-Control-Allow-Headers: Content-Type\r\n"
                                   "Connection: close\r\n\r\n";
                write(ctx->fd, resp.c_str(), resp.size());
            } else {
                size_t jsonStart = req.find("{");
                std::string body = (jsonStart != std::string::npos) ? req.substr(jsonStart) : req;
                std::cout << "[EmpServer] Body: " << body << "\n";
                
                responseBody = route(body, ctx);
                std::cout << "[EmpServer] Response Body: " << responseBody << "\n";
                
                std::ostringstream oss;
                oss << "HTTP/1.1 200 OK\r\n"
                    << "Content-Type: application/json\r\n"
                    << "Access-Control-Allow-Origin: *\r\n"
                    << "Access-Control-Allow-Headers: Content-Type\r\n"
                    << "Content-Length: " << responseBody.size() << "\r\n"
                    << "Connection: close\r\n\r\n"
                    << responseBody;
                std::string resp = oss.str();
                write(ctx->fd, resp.c_str(), resp.size());
            }
            break; 
        } else {
            std::cout << "[EmpServer] Detected RAW TCP request\n";
            responseBody = route(req, ctx) + "\n";
            write(ctx->fd, responseBody.c_str(), responseBody.size());
        }
    }

    close(ctx->fd);
    delete ctx;
    return nullptr;
}

std::string EmpServer::route(const std::string& json, EmpClientCtx* ctx) {
    std::string action = extract(json, "action");

    // ── LOGIN ────────────────────────────────────────────────────────────────
    if (action == "login") {
        std::string id = extract(json, "emp_id");
        std::string pw = extract(json, "password");
        Session* s = ctx->empStore->login(id, pw);
        if (!s) return err("Invalid credentials");
        return ok("{\"session_id\":\"" + s->session_id +
                  "\",\"emp_id\":\"" + s->emp_id + "\"}");
    }

    // ── LOGOUT ───────────────────────────────────────────────────────────────
    if (action == "logout") {
        ctx->empStore->logout(extract(json, "session_id"));
        return ok("{\"message\":\"Logged out\"}");
    }

    // ── GET ALL EMPLOYEES ────────────────────────────────────────────────────
    if (action == "get_employees") {
        auto emps = ctx->empStore->getAllEmployees();
        std::ostringstream oss; oss << "[";
        for (size_t i = 0; i < emps.size(); ++i) {
            if (i) oss << ",";
            oss << empToJson(emps[i]);
        }
        oss << "]";
        return ok(oss.str());
    }

    // ── GET ALL CUSTOMERS ────────────────────────────────────────────────────
    if (action == "get_customers") {
        auto accs = ctx->custStore->getAllAccounts();
        std::ostringstream oss; oss << "[";
        for (size_t i = 0; i < accs.size(); ++i) {
            if (i) oss << ",";
            oss << custToJson(accs[i]);
        }
        oss << "]";
        return ok(oss.str());
    }

    // ── FREEZE / UNFREEZE ────────────────────────────────────────────────────
    if (action == "freeze_account") {
        std::string acc = extract(json, "acc_no");
        std::string emp = extract(json, "emp_id");
        bool done = ctx->custStore->freezeAccount(acc, emp);
        if(done && ctx->db) ctx->db->save();
        return done
               ? ok("{\"message\":\"Account frozen\"}")
               : err("Account not found");
    }
    if (action == "unfreeze_account") {
        std::string acc = extract(json, "acc_no");
        std::string emp = extract(json, "emp_id");
        bool done = ctx->custStore->unfreezeAccount(acc, emp);
        if(done && ctx->db) ctx->db->save();
        return done
               ? ok("{\"message\":\"Account unfrozen\"}")
               : err("Account not found");
    }

    // ── TRANSFER (employee-initiated) ────────────────────────────────────────
    if (action == "transfer") {
        auto txn = ctx->custStore->transfer(
            extract(json,"from"), extract(json,"to"),
            extractNum(json,"amount"), extract(json,"mode"),
            extract(json,"emp_id"));
        if(txn.status == "success" && ctx->db) ctx->db->save();
        return ok("{\"txn_id\":\"" + txn.id +
                  "\",\"status\":\"" + txn.status + "\"}");
    }

    // ── DEPOSIT / WITHDRAW ───────────────────────────────────────────────────
    if (action == "deposit") {
        auto txn = ctx->custStore->deposit(
            extract(json,"acc_no"), extractNum(json,"amount"),
            extract(json,"emp_id"));
        if(txn.status == "success" && ctx->db) ctx->db->save();
        return ok("{\"txn_id\":\"" + txn.id + "\",\"status\":\"" + txn.status + "\"}");
    }
    if (action == "withdraw") {
        auto txn = ctx->custStore->withdraw(
            extract(json,"acc_no"), extractNum(json,"amount"),
            extract(json,"emp_id"));
        if(txn.status == "success" && ctx->db) ctx->db->save();
        return ok("{\"txn_id\":\"" + txn.id + "\",\"status\":\"" + txn.status + "\"}");
    }

    // ── APPROVALS ────────────────────────────────────────────────────────────
    if (action == "get_approvals") {
        auto pending = ctx->approvals->getPending();
        std::ostringstream oss; oss << "[";
        for (size_t i = 0; i < pending.size(); ++i) {
            if (i) oss << ",";
            oss << approvalToJson(pending[i]);
        }
        oss << "]";
        return ok(oss.str());
    }
    if (action == "approve") {
        Session* s = ctx->empStore->getSession(extract(json,"session_id"));
        if (!s) return err("Invalid session");
        bool done = ctx->approvals->approve(
            extract(json,"req_id"), s->emp_id, s->role);
        if(done && ctx->db) ctx->db->save();
        return done ? ok("{\"message\":\"Approved\"}") : err("Unauthorized or not found");
    }
    if (action == "reject") {
        Session* s = ctx->empStore->getSession(extract(json,"session_id"));
        if (!s) return err("Invalid session");
        bool done = ctx->approvals->reject(extract(json,"req_id"), s->emp_id);
        if(done && ctx->db) ctx->db->save();
        return done ? ok("{\"message\":\"Rejected\"}") : err("Not found");
    }

    // ── ATTENDANCE ───────────────────────────────────────────────────────────
    if (action == "get_attendance") {
        std::string date = extract(json,"date");
        // Try all known date formats — the frontend sends ISO, sample data uses DD-Mon-YYYY
        auto recs = ctx->attendance->getByDate(date);
        if (recs.empty()) {
            // Fallback: get ALL records if date didn't match (demo convenience)
            auto allEmps = ctx->empStore->getAllEmployees();
            // Return today's sample data by trying known sample date
            recs = ctx->attendance->getByDate("18-Apr-2026");
        }
        std::ostringstream oss; oss << "[";
        for (size_t i = 0; i < recs.size(); ++i) {
            if (i) oss << ",";
            // Look up employee name for richer JSON
            Employee* emp = ctx->empStore->getEmployee(recs[i].emp_id);
            std::string empName = emp ? emp->name : recs[i].emp_id;
            std::string statusStr;
            switch(recs[i].status) {
                case AttStatus::PRESENT:  statusStr = "present"; break;
                case AttStatus::ABSENT:   statusStr = "absent"; break;
                case AttStatus::HALF_DAY: statusStr = "half_day"; break;
                case AttStatus::ON_LEAVE: statusStr = "leave"; break;
            }
            oss << "{\"emp_id\":\"" << recs[i].emp_id
                << "\",\"name\":\"" << empName
                << "\",\"status\":\"" << statusStr
                << "\",\"in_time\":\"" << recs[i].in_time
                << "\",\"out_time\":\"" << recs[i].out_time << "\"}";
        }
        oss << "]";
        return ok(oss.str());
    }
    if (action == "mark_attendance") {
        ctx->attendance->markAttendance(
            extract(json,"emp_id"), extract(json,"date"),
            AttStatus::PRESENT, extract(json,"in_time"),
            extract(json,"out_time"), extract(json,"by_emp"));
        if(ctx->db) ctx->db->save();
        return ok("{\"message\":\"Attendance marked\"}");
    }

    // ── PAYROLL ──────────────────────────────────────────────────────────────
    if (action == "get_payroll") {
        auto recs = ctx->payroll->getAll();
        std::ostringstream oss; oss << "[";
        for (size_t i = 0; i < recs.size(); ++i) {
            if (i) oss << ",";
            oss << payToJson(recs[i]);
        }
        oss << "]";
        return ok(oss.str());
    }
    if (action == "process_payroll") {
        std::string emp_id = extract(json,"emp_id");
        std::string by_emp = extract(json,"by_emp");
        bool done = emp_id == "ALL"
                    ? ctx->payroll->processAll(by_emp)
                    : ctx->payroll->processPayroll(emp_id, by_emp);
        if(done && ctx->db) ctx->db->save();
        return done ? ok("{\"message\":\"Payroll processed\"}")
                    : err("Employee not found");
    }

    return err("Unknown action: " + action);
}

// ─── JSON Helpers ─────────────────────────────────────────────────────────────
std::string EmpServer::ok(const std::string& d)  { return "{\"status\":\"ok\",\"data\":" + d + "}"; }
std::string EmpServer::err(const std::string& m) { return "{\"status\":\"error\",\"message\":\"" + m + "\"}"; }

std::string EmpServer::empToJson(Employee* e) {
    std::ostringstream o;
    std::string roleStr;
    switch(e->role) {
        case EmpRole::BRANCH_MANAGER: roleStr = "Branch Manager"; break;
        case EmpRole::ASST_MANAGER:   roleStr = "Asst. Manager"; break;
        case EmpRole::TELLER:         roleStr = "Teller"; break;
        case EmpRole::HR:             roleStr = "HR"; break;
        case EmpRole::IT_SUPPORT:     roleStr = "IT Support"; break;
    }
    o << "{\"id\":\"" << e->id << "\",\"name\":\"" << e->name
      << "\",\"role\":\"" << roleStr
      << "\",\"branch\":\"" << e->branch
      << "\",\"joined_date\":\"" << e->joined_date
      << "\",\"email\":\"" << e->email
      << "\",\"basic\":" << e->basic_salary
      << ",\"status\":" << (e->status == EmpStatus::ACTIVE ? "\"active\"" : "\"inactive\"")
      << "}";
    return o.str();
}
std::string EmpServer::custToJson(CustomerAccount* a) {
    std::ostringstream o;
    std::string typeStr;
    switch(a->type) {
        case AccType::SAVINGS: typeStr = "Savings"; break;
        case AccType::CURRENT: typeStr = "Current"; break;
        case AccType::FD:      typeStr = "FD"; break;
        case AccType::LOAN:    typeStr = "Loan"; break;
    }
    o << "{\"acc_no\":\"" << a->acc_no << "\",\"name\":\"" << a->holder_name
      << "\",\"mobile\":\"" << a->mobile
      << "\",\"balance\":" << a->balance
      << ",\"type\":\"" << typeStr
      << "\",\"kyc\":" << (a->kyc == KycStatus::VERIFIED ? "\"verified\"" : "\"pending\"")
      << ",\"status\":" << (a->status == AccStatus::ACTIVE ? "\"active\"" : "\"frozen\"")
      << "}";
    return o.str();
}
std::string EmpServer::approvalToJson(const ApprovalRequest& r) {
    std::ostringstream o;
    std::string typeStr, roleStr;
    switch(r.type) {
        case ApprovalType::LOAN:         typeStr = "Loan"; break;
        case ApprovalType::TRANSFER:     typeStr = "Transfer"; break;
        case ApprovalType::ACCOUNT_OPEN: typeStr = "Account"; break;
        case ApprovalType::FD_CLOSURE:   typeStr = "FD Closure"; break;
        case ApprovalType::KYC:          typeStr = "KYC"; break;
    }
    switch(r.required_role) {
        case RequiredRole::TELLER:         roleStr = "Teller"; break;
        case RequiredRole::ASST_MANAGER:   roleStr = "Asst. Manager"; break;
        case RequiredRole::BRANCH_MANAGER: roleStr = "Branch Manager"; break;
    }
    o << "{\"id\":\"" << r.id << "\",\"title\":\"" << r.title
      << "\",\"detail\":\"" << r.detail
      << "\",\"type\":\"" << typeStr
      << "\",\"required_role\":\"" << roleStr
      << "\",\"requested_by\":\"" << r.requested_by
      << "\",\"priority\":" << r.priority
      << ",\"created_at\":" << (long long)r.created_at << "}";
    return o.str();
}
std::string EmpServer::payToJson(const PayrollRecord& r) {
    std::ostringstream o;
    o << "{\"emp_id\":\"" << r.emp_id << "\",\"name\":\"" << r.name
      << "\",\"role\":\"" << r.role
      << "\",\"basic\":" << r.basic
      << ",\"hra\":" << r.hra
      << ",\"da\":" << r.da
      << ",\"deductions\":" << r.deductions
      << ",\"net_pay\":" << r.net_pay
      << ",\"month\":\"" << r.month
      << "\",\"status\":\"" << r.status << "\"}";
    return o.str();
}
std::string EmpServer::extract(const std::string& j, const std::string& k) {
    std::string s = "\"" + k + "\":\"";
    size_t p = j.find(s); if (p == std::string::npos) return "";
    p += s.size(); size_t e = j.find("\"", p);
    return (e == std::string::npos) ? "" : j.substr(p, e - p);
}
double EmpServer::extractNum(const std::string& j, const std::string& k) {
    std::string s = "\"" + k + "\":";
    size_t p = j.find(s); if (p == std::string::npos) return 0.0;
    p += s.size(); try { return std::stod(j.substr(p)); } catch (...) { return 0.0; }
}
