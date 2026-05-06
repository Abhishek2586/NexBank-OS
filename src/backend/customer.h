/*
 * customer.h + customer.cpp — Customer Account Management
 * OS Concepts: per-account mutex, memory pool, semaphore on transfers
 */
#pragma once
#include "memory_pool.h"
#include "audit_logger.h"
#include <string>
#include <vector>
#include <unordered_map>
#include <pthread.h>
#include <semaphore.h>
#include <ctime>

enum class AccType   { SAVINGS, CURRENT, FD, LOAN };
enum class AccStatus { ACTIVE, FROZEN, CLOSED };
enum class KycStatus { VERIFIED, PENDING, REJECTED };

struct Transaction {
    std::string id;
    std::string from_acc;
    std::string to_acc;
    double      amount;
    std::string mode;       // IMPS, NEFT, RTGS, UPI, CASH
    std::string status;     // success, pending, failed
    std::string processed_by; // employee ID who processed
    pthread_t   thread_id;  // OS: thread that processed this
    time_t      timestamp;
};

struct CustomerAccount {
    std::string  acc_no;
    std::string  holder_name;
    std::string  mobile;
    double       balance;
    AccType      type;
    AccStatus    status;
    KycStatus    kyc;
    std::vector<Transaction> history;
    pthread_mutex_t mutex; // OS Concept: per-account mutex
};

class CustomerStore {
public:
    CustomerStore(MemoryPool* pool, AuditLogger* logger);
    ~CustomerStore();

    CustomerAccount* getAccount(const std::string& acc_no);
    bool createAccount(const std::string& acc_no,
                       const std::string& name,
                       const std::string& mobile,
                       double initial_balance,
                       AccType type = AccType::SAVINGS);
    bool freezeAccount(const std::string& acc_no, const std::string& by_emp);
    bool unfreezeAccount(const std::string& acc_no, const std::string& by_emp);
    bool updateKyc(const std::string& acc_no, KycStatus kyc);

    // Thread-safe transfer with Banker's Algorithm check
    Transaction transfer(const std::string& from, const std::string& to,
                         double amount, const std::string& mode,
                         const std::string& by_emp);

    Transaction deposit(const std::string& acc_no, double amount,
                        const std::string& by_emp);
    Transaction withdraw(const std::string& acc_no, double amount,
                         const std::string& by_emp);

    std::vector<CustomerAccount*> getAllAccounts();
    std::vector<Transaction>      getHistory(const std::string& acc_no);

    // Semaphore: max 5 concurrent transfers
    sem_t transfer_sem;

    void loadSampleData();

private:
    MemoryPool*  pool_;
    AuditLogger* logger_;

    std::unordered_map<std::string, CustomerAccount*> accounts_;
    pthread_mutex_t map_mutex_;
    pthread_mutex_t banker_mutex_;
    std::unordered_map<std::string, double> allocated_;

    bool    isSafeState(const std::string& from, double amount);
    int     txn_counter_ = 0;
    std::string genTxnId();
};
