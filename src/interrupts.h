/* interrupts.h - GDT, IDT, 8259 PIC, PIT Timer, and Interrupt-Safety Helpers */
#ifndef INTERRUPTS_H
#define INTERRUPTS_H

#include "types.h"

#define KERNEL_CS 0x08U
#define KERNEL_DS 0x10U

#define IDT_ENTRIES         256
#define IDT_FLAG_INT_GATE   0x8EU   /* Present, Ring 0, 32-bit interrupt gate (clears IF) */

#define PIC1_VECTOR_OFFSET  0x20U
#define PIC2_VECTOR_OFFSET  0x28U
#define IRQ0_VECTOR         0x20U

#define PIT_INPUT_FREQUENCY 1193182U
#define PIT_FREQUENCY       100U

/* Saved register frame passed from assembly dispatcher to C handler */
typedef struct int_frame {
    uint32_t gs, fs, es, ds;
    uint32_t edi, esi, ebp, esp_dummy, ebx, edx, ecx, eax;
    uint32_t int_no, err_code;
    uint32_t eip, cs, eflags;
} __attribute__((packed)) int_frame_t;

/* Save current EFLAGS and disable maskable interrupts (disable/restore pattern) */
static inline uint32_t irq_save(void) {
    uint32_t flags;
    __asm__ volatile (
        "pushfl\n\t"
        "popl %0\n\t"
        "cli"
        : "=r"(flags)
        :
        : "memory"
    );
    return flags;
}

/* Restore previously saved EFLAGS (only re-enables IF if it was previously set) */
static inline void irq_restore(uint32_t flags) {
    __asm__ volatile (
        "pushl %0\n\t"
        "popfl"
        :
        : "r"(flags)
        : "memory", "cc"
    );
}

/* Enable maskable interrupts once at end of kernel initialization */
static inline void irq_enable_init(void) {
    __asm__ volatile ("sti" : : : "memory");
}

void gdt_init(void);
void idt_init(void);
void idt_set_gate(uint8_t vec, uint32_t handler, uint16_t sel, uint8_t flags);
void exception_handler(int_frame_t* frame);

void pic_init(void);
void pic_send_eoi(uint8_t irq);

void pit_init(uint32_t frequency);
void timer_isr(void);
uint32_t get_timer_ticks(void);

extern volatile uint32_t timer_ticks;

#endif
