/*
 * approval.h + approval.cpp
 * OS Concepts:
 *   - Priority Queue (CPU Scheduling) — Manager approvals first
 *   - pthread_cond_t (Condition Variable) — worker sleeps when empty
 *   - pthread_mutex_t — protects the queue
 *   - Semaphore — limits concurrent approval processing to 3
 */
#pragma once
#include "employee.h"
#include "customer.h"
#include "audit_logger.h"
#include <string>
#include <queue>
#include <vector>
#include <pthread.h>
#include <semaphore.h>

enum class ApprovalType   { LOAN, TRANSFER, ACCOUNT_OPEN, FD_CLOSURE, KYC };
enum class ApprovalStatus { PENDING, APPROVED, REJECTED };
enum class RequiredRole   { TELLER, ASST_MANAGER, BRANCH_MANAGER };

struct ApprovalRequest {
    std::string    id;
    std::string    title;
    std::string    detail;
    ApprovalType   type;
    ApprovalStatus status;
    RequiredRole   required_role;
    int            priority;       // 1=High, 2=Med, 3=Low
    std::string    requested_by;
    std::string    processed_by;
    time_t         created_at;
    pthread_t      processor_thread; // OS: which thread approved it

    bool operator>(const ApprovalRequest& o) const {
        return priority > o.priority; // lower = higher priority
    }
};

class ApprovalQueue {
public:
    ApprovalQueue(CustomerStore* custStore, AuditLogger* logger);
    ~ApprovalQueue();

    void start();
    void stop();

    void   addRequest(const ApprovalRequest& req);
    bool   approve(const std::string& req_id, const std::string& by_emp,
                   EmpRole role);
    bool   reject(const std::string& req_id, const std::string& by_emp);

    std::vector<ApprovalRequest> getPending();
    std::vector<ApprovalRequest> getAll();

    void loadSampleApprovals();

private:
    CustomerStore* custStore_;
    AuditLogger*   logger_;
    bool           running_;

    // All requests (for history)
    std::vector<ApprovalRequest> all_requests_;

    // OS Concept: Priority queue (min-heap by priority)
    std::priority_queue<ApprovalRequest,
                        std::vector<ApprovalRequest>,
                        std::greater<ApprovalRequest>> pqueue_;

    pthread_t       worker_;
    pthread_mutex_t mutex_;
    pthread_cond_t  cond_;    // OS: condition variable
    sem_t           sem_;     // OS: semaphore — max 3 concurrent approvals

    static void* workerLoop(void* arg);
    int req_counter_ = 0;
    std::string genReqId();
};
