# 🏦 NexBank-OS

[![License: MIT](https://img.shields.io/badge/License-MIT-gold.svg)](LICENSE)
[![C++](https://img.shields.io/badge/Language-C%2B%2B17-blue.svg)](src/backend)
[![Platform](https://img.shields.io/badge/Platform-Linux%20%7C%20macOS-lightgrey.svg)](src/backend)
[![OS-Concepts](https://img.shields.io/badge/OS%20Concepts-13%20Integrated-success.svg)](docs/report/NexBank_OS_Report_Final.pdf)

> **NexBank-OS** is an enterprise-grade full-stack banking portal designed to bridge the gap between theoretical Operating System concepts and real-world high-concurrency systems. Built using a **C++ POSIX backend** and a premium **HTML5/CSS3/JS frontend Single Page Application (SPA)**, the system implements **13 core OS concepts** natively using direct system calls rather than simulations.

---

## 🗺️ System Architecture

NexBank-OS uses a multi-tier client-server architecture with connection-handling sockets and high-performance concurrency models:

```
                  ┌─────────────────────────────────────────┐
                  │          HTML5/CSS3/JS Frontend         │
                  │         (8-Page Single Page App)        │
                  └────────────────────┬────────────────────┘
                                       │
                                       │  TCP Socket IPC (Port 8080)
                                       ▼
                  ┌─────────────────────────────────────────┐
                  │        POSIX TCP Socket Server          │
                  │    (Multi-threaded Client Accept Loop)  │
                  └────────────────────┬────────────────────┘
                                       │
                                       │  Spawns Thread Per Client
                                       ▼
                  ┌─────────────────────────────────────────┐
                  │       Concurrent Worker Threads         │
                  │    (Slab Allocator / Mutex Protection)  │
                  └────────────────────┬────────────────────┘
                                       │
            ┌──────────────────────────┼──────────────────────────┐
            ▼                          ▼                          ▼
┌───────────────────────┐  ┌───────────────────────┐  ┌───────────────────────┐
│     Banker's Algo     │  │    Priority Queue     │  │   Pipe Audit Logger   │
│ (Safe State Transfer) │  │ (Condition Variables) │  │  (Producer-Consumer)  │
└───────────────────────┘  └───────────────────────┘  └───────────────────────┘
```

---

## 🛠️ 13 Integrated OS Concepts & APIs

| # | OS Concept | POSIX/C++ API | Real-World Banking Use Case |
|---|---|---|---|
| **1** | **Process & Thread Management** | `pthread_create`, `pthread_detach` | **Thread-Per-Client Model**: Spawns a dedicated worker thread for every client session. |
| **2** | **Coarse-Grained Mutex** | `pthread_mutex_t` (Map-Level) | **System-Wide Map Lock**: Ensures thread-safe access to account maps during search operations. |
| **3** | **Fine-Grained Mutex** | `pthread_mutex_t` (Per-Object) | **Account-Level Lock**: Locks specific accounts during balance modifications to allow parallel transfers. |
| **4** | **Module-Level Mutex** | `pthread_mutex_t` (Module-Level)| **Attendance & Payroll Lock**: Synchronizes shared record logs to prevent data race conditions. |
| **5** | **Counting Semaphores** | `sem_t` | **Concurrency Throttling**: Restricts simultaneous transfers to a maximum of 5 concurrent operations. |
| **6** | **Condition Variables** | `pthread_cond_t` | **Thread Signaling**: Keeps worker threads sleeping until a new manager approval request is enqueued. |
| **7** | **Priority Scheduling** | `std::priority_queue` (Min-Heap) | **Role-Based Approvals**: Schedules Manager approvals with high priority before Teller approvals. |
| **8** | **Deadlock Prevention** | Ordered Lock Acquisition | **Circular Wait Elimination**: Locks accounts by sorting account IDs to prevent deadlocks in cyclic transfers. |
| **9** | **Deadlock Avoidance** | Banker's Algorithm | **Safe State Verification**: Simulates transaction liquidity to guarantee system-wide safety before commits. |
| **10** | **Memory Management** | Slab Allocator (Custom Pool) | **High-Performance Memory Pool**: Implements a 128KB pre-allocated pool using placement `new` for fast accounts creation. |
| **11** | **Inter-Process IPC (Pipes)**| `pipe`, `read`, `write` | **Async Audit Logging**: Worker threads write events to a pipe; a dedicated logger thread consumes and writes to disk. |
| **12** | **Network IPC (Sockets)** | `socket`, `bind`, `listen`, `accept` | **TCP Network Server**: Provides standard raw communication endpoint on port 8080 for web clients. |
| **13** | **File Systems & I/O** | `std::ifstream`, `std::ofstream` | **Data Persistence**: Performs structured JSON serialization/deserialization to persist bank accounts state. |

---

## 📂 Project Repository Structure

```text
NexBank-OS/
├── src/
│   ├── backend/            # C++ POSIX Business Logic & TCP Server
│   │   ├── Makefile        # GNU Make build script
│   │   ├── main.cpp        # Entry point & system initializer
│   │   ├── *.cpp / *.h     # Business logic & OS modules
│   │   └── *.json          # Persistent database file
│   └── frontend/           # Premium HTML5/CSS3/JS Single Page Application
│       └── index.html      # Responsive dashboard with 8 functional pages
├── docs/
│   ├── report/             # Final Project Report (LaTeX source & PDF)
│   │   ├── NexBank_OS_Report_Final.pdf
│   │   └── NexBank_OS_Report_Final.tex
│   ├── walkthrough/        # Interactive HTML system explanations
│   │   ├── nexbank_os_walkthrough.html
│   │   └── nexbank_walkthrough_2.html
│   └── assets/             # System diagrams and high-resolution screenshots
│       ├── architecture_diagram.png
│       ├── data_flow_fund_transfer.png
│       ├── video_tour.webp
│       └── *.png
├── .gitignore              # Configured Git ignore patterns
├── LICENSE                 # MIT Open-Source License
└── README.md               # Main project documentation
```

---

## 🚀 Getting Started & Run Instructions

### Prerequisites
- **Operating System**: Linux or macOS (POSIX-compliant environment).
- **Compiler**: GCC/g++ with C++17 support (`g++ --version` >= 9.0).
- **Tools**: GNU Make (`make`).

### 📦 1. Build and Run the Backend
Open a terminal in the root directory and execute:
```bash
cd src/backend
make
./nexbank_emp
```
The C++ POSIX server will start, initialize the memory pool, load data, and listen on `127.0.0.1:8080`.

### 🌐 2. Open the Frontend
The frontend is a standalone Single Page Application.
* **Option A (Direct)**: Open `src/frontend/index.html` in any web browser.
* **Option B (Local Server)**: Run a simple HTTP server in the frontend directory for a better experience:
  ```bash
  cd src/frontend
  python3 -m http.server 3000
  ```
  Then open `http://localhost:3000` in your browser.

---

## 🧪 Testing and API Verification

You can directly interact with the TCP server using `netcat` (`nc`) to test APIs independently:

#### 🔐 Employee Login
```bash
echo '{"action":"login","emp_id":"EMP-001","password":"pass123"}' | nc localhost 8080
```

#### 💸 Fund Transfer
```bash
echo '{"action":"transfer","from":"NB-10042024","to":"NB-10042025","amount":50000.0}' | nc localhost 8080
```

---

## 👥 Authors & Guided By

* **Guidance**: Prof. Dr. Amruta Amune, CSE (AI&ML), Vishwakarma Institute of Technology, Pune
* **Project Team**:
  * Abhishek Bhangdiya (Roll No: 54)
  * Sanskar Bhandari (Roll No: 53)
  * Snehal Bandgar (Roll No: 40)
  * Pranav Bhandare (Roll No: 52)
  * Krushnamegh Chakke (Roll No: 70)

---

## 📄 License
This project is open-source and licensed under the [MIT License](LICENSE).
