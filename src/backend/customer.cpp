/*
 * customer.cpp
 * OS Concepts demonstrated:
 *   - pthread_mutex_t per account   → race-free balance updates
 *   - Ordered mutex acquisition     → no circular wait (deadlock prevention)
 *   - sem_t transfer_sem            → max 5 concurrent transfers
 *   - Banker's Algorithm            → safe-state check before transfer
 *   - pthread_self()                → audit trail records which thread ran txn
 */
#include "customer.h"
#include <iostream>
#include <sstream>
#include <iomanip>
#include <stdexcept>
#include <algorithm>
#include <ctime>

CustomerStore::CustomerStore(MemoryPool* pool, AuditLogger* logger)
    : pool_(pool), logger_(logger) {
    pthread_mutex_init(&map_mutex_, nullptr);
    pthread_mutex_init(&banker_mutex_, nullptr);
    // OS Concept: semaphore — max 5 concurrent transfers
    sem_init(&transfer_sem, 0, 5);
    std::cout << "[CustStore] Semaphore init (max 5 concurrent transfers)\n";
}

CustomerStore::~CustomerStore() {
    for (auto& [k, a] : accounts_) pthread_mutex_destroy(&a->mutex);
    pthread_mutex_destroy(&map_mutex_);
    pthread_mutex_destroy(&banker_mutex_);
    sem_destroy(&transfer_sem);
}

bool CustomerStore::createAccount(const std::string& acc_no,
                                  const std::string& name,
                                  const std::string& mobile,
                                  double initial_balance,
                                  AccType type) {
    pthread_mutex_lock(&map_mutex_);
    if (accounts_.count(acc_no)) { pthread_mutex_unlock(&map_mutex_); return false; }

    // OS Concept: Memory Pool allocation
    CustomerAccount* acc = pool_->allocate<CustomerAccount>();
    acc->acc_no      = acc_no;
    acc->holder_name = name;
    acc->mobile      = mobile;
    acc->balance     = initial_balance;
    acc->type        = type;
    acc->status      = AccStatus::ACTIVE;
    acc->kyc         = KycStatus::PENDING;
    pthread_mutex_init(&acc->mutex, nullptr); // OS: per-account mutex

    accounts_[acc_no] = acc;
    pthread_mutex_unlock(&map_mutex_);

    logger_->log("CREATE_ACC", acc_no, "Account created for " + name);
    std::cout << "[CustStore] Account created: " << acc_no << " — " << name << "\n";
    return true;
}

CustomerAccount* CustomerStore::getAccount(const std::string& acc_no) {
    pthread_mutex_lock(&map_mutex_);
    auto it = accounts_.find(acc_no);
    CustomerAccount* a = (it != accounts_.end()) ? it->second : nullptr;
    pthread_mutex_unlock(&map_mutex_);
    return a;
}

bool CustomerStore::freezeAccount(const std::string& acc_no,
                                  const std::string& by_emp) {
    CustomerAccount* acc = getAccount(acc_no);
    if (!acc) return false;
    pthread_mutex_lock(&acc->mutex);
    acc->status = AccStatus::FROZEN;
    pthread_mutex_unlock(&acc->mutex);
    logger_->log("FREEZE", acc_no, "Frozen by employee: " + by_emp);
    std::cout << "[CustStore] Account frozen: " << acc_no << " by " << by_emp << "\n";
    return true;
}

bool CustomerStore::unfreezeAccount(const std::string& acc_no,
                                    const std::string& by_emp) {
    CustomerAccount* acc = getAccount(acc_no);
    if (!acc) return false;
    pthread_mutex_lock(&acc->mutex);
    acc->status = AccStatus::ACTIVE;
    pthread_mutex_unlock(&acc->mutex);
    logger_->log("UNFREEZE", acc_no, "Unfrozen by: " + by_emp);
    return true;
}

bool CustomerStore::updateKyc(const std::string& acc_no, KycStatus kyc) {
    CustomerAccount* acc = getAccount(acc_no);
    if (!acc) return false;
    pthread_mutex_lock(&acc->mutex);
    acc->kyc = kyc;
    pthread_mutex_unlock(&acc->mutex);
    logger_->log("KYC_UPDATE", acc_no, "KYC status updated");
    return true;
}

