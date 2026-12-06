/* process.c - Process Table, Lifecycle, Utility Functions, and IPC */
#include "process.h"
#include "memory.h"
#include "scheduler.h"
#include "interrupts.h"
#include "string.h"
#include "serial.h"

pcb_t   proc_table[MAX_PROCS];
int32_t current_pid = NULL_PID;
int32_t active_procs = 0;

void proc_init(void) {
    int i;
    pcb_t* null_pcb;

    queue_init();

    for (i = 0; i < MAX_PROCS; i++) {
        memset(&proc_table[i], 0, sizeof(pcb_t));
        proc_table[i].state = STATE_FREE;
        proc_table[i].parent_pid = -1;
    }

    /* Set up Null Process at PID 0 (uses boot stack) */
    null_pcb = &proc_table[NULL_PID];
    null_pcb->state = STATE_CURRENT;
    null_pcb->priority = 0;
    null_pcb->base_priority = 0;
    null_pcb->stack_ptr = NULL;
    null_pcb->stack_base = NULL;
    null_pcb->stack_size = 0;
    strcpy(null_pcb->name, "null_proc");
    null_pcb->parent_pid = -1;

    current_pid = NULL_PID;
    active_procs = 1;
}

static int32_t alloc_pid_slot(void) {
    int i;
    /* Prefer unused FREE slots first */
    for (i = 1; i < MAX_PROCS; i++) {
        if (proc_table[i].state == STATE_FREE) {
            return i;
        }
    }
    /* Reuse TERMINATED slots only after safely reclaiming their stack */
    for (i = 1; i < MAX_PROCS; i++) {
        if (proc_table[i].state == STATE_TERMINATED && i != current_pid) {
            if (proc_table[i].stack_base != NULL) {
                void* stk = proc_table[i].stack_base;
                proc_table[i].stack_base = NULL;
                stack_free(stk);
            }
            proc_table[i].state = STATE_FREE;
            return i;
        }
    }
    return SYSERR;
}

int32_t create_proc(void (*entry)(void), uint32_t stack_size, int32_t priority, const char* name) {
    uint32_t flags;
    int32_t pid;
    void* stk_base;
    uint32_t* sp;
    pcb_t* pcb;
    int i;

    if (entry == NULL || priority < 1) {
        return SYSERR;
    }
    if (stack_size < 1024) {
        stack_size = DEFAULT_STK_SZ;
    }

    flags = irq_save();
    pid = alloc_pid_slot();
    if (pid == SYSERR) {
        irq_restore(flags);
        return SYSERR;
    }

    stk_base = stack_alloc(stack_size);
    if (stk_base == NULL) {
        irq_restore(flags);
        return SYSERR;
    }

    /* Write overflow guard magic at the bottom of the stack */
    *(uint32_t*)stk_base = STACK_MAGIC;

    /* Prepare initial stack frame matching ctxsw.S pop sequence */
    sp = (uint32_t*)((uint8_t*)stk_base + stack_size);
    *(--sp) = (uint32_t)proc_exit;   /* Return address when entry() returns */
    *(--sp) = (uint32_t)entry;       /* Return address popped by ctxsw ret */
    *(--sp) = 0;                     /* Initial EBP */
    *(--sp) = 0x00000202U;           /* Initial EFLAGS (IF=1, reserved bit 1=1) */
    for (i = 0; i < 8; i++) {
        *(--sp) = 0;                 /* Initial pushal registers */
    }

    pcb = &proc_table[pid];
    pcb->state = STATE_SUSPENDED;
    pcb->priority = priority;
    pcb->base_priority = priority;
    pcb->stack_ptr = sp;
    pcb->stack_base = stk_base;
    pcb->stack_size = stack_size;
    strncpy(pcb->name, (name != NULL) ? name : "unnamed", PROC_NAME_LEN - 1);
    pcb->name[PROC_NAME_LEN - 1] = '\0';
    pcb->parent_pid = current_pid;
    pcb->wait_ticks = 0;
    pcb->dispatch_count = 0;
    pcb->cpu_ticks = 0;
    pcb->msg = 0;
    pcb->has_msg = FALSE;

    active_procs++;
    irq_restore(flags);
    return pid;
}

int make_ready(int32_t pid, bool_t do_resched) {
    uint32_t flags;
    pcb_t* pcb;

    if (!is_valid_pid(pid) || pid == NULL_PID) {
        return SYSERR;
    }

    flags = irq_save();
    pcb = &proc_table[pid];
    if (pcb->state == STATE_FREE || pcb->state == STATE_TERMINATED || pcb->state == STATE_READY) {
        irq_restore(flags);
        return SYSERR;
    }

    pcb->state = STATE_READY;
    pcb->wait_ticks = 0;
    queue_insert((int16_t)pid, READY_QUEUE, pcb->priority);

    if (do_resched) {
        schedule();
    }
    irq_restore(flags);
    return OK;
}

