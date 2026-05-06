# NexBank OS Project

**NexBank** is a full-stack banking system demonstrating **13 core Operating System concepts** through a real-world enterprise banking portal. The project bridges the gap between theoretical OS concepts and their practical application in building concurrent, safe, and performant software systems.

## Features & OS Concepts Integrated

- **Process Management**: Multi-threaded TCP server using POSIX threads (`pthread_create`, `pthread_join`)
- **Synchronization**: Granular Mutex Locks (`pthread_mutex_t`)
- **Concurrency Control**: Counting Semaphores (`sem_t`) restricting concurrent transactions
- **Deadlock Prevention**: Ordered mutex acquisition
- **Safe State Verification**: Banker's Algorithm ensures transaction safety
- **Priority Scheduling**: Requests handled using `std::priority_queue`
- **Thread Signaling**: Condition variables (`pthread_cond_t`) for worker threads
- **Memory Management**: Custom Slab Allocator (128KB memory pool)
- **Inter-Process Communication (IPC)**: POSIX Pipes for async logging & TCP Sockets for frontend connectivity
- **File I/O**: Structured JSON persistence

## Project Structure

```text
nexbank-os-project/
├── src/
│   ├── backend/        # C++ POSIX backend source code & Makefile
│   └── frontend/       # HTML/CSS/JS Single Page Application (8 pages)
├── docs/
│   ├── report/         # Final project report (.tex and .pdf)
│   ├── walkthrough/    # Interactive HTML walkthroughs
│   └── assets/         # Images and visual assets
├── .gitignore          # Git ignore rules
├── LICENSE             # MIT License
└── README.md           # Project documentation
```

## How to Run

### 1. Backend (Linux/macOS)
The backend uses POSIX APIs and must be run on a Unix-like environment.

```bash
cd src/backend
make
./nexbank_emp
```
The TCP server will start listening on port 8080.

### 2. Frontend
You don't need a web server to run the frontend. Simply open `src/frontend/index.html` in any modern web browser.

### 3. Testing the Backend via Netcat
You can directly interact with the TCP server using `netcat`:
```bash
# Login
echo '{"action":"login","emp_id":"EMP-001","password":"pass123"}' | nc localhost 8080
```

## License
This project is open-source and available under the MIT License.