// ─── Deposit ─────────────────────────────────────────────────────────────────
Transaction CustomerStore::deposit(const std::string& acc_no,
                                   double amount,
                                   const std::string& by_emp) {
    Transaction txn;
    txn.id           = genTxnId();
    txn.to_acc       = acc_no;
    txn.amount       = amount;
    txn.mode         = "CASH";
    txn.processed_by = by_emp;
    txn.thread_id    = pthread_self(); // OS: record thread
    txn.timestamp    = time(nullptr);

    CustomerAccount* acc = getAccount(acc_no);
    if (!acc) { txn.status = "failed"; return txn; }

    // OS Concept: Mutex lock before modifying balance
    std::cout << "[Mutex] Thread " << pthread_self()
              << " locking account " << acc_no << " for deposit\n";
    pthread_mutex_lock(&acc->mutex);

    if (acc->status != AccStatus::ACTIVE) {
        pthread_mutex_unlock(&acc->mutex);
        txn.status = "failed";
        return txn;
    }
    acc->balance += amount;
    txn.status    = "success";
    acc->history.push_back(txn);

    pthread_mutex_unlock(&acc->mutex);
    std::cout << "[Mutex] Thread " << pthread_self()
              << " released lock on " << acc_no << "\n";

    logger_->log("DEPOSIT", acc_no, "₹" + std::to_string(amount) + " by " + by_emp);
    return txn;
}

// ─── Withdraw ────────────────────────────────────────────────────────────────
Transaction CustomerStore::withdraw(const std::string& acc_no,
                                    double amount,
                                    const std::string& by_emp) {
    Transaction txn;
    txn.id           = genTxnId();
    txn.from_acc     = acc_no;
    txn.amount       = amount;
    txn.mode         = "CASH";
    txn.processed_by = by_emp;
    txn.thread_id    = pthread_self();
    txn.timestamp    = time(nullptr);

    CustomerAccount* acc = getAccount(acc_no);
    if (!acc) { txn.status = "failed"; return txn; }

    pthread_mutex_lock(&acc->mutex);
    if (acc->status != AccStatus::ACTIVE || acc->balance < amount) {
        pthread_mutex_unlock(&acc->mutex);
        txn.status = "failed";
        return txn;
    }
    acc->balance -= amount;
    txn.status    = "success";
    acc->history.push_back(txn);
    pthread_mutex_unlock(&acc->mutex);

    logger_->log("WITHDRAW", acc_no, "₹" + std::to_string(amount) + " by " + by_emp);
    return txn;
}

