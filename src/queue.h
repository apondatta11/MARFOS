/* queue.h - Priority Queue and List Management (XINU-style) */
#ifndef QUEUE_H
#define QUEUE_H

#include "types.h"

#define MAX_PROCS     16
#define QUEUE_EMPTY   (-1)

/* Queue IDs: head/tail pairs stored at the end of queue_tab */
#define READY_QUEUE   0
#define SLEEP_QUEUE   1
#define NUM_QUEUES    2

#define NQENT         (MAX_PROCS + (NUM_QUEUES * 2))

typedef struct queue_node {
    int32_t key;    /* Priority key */
    int16_t next;   /* Index of next node */
    int16_t prev;   /* Index of previous node */
} queue_node_t;

extern queue_node_t queue_tab[];

void    queue_init(void);
int16_t queue_head(int16_t qid);
int16_t queue_tail(int16_t qid);
bool_t  queue_is_empty(int16_t qid);
int32_t queue_first_key(int16_t qid);
int16_t queue_first_id(int16_t qid);
int     queue_insert(int16_t pid, int16_t qid, int32_t key);
int     queue_insert_delta(int16_t pid, int16_t qid, int32_t delay_ticks);
int16_t queue_dequeue(int16_t qid);
int16_t queue_remove(int16_t pid);
int16_t queue_remove_delta(int16_t pid, int16_t qid);

#endif
