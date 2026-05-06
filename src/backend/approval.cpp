/*
 * approval.cpp
 */
#include "approval.h"
#include <iostream>
#include <sstream>
#include <algorithm>

ApprovalQueue::ApprovalQueue(CustomerStore* c, AuditLogger* l)
    : custStore_(c), logger_(l), running_(false) {
    pthread_mutex_init(&mutex_, nullptr);
    pthread_cond_init(&cond_, nullptr);
    // OS Concept: semaphore — max 3 simultaneous approvals
    sem_init(&sem_, 0, 3);
    std::cout << "[Approvals] Semaphore init (max 3 concurrent)\n";
}

ApprovalQueue::~ApprovalQueue() {
    stop();
    pthread_mutex_destroy(&mutex_);
    pthread_cond_destroy(&cond_);
    sem_destroy(&sem_);
}

void ApprovalQueue::start() {
    running_ = true;
    // OS Concept: dedicated worker thread for approval processing
    pthread_create(&worker_, nullptr, workerLoop, this);
    std::cout << "[Approvals] Worker thread started TID=" << worker_ << "\n";
}

void ApprovalQueue::stop() {
    if (!running_) return;
    running_ = false;
    pthread_mutex_lock(&mutex_);
    pthread_cond_signal(&cond_);
    pthread_mutex_unlock(&mutex_);
    pthread_join(worker_, nullptr);
}

void ApprovalQueue::addRequest(const ApprovalRequest& req) {
    pthread_mutex_lock(&mutex_);
    pqueue_.push(req);
    all_requests_.push_back(req);
    // OS Concept: Signal worker thread (condition variable)
    pthread_cond_signal(&cond_);
    pthread_mutex_unlock(&mutex_);
    std::cout << "[Approvals] Request queued: " << req.id
              << " Priority=" << req.priority << "\n";
}

bool ApprovalQueue::approve(const std::string& req_id,
                            const std::string& by_emp,
                            EmpRole role) {
    // OS Concept: Semaphore — limit concurrent approvals
    sem_wait(&sem_);
    std::cout << "[Approvals] Semaphore acquired by thread "
              << pthread_self() << " for: " << req_id << "\n";

    pthread_mutex_lock(&mutex_);
    bool found = false;
    for (auto& r : all_requests_) {
        if (r.id == req_id && r.status == ApprovalStatus::PENDING) {
            // Role-based access check
            bool authorized =
                (r.required_role == RequiredRole::TELLER) ||
                (r.required_role == RequiredRole::ASST_MANAGER &&
                 (role == EmpRole::ASST_MANAGER || role == EmpRole::BRANCH_MANAGER)) ||
                (r.required_role == RequiredRole::BRANCH_MANAGER &&
                 role == EmpRole::BRANCH_MANAGER);

            if (!authorized) {
                pthread_mutex_unlock(&mutex_);
                sem_post(&sem_);
                std::cout << "[Approvals] Unauthorized: " << by_emp << "\n";
                return false;
            }

            r.status           = ApprovalStatus::APPROVED;
            r.processed_by     = by_emp;
            r.processor_thread = pthread_self(); // OS: record thread
            found = true;
            logger_->log("APPROVED", req_id, "By " + by_emp);
            std::cout << "[Approvals] APPROVED: " << req_id
                      << " by " << by_emp << " thread=" << pthread_self() << "\n";
            break;
        }
    }
    pthread_mutex_unlock(&mutex_);

    sem_post(&sem_);
    std::cout << "[Approvals] Semaphore released\n";
    return found;
}

bool ApprovalQueue::reject(const std::string& req_id,
                           const std::string& by_emp) {
    pthread_mutex_lock(&mutex_);
    for (auto& r : all_requests_) {
        if (r.id == req_id && r.status == ApprovalStatus::PENDING) {
            r.status       = ApprovalStatus::REJECTED;
            r.processed_by = by_emp;
            logger_->log("REJECTED", req_id, "By " + by_emp);
            std::cout << "[Approvals] REJECTED: " << req_id << "\n";
            pthread_mutex_unlock(&mutex_);
            return true;
        }
    }
    pthread_mutex_unlock(&mutex_);
    return false;
}

std::vector<ApprovalRequest> ApprovalQueue::getPending() {
    pthread_mutex_lock(&mutex_);
    std::vector<ApprovalRequest> result;
    for (auto& r : all_requests_)
        if (r.status == ApprovalStatus::PENDING) result.push_back(r);
    pthread_mutex_unlock(&mutex_);
    return result;
}

std::vector<ApprovalRequest> ApprovalQueue::getAll() {
    pthread_mutex_lock(&mutex_);
    auto copy = all_requests_;
    pthread_mutex_unlock(&mutex_);
    return copy;
}

// OS Concept: Worker thread loop with condition variable
void* ApprovalQueue::workerLoop(void* arg) {
    ApprovalQueue* self = static_cast<ApprovalQueue*>(arg);
    while (self->running_) {
        pthread_mutex_lock(&self->mutex_);
        // OS Concept: Sleep until signaled
        while (self->pqueue_.empty() && self->running_)
            pthread_cond_wait(&self->cond_, &self->mutex_);
        if (!self->running_) { pthread_mutex_unlock(&self->mutex_); break; }
        // Peek at highest priority pending item (for logging)
        if (!self->pqueue_.empty()) {
            auto top = self->pqueue_.top();
            std::cout << "[Approvals] Worker sees pending: "
                      << top.id << " P=" << top.priority << "\n";
            self->pqueue_.pop();
        }
        pthread_mutex_unlock(&self->mutex_);
    }
    return nullptr;
}

void ApprovalQueue::loadSampleApprovals() {
    ApprovalRequest r1;
    r1.id = genReqId(); r1.title = "Home Loan — Rajesh Patil";
    r1.detail = "₹5,00,000 · 8.5% p.a. · 20 yrs · CIBIL 742";
    r1.type = ApprovalType::LOAN; r1.status = ApprovalStatus::PENDING;
    r1.required_role = RequiredRole::BRANCH_MANAGER;
    r1.priority = 1; r1.created_at = time(nullptr);
    addRequest(r1);

    ApprovalRequest r2;
    r2.id = genReqId(); r2.title = "RTGS Transfer — ₹12,00,000";
    r2.detail = "NB-10042026 to HDFC · Exceeds daily limit";
    r2.type = ApprovalType::TRANSFER; r2.status = ApprovalStatus::PENDING;
    r2.required_role = RequiredRole::BRANCH_MANAGER;
    r2.priority = 1; r2.created_at = time(nullptr);
    addRequest(r2);

    ApprovalRequest r3;
    r3.id = genReqId(); r3.title = "New Account — Meera Joshi";
    r3.detail = "Savings Account · KYC uploaded";
    r3.type = ApprovalType::ACCOUNT_OPEN; r3.status = ApprovalStatus::PENDING;
    r3.required_role = RequiredRole::ASST_MANAGER;
    r3.priority = 2; r3.created_at = time(nullptr);
    addRequest(r3);

    ApprovalRequest r4;
    r4.id = genReqId(); r4.title = "FD Premature Closure — Amit Shah";
    r4.detail = "FD #2 · ₹50,000 · Penalty applicable";
    r4.type = ApprovalType::FD_CLOSURE; r4.status = ApprovalStatus::PENDING;
    r4.required_role = RequiredRole::ASST_MANAGER;
    r4.priority = 3; r4.created_at = time(nullptr);
    addRequest(r4);
}

std::string ApprovalQueue::genReqId() {
    std::ostringstream oss;
    oss << "APR-" << std::to_string(++req_counter_);
    return oss.str();
}
