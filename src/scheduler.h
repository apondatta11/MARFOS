/* scheduler.h - Priority + Round-Robin Scheduler with Configurable Quantum & Aging */
#ifndef SCHEDULER_H
#define SCHEDULER_H

#include "types.h"

#define DEFAULT_QUANTUM  3
#define AGING_THRESHOLD  100
#define MAX_PRIORITY     100

#define DEFER_START      1
#define DEFER_STOP       2

typedef struct defer_ctrl {
    int32_t ndefers;
    bool_t  attempt;
} defer_ctrl_t;

void     sched_init(void);
void     schedule(void);
int      sched_defer(int32_t action);
void     yield(void);
void     sched_tick(void);

/* Configurable time quantum (Good-to-Have) */
void     set_quantum(uint32_t q);
uint32_t get_quantum(void);

/* Priority Aging control (Bonus) */
void     set_aging(bool_t enabled);
bool_t   get_aging(void);

/* Assembly context switch routine in ctxsw.S */
extern void switch_context(uint32_t** old_sp, uint32_t** new_sp);

#endif
