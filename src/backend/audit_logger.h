/*
 * audit_logger.h + audit_logger.cpp
 * OS Concept: IPC via Pipe — main threads write to pipe,
 *             a dedicated reader thread writes to audit log file.
 *             This is classic producer-consumer via OS pipe.
 */
#pragma once
#include <string>
#include <pthread.h>
#include <unistd.h>

class AuditLogger {
public:
    AuditLogger();
    ~AuditLogger();

    void start();
    void stop();

    // Thread-safe log entry — writes to pipe (OS IPC)
    void log(const std::string& action,
             const std::string& subject,
             const std::string& detail);

private:
    int     pipe_fd_[2]; // OS Concept: pipe[0]=read, pipe[1]=write
    pthread_t reader_thread_;
    bool    running_;
    pthread_mutex_t write_mutex_; // protect pipe write end

    static void* readerLoop(void* arg);
};
