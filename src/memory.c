/* memory.c - Best-Fit Memory Manager with Block Splitting and Coalescing */
#include "memory.h"
#include "serial.h"
#include "interrupts.h"

/* Provided by link.ld at the end of the kernel image */
extern uint32_t __kernel_end;

#define BLOCK_ALLOC_MAGIC  0xABCD1234U
#define BLOCK_STACK_MAGIC  0x57AC1234U

/* Header placed at the start of every free or allocated block */
typedef struct mem_block {
    uint32_t size;              /* Total block size including this header */
    struct mem_block* next;     /* Next free block (or magic tag when allocated) */
} mem_block_t;

#define HEADER_SIZE  ((uint32_t)sizeof(mem_block_t))
#define MIN_SPLIT    (HEADER_SIZE + 16)

static mem_block_t* free_list = NULL;
static uint32_t pool_start = 0;
static uint32_t pool_end = 0;
static mem_info_t stats;

static uint32_t align_up(uint32_t val, uint32_t align) {
    return (val + align - 1) & ~(align - 1);
}

void mem_init(void) {
    pool_start = align_up((uint32_t)&__kernel_end, 16);
    pool_end = pool_start + MEM_POOL_SIZE;

    free_list = (mem_block_t*)pool_start;
    free_list->size = MEM_POOL_SIZE;
    free_list->next = NULL;

    stats.total_bytes = MEM_POOL_SIZE;
    stats.free_bytes = MEM_POOL_SIZE;
    stats.heap_used_bytes = 0;
    stats.stack_used_bytes = 0;
    stats.free_block_count = 1;
    stats.alloc_count = 0;
    stats.free_count = 0;
    stats.coalesce_count = 0;
}

/* Internal Best-Fit allocator used by both heap_alloc and stack_alloc */
static void* alloc_block(uint32_t size, uint32_t magic_tag) {
    uint32_t needed;
    mem_block_t* curr;
    mem_block_t* prev;
    mem_block_t* best = NULL;
    mem_block_t* best_prev = NULL;

    if (size == 0) {
        return NULL;
    }

    needed = align_up(size, MEM_ALIGN) + HEADER_SIZE;

    /* Best-Fit search: find the smallest free block >= needed */
    prev = NULL;
    curr = free_list;
    while (curr != NULL) {
        if (curr->size >= needed) {
            if (best == NULL || curr->size < best->size) {
                best = curr;
                best_prev = prev;
                if (best->size == needed) {
                    break; /* Exact fit */
                }
            }
        }
        prev = curr;
        curr = curr->next;
    }

    if (best == NULL) {
        return NULL; /* Out of memory */
    }

    /* Split block if leftover is large enough to form a new free block */
    if (best->size >= needed + MIN_SPLIT) {
        mem_block_t* remainder = (mem_block_t*)((uint8_t*)best + needed);
        remainder->size = best->size - needed;
        remainder->next = best->next;

        if (best_prev == NULL) {
            free_list = remainder;
        } else {
            best_prev->next = remainder;
        }
        best->size = needed;
    } else {
        /* Use the whole block */
        if (best_prev == NULL) {
            free_list = best->next;
        } else {
            best_prev->next = best->next;
        }
        stats.free_block_count--;
    }

    best->next = (mem_block_t*)magic_tag;
    stats.free_bytes -= best->size;
    stats.alloc_count++;

    if (magic_tag == BLOCK_STACK_MAGIC) {
        stats.stack_used_bytes += best->size;
    } else {
        stats.heap_used_bytes += best->size;
    }

    return (void*)((uint8_t*)best + HEADER_SIZE);
}

