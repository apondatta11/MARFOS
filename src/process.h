/* process.h - Process Control Block, States, and IPC */
#ifndef PROCESS_H
#define PROCESS_H

#include "types.h"
#include "queue.h"

#define NULL_PID        0
#define PROC_NAME_LEN   16
#define DEFAULT_STK_SZ  4096
#define STACK_MAGIC     0x0A0AAAA9U

/* Process states (Must-Have + Bonus extended states) */
#define STATE_FREE        0
#define STATE_CURRENT     1
#define STATE_READY       2
#define STATE_TERMINATED  3
#define STATE_SLEEPING    4
#define STATE_WAITING     5
#define STATE_SUSPENDED   6

typedef struct pcb {
    uint8_t   state;                  /* Current process state */
    int32_t   priority;               /* Effective scheduling priority */
    int32_t   base_priority;          /* Original priority (for aging reset) */
    uint32_t* stack_ptr;              /* Saved ESP during context switch */
    void*     stack_base;             /* Base address of allocated stack */
    uint32_t  stack_size;             /* Stack size in bytes */
    char      name[PROC_NAME_LEN];    /* Human-readable process name */
    int32_t   parent_pid;             /* Creator process ID */
    uint32_t  wait_ticks;             /* Ticks spent waiting in ready queue */
    uint32_t  dispatch_count;         /* Times dispatched onto CPU */
    uint32_t  cpu_ticks;              /* Actual PIT timer ticks executed */
    uint32_t  msg;                    /* IPC message buffer */
    bool_t    has_msg;                /* TRUE if a message is pending */
} pcb_t;

extern pcb_t   proc_table[MAX_PROCS];
extern int32_t current_pid;
extern int32_t active_procs;

#define is_valid_pid(pid) ((pid) >= 0 && (pid) < MAX_PROCS && proc_table[(pid)].state != STATE_FREE)

void proc_init(void);

/* Core process lifecycle */
int32_t create_proc(void (*entry)(void), uint32_t stack_size, int32_t priority, const char* name);
int     make_ready(int32_t pid, bool_t do_resched);
int     kill_proc(int32_t pid);
void    proc_exit(void);
void    reclaim_terminated_stacks(void);
void    cleanup_terminated(void);

/* State transition & utility functions (Good-to-Have) */
int         suspend_proc(int32_t pid);
int         resume_proc(int32_t pid);
int32_t     get_pid(void);
uint8_t     get_proc_state(int32_t pid);
const char* get_proc_name(int32_t pid);
int32_t     get_proc_prio(int32_t pid);
int32_t     set_proc_prio(int32_t pid, int32_t new_prio);
const char* state_to_str(uint8_t state);
void        print_proc_table(void);

/* Inter-Process Communication (Bonus) */
int      send_msg(int32_t pid, uint32_t msg);
uint32_t recv_msg(void);

/* Timed Delay / Delta List (Topic 14: RTC Management) */
int      sleep_ms(uint32_t ms);
int      sleep(uint32_t seconds);
void     sleep_tick(void);

#endif
