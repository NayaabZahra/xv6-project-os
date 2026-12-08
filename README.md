# XV6 RISC-V Kernel Extension — Operating Systems Project

## Project Overview

This project extends the MIT `xv6-riscv` educational operating system with three kernel-level Operating Systems modules. The objective is to improve CPU scheduling, process monitoring, and inter-process communication (IPC).

The project demonstrates how operating-system concepts can be implemented inside a real educational kernel using system calls, process management, synchronization, and user-space utilities.

### Project Information

- **Base Kernel:** MIT xv6-RISC-V
- **Project Type:** Individual Operating Systems Project
- **Development Environment:** Windows with WSL2 Ubuntu
- **Emulation:** QEMU
- **Architecture:** RISC-V
- **Programming Language:** C

---

## Implemented Modules

### OS-01: Multilevel Feedback Queue (MLFQ) Scheduler

**Objective:** Improve CPU scheduling by assigning processes different priority levels and preventing starvation.

**Components:**

1. Three-Level Priority Management
2. Priority-Based Process Selection
3. Round-Robin Selection Within Priority Levels
4. CPU Time Allotment and Automatic Demotion
5. Aging-Based Priority Promotion

**Working Mechanism:**

The scheduler organizes runnable processes into three logical priority levels: High, Medium, and Low.

- New processes start at the High priority level.
- Processes are demoted when they consume their allocated CPU time.
- Higher-priority runnable processes are selected before lower-priority processes.
- Round-robin selection is used within each priority level.
- The aging mechanism promotes processes that have waited too long, helping prevent starvation.

**Scheduling Configuration:**

| Priority | CPU Time Allotment |
|---|---:|
| High | 4 timer ticks |
| Medium | 8 timer ticks |
| Low | 16 timer ticks |

The aging threshold is 50 timer ticks.

**Implementation:** Kernel process management and timer-interrupt handling.

---

### OS-02: Process Monitoring System

**Objective:** Provide visibility into process execution, resource information, scheduling priority, and waiting time.

**Components:**

1. Process Information Collection
2. Process State Monitoring
3. CPU Tick Tracking
4. MLFQ Priority Monitoring
5. Waiting-Time Tracking
6. User-Space Process Table (`ps`)

**Working Mechanism:**

The kernel collects information from its process table and makes the information available to user-space programs through a process-information system call.

The `ps` utility displays process information in a formatted table.

**Displayed Information:**

- Process ID (PID)
- Parent Process ID (PPID)
- Process State
- Memory Size
- CPU Timer Ticks
- MLFQ Priority
- Waiting Time
- Process Name
- Total Active Processes

**Implementation:** Kernel process information collection, a process-information system call, and the user-space `ps` utility.

---

### OS-03: Kernel IPC Message Queue

**Objective:** Enable processes to exchange messages through kernel-managed message queues.

**Components:**

1. Message Queue Manager
2. Fixed-Size Message Storage
3. Queue Creation System Call
4. Message Sending System Call
5. Message Receiving System Call
6. Blocking Receive and Process Synchronization
7. Queue Closing and Receiver Wakeup

**Working Mechanism:**

The kernel maintains a fixed number of message queues. Each queue stores messages in a circular buffer protected by a spinlock.

Processes communicate using the following operations:

- **Create:** Allocate a message queue.
- **Send:** Place a message into the queue.
- **Receive:** Retrieve a message from the queue.
- **Close:** Close a queue and wake processes waiting to receive messages.

When a receiver finds the queue empty, it sleeps until a message arrives or the queue is closed.

**Implementation Configuration:**

| Configuration | Value |
|---|---:|
| Maximum queue slots | 4 |
| Message capacity per queue | 8 |
| Maximum message size | 64 bytes |

Queue slots are not reused after closing in the current implementation.

**User-Space Demonstration:** `mqdemo`

The demonstration creates a queue, forks a child process, sends messages from the child, and receives them in the parent process.

---

## System Calls

The project introduces the following system-call interfaces:

| System Call | Purpose |
|---|---|
| `procinfo` | Retrieve process monitoring information |
| `mq_create` | Create a message queue |
| `mq_send` | Send a message |
| `mq_recv` | Receive a message |
| `mq_close` | Close a message queue |

These interfaces connect user-space programs with kernel functionality.

---

## Project Structure

Important project files include:

```text
xv6-project-os/
├── kernel/
│   ├── proc.c          # Process management and MLFQ scheduling
│   ├── proc.h          # Process and scheduler structures
│   ├── procinfo.h      # Process information interface
│   ├── trap.c          # Timer interrupt and CPU tick accounting
│   ├── mqueue.c        # Kernel message queue implementation
│   ├── syscall.c       # System call dispatch
│   └── sysproc.c       # System call implementations
│
├── user/
│   ├── ps.c            # Process monitoring utility
│   └── mqdemo.c        # IPC demonstration program
│
├── Makefile
└── README.md
```

---

## Build and Execution

### Requirements

- Windows operating system
- WSL2 with Ubuntu
- RISC-V GCC toolchain
- QEMU RISC-V emulator
- GNU Make

### Build the Kernel

Open the Ubuntu terminal and navigate to the project directory:

```bash
cd /mnt/c/Users/pc/Documents/GitHub/xv6-project-os
```

Build and launch xv6:

```bash
make qemu
```

### Test the Modules

At the xv6 shell prompt, run:

**Process Monitoring:**

```bash
ps
```

**IPC Message Queue Demonstration:**

```bash
mqdemo
```

The `ps` command displays process information, while `mqdemo` demonstrates communication between parent and child processes.

---

## Testing and Verification

The following functionality has been demonstrated:

| Module | Verification |
|---|---|
| OS-01: MLFQ Scheduler | Kernel builds and boots with the modified scheduler |
| OS-02: Process Monitoring | `ps` displays process information and scheduling statistics |
| OS-03: IPC Message Queue | `mqdemo` successfully demonstrates message sending and receiving |

The IPC demonstration verifies queue creation, message delivery, blocking receive, and queue closing.

---

## Technical Concepts Demonstrated

- Multilevel Feedback Queue Scheduling
- CPU Time Accounting
- Process States and Process Control
- Starvation Prevention through Aging
- Kernel-to-User Information Transfer
- System Call Implementation
- Inter-Process Communication
- Circular Buffer Management
- Spinlocks and Synchronization
- Process Sleep and Wakeup Mechanisms

---

## Future Improvements

Potential improvements include:

- Reusable message queue slots and queue destruction.
- Additional stress tests for queue capacity and synchronization.
- More detailed scheduler statistics.
- Extended process monitoring and reporting.
- Additional scheduling and IPC test programs.

---

## References

- MIT xv6-RISC-V Source Code: https://github.com/mit-pdos/xv6-riscv
- MIT xv6 Operating System Book: https://pdos.csail.mit.edu/6.1810/2024/xv6/book-riscv-rev4.pdf

---

**Project:** XV6 RISC-V Kernel Extension  
**Focus:** Operating Systems — Scheduling, Process Monitoring, and Inter-Process Communication
