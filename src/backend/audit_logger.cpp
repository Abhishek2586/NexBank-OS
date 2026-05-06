/*
 * audit_logger.cpp
 * OS Concept: Pipe (IPC)
 *   - pipe() creates a unidirectional byte channel between threads
 *   - Worker threads write log entries to pipe_fd_[1] (write end)
 *   - Dedicated reader thread reads from pipe_fd_[0] (read end)
 *   - This decouples logging from request processing (async I/O)
 */
#include "audit_logger.h"
#include <iostream>
#include <sstream>
#include <cstring>
#include <ctime>

AuditLogger::AuditLogger() : running_(false) {
    // OS Concept: Create pipe — two file descriptors
    if (pipe(pipe_fd_) < 0) {
        std::cerr << "[AuditLog] pipe() failed!\n";
    }
    pthread_mutex_init(&write_mutex_, nullptr);
    std::cout << "[AuditLog] Pipe created: read_fd="
              << pipe_fd_[0] << " write_fd=" << pipe_fd_[1] << "\n";
}

AuditLogger::~AuditLogger() {
    stop();
    pthread_mutex_destroy(&write_mutex_);
}

void AuditLogger::start() {
    running_ = true;
    // OS Concept: Spawn reader thread to consume from pipe
    pthread_create(&reader_thread_, nullptr, readerLoop, this);
    std::cout << "[AuditLog] Reader thread started TID="
              << reader_thread_ << "\n";
}

void AuditLogger::stop() {
    if (!running_) return;
    running_ = false;
    // Close write end so reader thread gets EOF
    close(pipe_fd_[1]);
    pthread_join(reader_thread_, nullptr);
    close(pipe_fd_[0]);
}

// OS Concept: write() to pipe — any thread can call this safely
void AuditLogger::log(const std::string& action,
                      const std::string& subject,
                      const std::string& detail) {
    // Build log entry
    time_t now = time(nullptr);
    char tbuf[32];
    strftime(tbuf, sizeof(tbuf), "%Y-%m-%d %H:%M:%S", localtime(&now));

    std::ostringstream oss;
    oss << "[" << tbuf << "] "
        << "TID=" << pthread_self() << " | "
        << action << " | " << subject << " | " << detail << "\n";
    std::string entry = oss.str();

    // OS Concept: Mutex before write() to avoid interleaved log lines
    pthread_mutex_lock(&write_mutex_);
    ssize_t _r1 = write(pipe_fd_[1], entry.c_str(), entry.size());
    (void)_r1;
    pthread_mutex_unlock(&write_mutex_);
}

// OS Concept: Reader thread — consumes from pipe (read end)
void* AuditLogger::readerLoop(void* arg) {
    AuditLogger* self = static_cast<AuditLogger*>(arg);
    char buf[512];
    std::string partial;

    while (true) {
        // OS Concept: read() blocks until data is available in pipe
        ssize_t n = read(self->pipe_fd_[0], buf, sizeof(buf) - 1);
        if (n <= 0) break; // pipe closed or error

        buf[n] = '\0';
        partial += buf;

        // Print each complete log line
        size_t pos;
        while ((pos = partial.find('\n')) != std::string::npos) {
            std::cout << "[AUDIT] " << partial.substr(0, pos) << "\n";
            partial.erase(0, pos + 1);
        }
    }
    std::cout << "[AuditLog] Reader thread exiting\n";
    return nullptr;
}