int kill_proc(int32_t pid) {
    uint32_t flags;
    pcb_t* pcb;

    if (pid <= NULL_PID || pid >= MAX_PROCS) {
        return SYSERR;
    }

    flags = irq_save();
    pcb = &proc_table[pid];
    if (pcb->state == STATE_FREE || pcb->state == STATE_TERMINATED) {
        irq_restore(flags);
        return SYSERR;
    }

    if (pcb->state == STATE_READY) {
        queue_remove((int16_t)pid);
    } else if (pcb->state == STATE_SLEEPING) {
        queue_remove_delta((int16_t)pid, SLEEP_QUEUE);
    }

    pcb->state = STATE_TERMINATED;
    pcb->stack_ptr = NULL;
    active_procs--;

    if (pid == current_pid) {
        /* Defer freeing current_pid's active stack until switched away in safe non-ISR context */
        schedule();
    } else if (pcb->stack_base != NULL) {
        void* stk = pcb->stack_base;
        pcb->stack_base = NULL;
        stack_free(stk);
    }

    irq_restore(flags);
    return OK;
}

void proc_exit(void) {
    kill_proc(current_pid);
}

void reclaim_terminated_stacks(void) {
    uint32_t flags = irq_save();
    int i;
    for (i = 1; i < MAX_PROCS; i++) {
        if (proc_table[i].state == STATE_TERMINATED && i != current_pid && proc_table[i].stack_base != NULL) {
            void* stk = proc_table[i].stack_base;
            proc_table[i].stack_base = NULL;
            stack_free(stk);
        }
    }
    irq_restore(flags);
}

void cleanup_terminated(void) {
    uint32_t flags = irq_save();
    int i;
    reclaim_terminated_stacks();
    for (i = 1; i < MAX_PROCS; i++) {
        if (proc_table[i].state == STATE_TERMINATED && proc_table[i].stack_base == NULL) {
            proc_table[i].state = STATE_FREE;
        }
    }
    irq_restore(flags);
}

int suspend_proc(int32_t pid) {
    uint32_t flags;
    pcb_t* pcb;

    if (pid <= NULL_PID || pid >= MAX_PROCS) {
        return SYSERR;
    }

    flags = irq_save();
    pcb = &proc_table[pid];
    if (pcb->state != STATE_READY && pcb->state != STATE_CURRENT) {
        irq_restore(flags);
        return SYSERR;
    }

    if (pcb->state == STATE_READY) {
        queue_remove((int16_t)pid);
        pcb->state = STATE_SUSPENDED;
    } else {
        pcb->state = STATE_SUSPENDED;
        schedule();
    }
    irq_restore(flags);
    return OK;
}

int resume_proc(int32_t pid) {
    uint32_t flags;
    int res;

    if (pid <= NULL_PID || pid >= MAX_PROCS) {
        return SYSERR;
    }

    flags = irq_save();
    if (proc_table[pid].state != STATE_SUSPENDED) {
        irq_restore(flags);
        return SYSERR;
    }
    res = make_ready(pid, TRUE);
    irq_restore(flags);
    return res;
}

int32_t get_pid(void) {
    return current_pid;
}

uint8_t get_proc_state(int32_t pid) {
    if (pid < 0 || pid >= MAX_PROCS) {
        return STATE_FREE;
    }
    return proc_table[pid].state;
}

const char* get_proc_name(int32_t pid) {
    if (!is_valid_pid(pid)) {
        return "UNKNOWN";
    }
    return proc_table[pid].name;
}

int32_t get_proc_prio(int32_t pid) {
    if (!is_valid_pid(pid)) {
        return SYSERR;
    }
    return proc_table[pid].priority;
}

int32_t set_proc_prio(int32_t pid, int32_t new_prio) {
    uint32_t flags;
    int32_t old_prio;
    pcb_t* pcb;

    if (!is_valid_pid(pid) || pid == NULL_PID || new_prio < 1) {
        return SYSERR;
    }

    flags = irq_save();
    pcb = &proc_table[pid];
    old_prio = pcb->base_priority;
    pcb->base_priority = new_prio;
    pcb->priority = new_prio;

    if (pcb->state == STATE_READY) {
        queue_remove((int16_t)pid);
        queue_insert((int16_t)pid, READY_QUEUE, pcb->priority);
        schedule();
    } else if (pcb->state == STATE_CURRENT) {
        schedule();
    }
    irq_restore(flags);
    return old_prio;
}

const char* state_to_str(uint8_t state) {
    switch (state) {
        case STATE_FREE:       return "FREE";
        case STATE_CURRENT:    return "CURRENT";
        case STATE_READY:      return "READY";
        case STATE_TERMINATED: return "TERMINATED";
        case STATE_SLEEPING:   return "SLEEPING";
        case STATE_WAITING:    return "WAITING";
        case STATE_SUSPENDED:  return "SUSPENDED";
        default:               return "UNKNOWN";
    }
}

