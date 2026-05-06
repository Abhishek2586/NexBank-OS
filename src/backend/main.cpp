/*
 * NexBank Employee Portal — Backend Server
 * ==========================================
 * OS Concepts Used:
 *   1. POSIX Threads      — per employee session, per request
 *   2. Mutex Locks        — protect shared data (accounts, payroll, attendance)
 *   3. Semaphores         — limit concurrent approval processing
 *   4. Banker's Algorithm — deadlock avoidance on dual-approval transactions
 *   5. Priority Scheduling— manager requests processed before teller requests
 *   6. Condition Variables— approval worker sleeps until work arrives
 *   7. Memory Pool        — slab allocator for Employee/Customer objects
 *   8. IPC via Sockets    — frontend communicates via TCP on port 8080
 *   9. Pipes              — internal audit logger uses pipe for async logging
 */

#include "employee.h"
#include "customer.h"
#include "attendance.h"
#include "payroll.h"
#include "approval.h"
#include "emp_server.h"
#include "memory_pool.h"
#include "audit_logger.h"
#include "database.h"
#include <iostream>
#include <csignal>

EmpServer* g_server = nullptr;

void onSignal(int) {
    std::cout << "\n[NexBank] Shutting down employee portal...\n";
    if (g_server) g_server->stop();
    exit(0);
}

int main() {
    signal(SIGINT, onSignal);

    std::cout << "==============================================\n";
    std::cout << "   NEXBANK — Employee / Internal Portal       \n";
    std::cout << "   OS-Powered Backend  |  Port 8080           \n";
    std::cout << "==============================================\n\n";

    // OS Concept: Memory Pool — 128KB slab for all objects
    MemoryPool pool(128 * 1024);
    std::cout << "[MemPool]   128KB pool initialized\n";

    // OS Concept: Pipe — async audit logger
    AuditLogger logger;
    logger.start();
    std::cout << "[AuditLog]  Pipe-based logger started\n";

    // Core modules
    EmployeeStore empStore(&pool, &logger);
    CustomerStore custStore(&pool, &logger);

    AttendanceManager attendance(&empStore, &logger);
    std::cout << "[Attendance] Module ready\n";

    PayrollEngine payroll(&empStore, &logger);
    payroll.loadAprilPayroll();
    std::cout << "[Payroll]   April payroll loaded\n";

    // OS Concept: Semaphore + Condition Variable in ApprovalQueue
    ApprovalQueue approvals(&custStore, &logger);
    approvals.start();
    approvals.loadSampleApprovals();
    std::cout << "[Approvals] Priority approval queue started\n";

    // OS Concept: Persistence — Unified JSON storage
    Database db("nexbank_data.json", &empStore, &custStore, &attendance, &payroll);
    db.load();

    // OS Concept: TCP Sockets (IPC) + Thread per client
    g_server = new EmpServer(
        &empStore, &custStore,
        &attendance, &payroll,
        &approvals, &logger,
        8080
    );
    g_server->setDatabase(&db);

    std::cout << "\n[NexBank]   Employee portal ready!\n";
    std::cout << "            Listening on port 8080\n";
    std::cout << "            Press Ctrl+C to stop.\n\n";

    g_server->run(); // blocks

    delete g_server;
    return 0;
}
