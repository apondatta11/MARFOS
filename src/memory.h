/* memory.h - Kernel Memory Manager (Heap and Stack Allocation) */
#ifndef MEMORY_H
#define MEMORY_H

#include "types.h"

/* 4 MB managed memory pool starting after __kernel_end */
#define MEM_POOL_SIZE   (4 * 1024 * 1024)
#define MEM_ALIGN       8

/* Statistics structure for memory inspection */
typedef struct mem_info {
    uint32_t total_bytes;
    uint32_t free_bytes;
    uint32_t heap_used_bytes;
    uint32_t stack_used_bytes;
    uint32_t free_block_count;
    uint32_t alloc_count;
    uint32_t free_count;
    uint32_t coalesce_count;
} mem_info_t;

void mem_init(void);

/* Heap allocation and deallocation (Best-Fit + Coalescing) */
void* heap_alloc(uint32_t size);
int   heap_free(void* ptr);

/* Stack allocation and deallocation */
void* stack_alloc(uint32_t size);
int   stack_free(void* stack_base);

/* Memory statistics and debugging */
void mem_get_info(mem_info_t* info);
void mem_print_stats(void);

#endif