static int count_digits(int32_t num) {
    int d = 1;
    if (num < 0) {
        num = -num;
        d++;
    }
    while (num >= 10) {
        num /= 10;
        d++;
    }
    return d;
}

static void print_spaces(int n) {
    while (n-- > 0) {
        serial_putc(' ');
    }
}

void print_proc_table(void) {
    int i;
    serial_puts("\nPID  NAME             STATE       PRIO(BASE)  DISPATCH   CPU TICKS  WAIT TICKS\n");
    serial_puts("------------------------------------------------------------------------------\n");
    for (i = 0; i < MAX_PROCS; i++) {
        pcb_t* p = &proc_table[i];
        int len;
        if (p->state == STATE_FREE) {
            continue;
        }

        serial_put_int(i);
        print_spaces(5 - count_digits(i));

        serial_puts(p->name);
        len = (int)strlen(p->name);
        print_spaces(17 - len);

        const char* st = state_to_str(p->state);
        serial_puts(st);
        len = (int)strlen(st);
        print_spaces(12 - len);

        serial_put_int(p->priority);
        serial_putc('(');
        serial_put_int(p->base_priority);
        serial_putc(')');
        len = count_digits(p->priority) + count_digits(p->base_priority) + 2;
        print_spaces(12 - len);

        serial_put_uint(p->dispatch_count);
        print_spaces(11 - count_digits((int32_t)p->dispatch_count));

        serial_put_uint(p->cpu_ticks);
        print_spaces(11 - count_digits((int32_t)p->cpu_ticks));

        serial_put_uint(p->wait_ticks);
        serial_puts("\n");
    }
    serial_puts("\n");
}

/* IPC: Send a 32-bit message to target pid */
int send_msg(int32_t pid, uint32_t msg) {
    uint32_t flags;
    pcb_t* target;

    if (!is_valid_pid(pid) || pid == NULL_PID) {
        return SYSERR;
    }

    flags = irq_save();
    target = &proc_table[pid];
    if (target->state == STATE_FREE || target->state == STATE_TERMINATED || target->has_msg) {
        irq_restore(flags);
        return SYSERR;
    }

    target->msg = msg;
    target->has_msg = TRUE;

    if (target->state == STATE_WAITING) {
        make_ready(pid, TRUE);
    }
    irq_restore(flags);
    return OK;
}

/* IPC: Receive a message (blocks atomically in STATE_WAITING if none available) */
uint32_t recv_msg(void) {
    uint32_t flags = irq_save();
    pcb_t* self = &proc_table[current_pid];
    uint32_t msg;

    while (!self->has_msg) {
        self->state = STATE_WAITING;
        schedule();
    }

    msg = self->msg;
    self->has_msg = FALSE;
    irq_restore(flags);
    return msg;
}

/* Timed delay in milliseconds using relative-key delta list (Topic 14) */
int sleep_ms(uint32_t ms) {
    uint32_t flags;
    uint32_t tick_ms;
    uint32_t ticks;
    pcb_t* self;

    if (current_pid == NULL_PID) {
        return SYSERR;
    }
    if (ms == 0U) {
        yield();
        return OK;
    }

    tick_ms = 1000U / PIT_FREQUENCY;
    if (tick_ms == 0U) {
        tick_ms = 1U;
    }
    ticks = (ms + tick_ms - 1U) / tick_ms;

    flags = irq_save();
    self = &proc_table[current_pid];
    self->state = STATE_SLEEPING;
    if (queue_insert_delta((int16_t)current_pid, SLEEP_QUEUE, (int32_t)ticks) != OK) {
        self->state = STATE_CURRENT;
        irq_restore(flags);
        return SYSERR;
    }
    schedule();
    irq_restore(flags);
    return OK;
}

#define MAX_SLEEP_SECONDS (0xFFFFFFFFU / 1000U)

int sleep(uint32_t seconds) {
    if (seconds > MAX_SLEEP_SECONDS) {
        return SYSERR;
    }
    return sleep_ms(seconds * 1000U);
}

/* Called on each hardware clock tick to decrement sleep delta list head */
void sleep_tick(void) {
    uint32_t flags = irq_save();

    if (!queue_is_empty(SLEEP_QUEUE)) {
        int16_t first = queue_first_id(SLEEP_QUEUE);
        if (first != QUEUE_EMPTY) {
            queue_tab[first].key--;
        }

        while (!queue_is_empty(SLEEP_QUEUE) && queue_first_key(SLEEP_QUEUE) <= 0) {
            int16_t pid = queue_dequeue(SLEEP_QUEUE);
            if (pid != QUEUE_EMPTY && proc_table[pid].state == STATE_SLEEPING) {
                make_ready((int32_t)pid, FALSE);
            }
        }
    }

    irq_restore(flags);
}
