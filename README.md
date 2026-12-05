# kacchiOS — Extended Educational Operating System

**Course:** CSE 3202 (Operating Systems Sessional)  
**Base Kernel:** [kacchiOS](https://github.com/farhan-shakib/kacchiOS)  

## Implemented Components

1. **Memory Manager (`src/memory.h`, `src/memory.c`)**
   - Manages a 4 MB kernel memory pool starting after `__kernel_end`.
   - **Heap & Stack Allocation/Deallocation:** `heap_alloc()`, `heap_free()`, `stack_alloc()`, `stack_free()` with 8-byte alignment and magic-tag validation.
   - **Optimization:** Best-Fit search, block splitting, and address-ordered adjacent block coalescing, plus `mem_print_stats()`.

2. **Queue & Process Manager (`src/queue.h`, `src/queue.c`, `src/process.h`, `src/process.c`)**
   - Fixed-size process table (`proc_table[16]`) with `pcb_t` entries and `STACK_MAGIC` (`0x0A0AAAA9`) overflow guard.
   - **Process Lifecycle:** `create_proc()`, `make_ready()`, `kill_proc()`, `proc_exit()`, `suspend_proc()`, `resume_proc()`, `cleanup_terminated()`.
   - **Extended States:** `STATE_FREE`, `STATE_CURRENT`, `STATE_READY`, `STATE_TERMINATED`, `STATE_SLEEPING`, `STATE_WAITING`, `STATE_SUSPENDED`.
   - **Utility Functions:** `get_pid()`, `get_proc_state()`, `get_proc_name()`, `get_proc_prio()`, `set_proc_prio()`, `print_proc_table()`.
   - **IPC:** `send_msg()` and `recv_msg()` with blocking `STATE_WAITING` transitions.

3. **Scheduler & Context Switch (`src/scheduler.h`, `src/scheduler.c`, `src/ctxsw.S`)**
   - **Policy:** Priority-based scheduling with Round-Robin among equal-priority processes using a priority-ordered `READY_QUEUE` and Null Process (`PID 0`, priority `0`).
   - **Context Switch:** 32-bit x86 `switch_context()` in `ctxsw.S` saving/restoring `EBP`, `EFLAGS`, general-purpose registers (`pushal`/`popal`), and `ESP`.
   - **Configurable Time Quantum:** `set_quantum()` / `get_quantum()` (default `3` ticks) and deferred rescheduling (`sched_defer()`).
   - **Priority Aging:** `apply_aging()` boosts waiting ready processes every `3` ticks to prevent starvation and restores `base_priority` when dispatched.

## Build and Run

```bash
cd src
make clean
make
make run
```

## Interactive Shell Commands

| Command | Description |
| :--- | :--- |
| `help` | List all available commands |
| `ps` | Display the process table |
| `cleanup` | Reclaim `TERMINATED` process slots |
| `mem` | Display memory pool statistics and free blocks |
| `quantum [n]` | Get or set scheduler time quantum |
| `aging [on\|off]` | Enable or disable priority aging |
| `kill <pid>` | Terminate a process by PID |
| `demo_mem` | Demonstrate heap/stack allocation, splitting, and coalescing |
| `demo_sched` | Demonstrate Priority + Round-Robin scheduling |
| `demo_aging` | Demonstrate starvation prevention via priority aging |
| `demo_ipc` | Demonstrate `send_msg()` / `recv_msg()` IPC |
