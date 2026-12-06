/* scheduler.c - Priority + Round-Robin Scheduler with Aging and Time Quantum */
#include "scheduler.h"
#include "process.h"
#include "queue.h"
#include "interrupts.h"

static defer_ctrl_t defer;
static uint32_t time_quantum = DEFAULT_QUANTUM;
static uint32_t quantum_left = DEFAULT_QUANTUM;
static bool_t   aging_enabled = TRUE;

void sched_init(void) {
    defer.ndefers = 0;
    defer.attempt = FALSE;
    time_quantum = DEFAULT_QUANTUM;
    quantum_left = DEFAULT_QUANTUM;
    aging_enabled = TRUE;
}

int sched_defer(int32_t action) {
    uint32_t flags = irq_save();

    if (action == DEFER_START) {
        if (defer.ndefers++ == 0) {
            defer.attempt = FALSE;
        }
        irq_restore(flags);
        return OK;
    } else if (action == DEFER_STOP) {
        if (defer.ndefers <= 0) {
            irq_restore(flags);
            return SYSERR;
        }
        if ((--defer.ndefers == 0) && defer.attempt) {
            defer.attempt = FALSE;
            schedule();
        }
        irq_restore(flags);
        return OK;
    }

    irq_restore(flags);
    return SYSERR;
}

/* Apply priority aging to all ready processes to prevent starvation */
static void apply_aging(void) {
    int16_t tail = queue_tail(READY_QUEUE);
    int16_t curr = queue_tab[queue_head(READY_QUEUE)].next;
    int16_t next;

    while (curr != tail) {
        next = queue_tab[curr].next;
        if (curr != NULL_PID) {
            pcb_t* p = &proc_table[curr];
            p->wait_ticks++;
            if (p->wait_ticks >= AGING_THRESHOLD && p->priority < MAX_PRIORITY) {
                p->priority++;
                p->wait_ticks = 0;
                queue_remove(curr);
                queue_insert(curr, READY_QUEUE, p->priority);
            }
        }
        curr = next;
    }
}

void schedule(void) {
    uint32_t flags = irq_save();
    pcb_t* ptold;
    pcb_t* ptnew;
    int16_t next_pid;
    int32_t top_prio;

    if (defer.ndefers > 0) {
        defer.attempt = TRUE;
        irq_restore(flags);
        return;
    }

    ptold = &proc_table[current_pid];
    top_prio = queue_first_key(READY_QUEUE);

    if (ptold->state == STATE_CURRENT) {
        /* Keep running if strictly higher priority, or equal priority with quantum left */
        if (ptold->priority > top_prio ||
            (ptold->priority == top_prio && quantum_left > 0)) {
            irq_restore(flags);
            return;
        }

        /* Restore base priority when yielding/preempting so aging boost is temporary */
        ptold->priority = ptold->base_priority;
        ptold->state = STATE_READY;
        ptold->wait_ticks = 0;
        queue_insert((int16_t)current_pid, READY_QUEUE, ptold->priority);
    }

    next_pid = queue_dequeue(READY_QUEUE);
    if (next_pid == QUEUE_EMPTY) {
        /* Fallback to Null Process if ready queue is empty */
        next_pid = NULL_PID;
    }

    if (next_pid == current_pid) {
        ptold->state = STATE_CURRENT;
        quantum_left = time_quantum;
        irq_restore(flags);
        return;
    }

    current_pid = next_pid;
    ptnew = &proc_table[current_pid];
    ptnew->state = STATE_CURRENT;
    ptnew->wait_ticks = 0;
    ptnew->dispatch_count++;
    quantum_left = time_quantum;

    switch_context(&ptold->stack_ptr, &ptnew->stack_ptr);
    irq_restore(flags);
}

void yield(void) {
    uint32_t flags = irq_save();
    quantum_left = 0;
    schedule();
    irq_restore(flags);
}

void sched_tick(void) {
    uint32_t flags = irq_save();
    int32_t top_prio;

    proc_table[current_pid].cpu_ticks++;

    if (aging_enabled) {
        apply_aging();
    }

    if (quantum_left > 0) {
        quantum_left--;
    }

    top_prio = queue_first_key(READY_QUEUE);
    if (quantum_left == 0 || top_prio > proc_table[current_pid].priority) {
        schedule();
    }

    irq_restore(flags);
}

void set_quantum(uint32_t q) {
    if (q >= 1) {
        uint32_t flags = irq_save();
        time_quantum = q;
        if (quantum_left > q) {
            quantum_left = q;
        }
        irq_restore(flags);
    }
}

uint32_t get_quantum(void) {
    return time_quantum;
}

void set_aging(bool_t enabled) {
    uint32_t flags = irq_save();
    aging_enabled = enabled;
    irq_restore(flags);
}

bool_t get_aging(void) {
    return aging_enabled;
}