// ─── Transfer (Full OS-concept showcase) ─────────────────────────────────────
Transaction CustomerStore::transfer(const std::string& from,
                                    const std::string& to,
                                    double amount,
                                    const std::string& mode,
                                    const std::string& by_emp) {
    Transaction txn;
    txn.id           = genTxnId();
    txn.from_acc     = from;
    txn.to_acc       = to;
    txn.amount       = amount;
    txn.mode         = mode;
    txn.processed_by = by_emp;
    txn.thread_id    = pthread_self();
    txn.timestamp    = time(nullptr);

    CustomerAccount* src = getAccount(from);
    CustomerAccount* dst = getAccount(to);
    if (!src || !dst) { txn.status = "failed"; return txn; }

    // OS Concept 1: Banker's Algorithm — safe state check
    std::cout << "[Banker] Checking safe state for transfer "
              << from << " -> " << to << " ₹" << amount << "\n";
    if (!isSafeState(from, amount)) {
        txn.status = "failed";
        std::cout << "[Banker] UNSAFE — transfer rejected\n";
        logger_->log("TRANSFER_BLOCKED", from, "Banker's algo blocked transfer");
        return txn;
    }
    std::cout << "[Banker] Safe state OK\n";

    // OS Concept 2: Semaphore — allow max 5 concurrent transfers
    std::cout << "[Semaphore] Thread " << pthread_self() << " waiting...\n";
    sem_wait(&transfer_sem);
    std::cout << "[Semaphore] Acquired by thread " << pthread_self() << "\n";

    // OS Concept 3: Ordered mutex acquisition — always lock lower acc first
    // This prevents circular wait (a key deadlock condition)
    CustomerAccount* first  = (from < to) ? src : dst;
    CustomerAccount* second = (from < to) ? dst : src;

    std::cout << "[Mutex] Locking " << first->acc_no
              << " then " << second->acc_no << "\n";
    pthread_mutex_lock(&first->mutex);
    pthread_mutex_lock(&second->mutex);

    if (src->status != AccStatus::ACTIVE ||
        dst->status != AccStatus::ACTIVE ||
        src->balance < amount) {
        pthread_mutex_unlock(&second->mutex);
        pthread_mutex_unlock(&first->mutex);
        sem_post(&transfer_sem);
        txn.status = "failed";
        return txn;
    }

    src->balance -= amount;
    dst->balance += amount;
    txn.status    = "success";
    src->history.push_back(txn);
    dst->history.push_back(txn);

    pthread_mutex_unlock(&second->mutex);
    pthread_mutex_unlock(&first->mutex);

    // OS Concept 4: Release semaphore
    sem_post(&transfer_sem);
    std::cout << "[Semaphore] Released by thread " << pthread_self() << "\n";

    logger_->log("TRANSFER", from + "->" + to,
                 "₹" + std::to_string(amount) + " " + mode + " by " + by_emp);
    std::cout << "[Transfer] SUCCESS " << from << "->" << to
              << " ₹" << amount << " via " << mode << "\n";
    return txn;
}

std::vector<CustomerAccount*> CustomerStore::getAllAccounts() {
    pthread_mutex_lock(&map_mutex_);
    std::vector<CustomerAccount*> result;
    for (auto& [k, v] : accounts_) result.push_back(v);
    pthread_mutex_unlock(&map_mutex_);
    return result;
}

std::vector<Transaction> CustomerStore::getHistory(const std::string& acc_no) {
    CustomerAccount* acc = getAccount(acc_no);
    if (!acc) return {};
    pthread_mutex_lock(&acc->mutex);
    auto h = acc->history;
    pthread_mutex_unlock(&acc->mutex);
    std::reverse(h.begin(), h.end());
    return h;
}

// ─── Banker's Algorithm ──────────────────────────────────────────────────────
bool CustomerStore::isSafeState(const std::string& from, double amount) {
    pthread_mutex_lock(&banker_mutex_);
    CustomerAccount* acc = getAccount(from);
    if (!acc) { pthread_mutex_unlock(&banker_mutex_); return false; }

    double effective = acc->balance - allocated_[from];
    if (effective < amount) {
        pthread_mutex_unlock(&banker_mutex_);
        return false;
    }
    allocated_[from] += amount;
    pthread_mutex_unlock(&banker_mutex_);

    // Release tentative allocation after actual commit
    pthread_mutex_lock(&banker_mutex_);
    allocated_[from] -= amount;
    pthread_mutex_unlock(&banker_mutex_);
    return true;
}

void CustomerStore::loadSampleData() {
    createAccount("NB-10042024", "Rahul Kumar",  "9876543210", 284750.0);
    createAccount("NB-10042025", "Priya Mehta",  "9876543211", 112300.0);
    createAccount("NB-10042026", "Amit Shah",    "9876543212", 450000.0);
    createAccount("NB-10042027", "Sneha Raj",    "9876543213",  88200.0);
    createAccount("NB-10042028", "Vijay Patil",  "9876543214",  22100.0);
    // Mark some KYC as verified
    updateKyc("NB-10042024", KycStatus::VERIFIED);
    updateKyc("NB-10042025", KycStatus::VERIFIED);
    updateKyc("NB-10042026", KycStatus::VERIFIED);
    freezeAccount("NB-10042027", "EMP-001");
}

std::string CustomerStore::genTxnId() {
    std::ostringstream oss;
    oss << "TXN" << std::setfill('0') << std::setw(7) << ++txn_counter_;
    return oss.str();
}
