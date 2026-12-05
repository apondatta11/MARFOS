/* queue.c - Priority-Ordered Doubly-Linked Queue Implementation */
#include "queue.h"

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
    int16_t head = queue_head(qid);
    int16_t tail = queue_tail(qid);
    return (queue_tab[head].next == tail) ? TRUE : FALSE;
}

int32_t queue_first_key(int16_t qid) {
    int16_t head = queue_head(qid);
    int16_t first = queue_tab[head].next;
    if (first == queue_tail(qid)) {
        return -1;
    }
    return queue_tab[first].key;
}

int16_t queue_first_id(int16_t qid) {
    int16_t head = queue_head(qid);
    int16_t first = queue_tab[head].next;
    if (first == queue_tail(qid)) {
        return QUEUE_EMPTY;
    }
    return first;
}

/* Insert pid in descending key order; FIFO among equal keys (Round-Robin) */
int queue_insert(int16_t pid, int16_t qid, int32_t key) {
    int16_t curr;
    int16_t prev;
    int16_t tail;

    if (pid < 0 || pid >= MAX_PROCS) {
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

    return OK;
}

int16_t queue_dequeue(int16_t qid) {
    int16_t head = queue_head(qid);
    int16_t pid = queue_tab[head].next;

    if (pid == queue_tail(qid)) {
        return QUEUE_EMPTY;
    }

    return queue_remove(pid);
}

int16_t queue_remove(int16_t pid) {
    int16_t next;
    int16_t prev;

    if (pid < 0 || pid >= MAX_PROCS) {
        return QUEUE_EMPTY;
    }
    if (queue_tab[pid].next == QUEUE_EMPTY || queue_tab[pid].prev == QUEUE_EMPTY) {
        return QUEUE_EMPTY;
    }

    next = queue_tab[pid].next;
    prev = queue_tab[pid].prev;

    queue_tab[prev].next = next;
    queue_tab[next].prev = prev;

    queue_tab[pid].next = QUEUE_EMPTY;
    queue_tab[pid].prev = QUEUE_EMPTY;

    return pid;
}
