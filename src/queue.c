/* queue.c - Priority-Ordered Doubly-Linked Queue Implementation */
#include "queue.h"
#include "interrupts.h"

queue_node_t queue_tab[NQENT];

int16_t queue_head(int16_t qid) {
    return (int16_t)(MAX_PROCS + (qid * 2));
}

int16_t queue_tail(int16_t qid) {
    return (int16_t)(MAX_PROCS + (qid * 2) + 1);
}

void queue_init(void) {
    int i;
    for (i = 0; i < MAX_PROCS; i++) {
        queue_tab[i].next = QUEUE_EMPTY;
        queue_tab[i].prev = QUEUE_EMPTY;
        queue_tab[i].key = 0;
    }

    for (i = 0; i < NUM_QUEUES; i++) {
        int16_t head = queue_head((int16_t)i);
        int16_t tail = queue_tail((int16_t)i);

        queue_tab[head].next = tail;
        queue_tab[head].prev = QUEUE_EMPTY;
        queue_tab[head].key = 0x7FFFFFFF; /* Max int */

        queue_tab[tail].next = QUEUE_EMPTY;
        queue_tab[tail].prev = head;
        queue_tab[tail].key = -1;         /* Min sentinel */
    }
}

bool_t queue_is_empty(int16_t qid) {
    uint32_t flags = irq_save();
    int16_t head = queue_head(qid);
    int16_t tail = queue_tail(qid);
    bool_t empty = (queue_tab[head].next == tail) ? TRUE : FALSE;
    irq_restore(flags);
    return empty;
}

int32_t queue_first_key(int16_t qid) {
    uint32_t flags = irq_save();
    int16_t head = queue_head(qid);
    int16_t first = queue_tab[head].next;
    int32_t key;
    if (first == queue_tail(qid)) {
        irq_restore(flags);
        return -1;
    }
    key = queue_tab[first].key;
    irq_restore(flags);
    return key;
}

int16_t queue_first_id(int16_t qid) {
    uint32_t flags = irq_save();
    int16_t head = queue_head(qid);
    int16_t first = queue_tab[head].next;
    if (first == queue_tail(qid)) {
        irq_restore(flags);
        return QUEUE_EMPTY;
    }
    irq_restore(flags);
    return first;
}

/* Insert pid in descending key order; FIFO among equal keys (Round-Robin) */
int queue_insert(int16_t pid, int16_t qid, int32_t key) {
    uint32_t flags;
    int16_t curr;
    int16_t prev;
    int16_t tail;

    if (pid < 0 || pid >= MAX_PROCS) {
        return SYSERR;
    }

    flags = irq_save();

    /* Prevent duplicate insertion into any queue */
    if (queue_tab[pid].next != QUEUE_EMPTY || queue_tab[pid].prev != QUEUE_EMPTY) {
        irq_restore(flags);
        return SYSERR;
    }

    tail = queue_tail(qid);
    curr = queue_tab[queue_head(qid)].next;

    while (curr != tail && queue_tab[curr].key >= key) {
        curr = queue_tab[curr].next;
    }

    prev = queue_tab[curr].prev;
    queue_tab[pid].next = curr;
    queue_tab[pid].prev = prev;
    queue_tab[pid].key = key;

    queue_tab[prev].next = pid;
    queue_tab[curr].prev = pid;

    irq_restore(flags);
    return OK;
}

int16_t queue_dequeue(int16_t qid) {
    uint32_t flags = irq_save();
    int16_t head = queue_head(qid);
    int16_t pid = queue_tab[head].next;
    int16_t res;

    if (pid == queue_tail(qid)) {
        irq_restore(flags);
        return QUEUE_EMPTY;
    }

    res = queue_remove(pid);
    irq_restore(flags);
    return res;
}

int16_t queue_remove(int16_t pid) {
    uint32_t flags;
    int16_t next;
    int16_t prev;

    if (pid < 0 || pid >= MAX_PROCS) {
        return QUEUE_EMPTY;
    }

    flags = irq_save();
    if (queue_tab[pid].next == QUEUE_EMPTY || queue_tab[pid].prev == QUEUE_EMPTY) {
        irq_restore(flags);
        return QUEUE_EMPTY;
    }

    next = queue_tab[pid].next;
    prev = queue_tab[pid].prev;

    queue_tab[prev].next = next;
    queue_tab[next].prev = prev;

    queue_tab[pid].next = QUEUE_EMPTY;
    queue_tab[pid].prev = QUEUE_EMPTY;

    irq_restore(flags);
    return pid;
}

/* Insert pid into a relative-key delta list (Topic 14: RTC Management) */
int queue_insert_delta(int16_t pid, int16_t qid, int32_t delay_ticks) {
    uint32_t flags;
    int16_t curr;
    int16_t prev;
    int16_t tail;

    if (pid < 0 || pid >= MAX_PROCS || delay_ticks < 0) {
        return SYSERR;
    }

    flags = irq_save();
    if (queue_tab[pid].next != QUEUE_EMPTY || queue_tab[pid].prev != QUEUE_EMPTY) {
        irq_restore(flags);
        return SYSERR;
    }

    tail = queue_tail(qid);
    curr = queue_tab[queue_head(qid)].next;

    while (curr != tail && queue_tab[curr].key <= delay_ticks) {
        delay_ticks -= queue_tab[curr].key;
        curr = queue_tab[curr].next;
    }

    prev = queue_tab[curr].prev;
    queue_tab[pid].next = curr;
    queue_tab[pid].prev = prev;
    queue_tab[pid].key = delay_ticks;

    queue_tab[prev].next = pid;
    queue_tab[curr].prev = pid;

    if (curr != tail) {
        queue_tab[curr].key -= delay_ticks;
    }

    irq_restore(flags);
    return OK;
}

/* Remove pid from delta list while preserving remaining delays of successors */
int16_t queue_remove_delta(int16_t pid, int16_t qid) {
    uint32_t flags;
    int16_t next;

    if (pid < 0 || pid >= MAX_PROCS) {
        return QUEUE_EMPTY;
    }

    flags = irq_save();
    if (queue_tab[pid].next == QUEUE_EMPTY || queue_tab[pid].prev == QUEUE_EMPTY) {
        irq_restore(flags);
        return QUEUE_EMPTY;
    }

    next = queue_tab[pid].next;
    if (next != queue_tail(qid)) {
        queue_tab[next].key += queue_tab[pid].key;
    }
    queue_remove(pid);

    irq_restore(flags);
    return pid;
}