/* Internal deallocator with address-ordered insertion and coalescing */
static int free_block(void* ptr, uint32_t expected_magic) {
    mem_block_t* blk;
    mem_block_t* curr;
    mem_block_t* prev;

    if (ptr == NULL) {
        return SYSERR;
    }

    blk = (mem_block_t*)((uint8_t*)ptr - HEADER_SIZE);

    if ((uint32_t)blk < pool_start || (uint32_t)blk >= pool_end) {
        return SYSERR;
    }
    if ((uint32_t)blk->next != expected_magic) {
        return SYSERR;
    }

    if (expected_magic == BLOCK_STACK_MAGIC) {
        stats.stack_used_bytes -= blk->size;
    } else {
        stats.heap_used_bytes -= blk->size;
    }
    stats.free_bytes += blk->size;
    stats.free_count++;

    /* Insert into address-ordered free list */
    prev = NULL;
    curr = free_list;
    while (curr != NULL && curr < blk) {
        prev = curr;
        curr = curr->next;
    }

    blk->next = curr;
    if (prev == NULL) {
        free_list = blk;
    } else {
        prev->next = blk;
    }
    stats.free_block_count++;

    /* Coalesce with next block if adjacent */
    if (curr != NULL && ((uint8_t*)blk + blk->size == (uint8_t*)curr)) {
        blk->size += curr->size;
        blk->next = curr->next;
        stats.free_block_count--;
        stats.coalesce_count++;
    }

    /* Coalesce with previous block if adjacent */
    if (prev != NULL && ((uint8_t*)prev + prev->size == (uint8_t*)blk)) {
        prev->size += blk->size;
        prev->next = blk->next;
        stats.free_block_count--;
        stats.coalesce_count++;
    }

    return OK;
}

void* heap_alloc(uint32_t size) {
    uint32_t flags = irq_save();
    void* ptr = alloc_block(size, BLOCK_ALLOC_MAGIC);
    irq_restore(flags);
    return ptr;
}

int heap_free(void* ptr) {
    uint32_t flags = irq_save();
    int res = free_block(ptr, BLOCK_ALLOC_MAGIC);
    irq_restore(flags);
    return res;
}

void* stack_alloc(uint32_t size) {
    uint32_t flags = irq_save();
    void* ptr = alloc_block(size, BLOCK_STACK_MAGIC);
    irq_restore(flags);
    return ptr;
}

int stack_free(void* stack_base) {
    uint32_t flags = irq_save();
    int res = free_block(stack_base, BLOCK_STACK_MAGIC);
    irq_restore(flags);
    return res;
}

void mem_get_info(mem_info_t* info) {
    if (info != NULL) {
        uint32_t flags = irq_save();
        *info = stats;
        irq_restore(flags);
    }
}

void mem_print_stats(void) {
    mem_block_t* curr = free_list;
    int idx = 0;

    serial_puts("\nMemory Manager Stats \n");
    serial_puts("Pool Range   : ");
    serial_put_hex(pool_start);
    serial_puts(" - ");
    serial_put_hex(pool_end);
    serial_puts("\n");

    serial_puts("Total Pool   : ");
    serial_put_uint(stats.total_bytes);
    serial_puts(" bytes\n");

    serial_puts("Free Memory  : ");
    serial_put_uint(stats.free_bytes);
    serial_puts(" bytes\n");

    serial_puts("Heap Used    : ");
    serial_put_uint(stats.heap_used_bytes);
    serial_puts(" bytes\n");

    serial_puts("Stack Used   : ");
    serial_put_uint(stats.stack_used_bytes);
    serial_puts(" bytes\n");

    serial_puts("Allocs/Frees : ");
    serial_put_uint(stats.alloc_count);
    serial_puts(" / ");
    serial_put_uint(stats.free_count);
    serial_puts(" (Coalesced: ");
    serial_put_uint(stats.coalesce_count);
    serial_puts(")\n");

    serial_puts("Free Blocks  : ");
    serial_put_uint(stats.free_block_count);
    serial_puts("\n");

    while (curr != NULL) {
        serial_puts("Block ");
        serial_put_int(idx++);
        serial_puts(": addr=");
        serial_put_hex((uint32_t)curr);
        serial_puts(" size=");
        serial_put_uint(curr->size);
        serial_puts(" bytes\n");
        curr = curr->next;
    }
    serial_puts("\n");
}
