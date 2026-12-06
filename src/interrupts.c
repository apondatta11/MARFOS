/* interrupts.c - GDT, IDT, and Exception Handlers */
#include "interrupts.h"
#include "io.h"
#include "serial.h"
#include "string.h"
#include "process.h"
#include "scheduler.h"

/* --- Minimal Flat 32-bit GDT --- */

typedef struct gdt_entry {
    uint16_t limit_low;
    uint16_t base_low;
    uint8_t  base_mid;
    uint8_t  access;
    uint8_t  granularity;
    uint8_t  base_high;
} __attribute__((packed)) gdt_entry_t;

typedef struct gdt_ptr {
    uint16_t limit;
    uint32_t base;
} __attribute__((packed)) gdt_ptr_t;

static gdt_entry_t gdt[3];
static gdt_ptr_t   gdtr;

extern void gdt_flush(uint32_t gdtr_ptr);

static void gdt_set_gate(int idx, uint32_t base, uint32_t limit, uint8_t access, uint8_t gran) {
    gdt[idx].base_low    = (uint16_t)(base & 0xFFFFU);
    gdt[idx].base_mid    = (uint8_t)((base >> 16) & 0xFFU);
    gdt[idx].base_high   = (uint8_t)((base >> 24) & 0xFFU);
    gdt[idx].limit_low   = (uint16_t)(limit & 0xFFFFU);
    gdt[idx].granularity = (uint8_t)(((limit >> 16) & 0x0FU) | (gran & 0xF0U));
    gdt[idx].access      = access;
}

void gdt_init(void) {
    gdtr.limit = (uint16_t)(sizeof(gdt) - 1U);
    gdtr.base  = (uint32_t)&gdt;

    gdt_set_gate(0, 0, 0, 0, 0);                 /* 0x00: Null descriptor */
    gdt_set_gate(1, 0, 0xFFFFFFFFU, 0x9AU, 0xCFU); /* 0x08: Kernel code */
    gdt_set_gate(2, 0, 0xFFFFFFFFU, 0x92U, 0xCFU); /* 0x10: Kernel data */

    gdt_flush((uint32_t)&gdtr);
}

/* --- 32-bit Interrupt Descriptor Table (IDT) --- */

typedef struct idt_entry {
    uint16_t offset_low;
    uint16_t selector;
    uint8_t  zero;
    uint8_t  type_attr;
    uint16_t offset_high;
} __attribute__((packed)) idt_entry_t;

typedef struct idt_ptr {
    uint16_t limit;
    uint32_t base;
} __attribute__((packed)) idt_ptr_t;

static idt_entry_t idt[IDT_ENTRIES];
static idt_ptr_t   idtr;

extern void idt_load(uint32_t idtr_ptr);
extern void irq0_stub(void);
extern void irq_spurious_stub(void);

volatile uint32_t timer_ticks = 0;

extern void isr0(void);  extern void isr1(void);  extern void isr2(void);  extern void isr3(void);
extern void isr4(void);  extern void isr5(void);  extern void isr6(void);  extern void isr7(void);
extern void isr8(void);  extern void isr9(void);  extern void isr10(void); extern void isr11(void);
extern void isr12(void); extern void isr13(void); extern void isr14(void); extern void isr15(void);
extern void isr16(void); extern void isr17(void); extern void isr18(void); extern void isr19(void);
extern void isr20(void); extern void isr21(void); extern void isr22(void); extern void isr23(void);
extern void isr24(void); extern void isr25(void); extern void isr26(void); extern void isr27(void);
extern void isr28(void); extern void isr29(void); extern void isr30(void); extern void isr31(void);

static void (*const exception_stubs[32])(void) = {
    isr0,  isr1,  isr2,  isr3,  isr4,  isr5,  isr6,  isr7,
    isr8,  isr9,  isr10, isr11, isr12, isr13, isr14, isr15,
    isr16, isr17, isr18, isr19, isr20, isr21, isr22, isr23,
    isr24, isr25, isr26, isr27, isr28, isr29, isr30, isr31
};

static const char* const exception_names[32] = {
    "Divide Error (#DE)",
    "Debug (#DB)",
    "NMI Interrupt",
    "Breakpoint (#BP)",
    "Overflow (#OF)",
    "BOUND Range Exceeded (#BR)",
    "Invalid Opcode (#UD)",
    "Device Not Available (#NM)",
    "Double Fault (#DF)",
    "Coprocessor Segment Overrun",
    "Invalid TSS (#TS)",
    "Segment Not Present (#NP)",
    "Stack-Segment Fault (#SS)",
    "General Protection (#GP)",
    "Page Fault (#PF)",
    "Reserved",
    "x87 FPU Error (#MF)",
    "Alignment Check (#AC)",
    "Machine Check (#MC)",
    "SIMD Floating-Point (#XM)",
    "Virtualization (#VE)",
    "Control Protection (#CP)",
    "Reserved", "Reserved", "Reserved", "Reserved",
    "Reserved", "Reserved", "Reserved", "Reserved",
    "Security Exception (#SX)",
    "Reserved"
};

void idt_set_gate(uint8_t vec, uint32_t handler, uint16_t sel, uint8_t flags) {
    idt[vec].offset_low  = (uint16_t)(handler & 0xFFFFU);
    idt[vec].selector    = sel;
    idt[vec].zero        = 0;
    idt[vec].type_attr   = flags;
    idt[vec].offset_high = (uint16_t)((handler >> 16) & 0xFFFFU);
}

void idt_init(void) {
    int i;
    memset(idt, 0, sizeof(idt));

    idtr.limit = (uint16_t)(sizeof(idt) - 1U);
    idtr.base  = (uint32_t)&idt;

    for (i = 0; i < 32; i++) {
        idt_set_gate((uint8_t)i, (uint32_t)exception_stubs[i], KERNEL_CS, IDT_FLAG_INT_GATE);
    }
    for (i = 32; i < 48; i++) {
        idt_set_gate((uint8_t)i, (uint32_t)irq_spurious_stub, KERNEL_CS, IDT_FLAG_INT_GATE);
    }
    idt_set_gate(IRQ0_VECTOR, (uint32_t)irq0_stub, KERNEL_CS, IDT_FLAG_INT_GATE);

    idt_load((uint32_t)&idtr);
}

void exception_handler(int_frame_t* frame) {
    const char* name = (frame->int_no < 32U) ? exception_names[frame->int_no] : "Unknown";

    serial_puts("\n[EXCEPTION] Vector ");
    serial_put_uint(frame->int_no);
    serial_puts(" (");
    serial_puts(name);
    serial_puts(") err=");
    serial_put_hex(frame->err_code);
    serial_puts(" EIP=");
    serial_put_hex(frame->eip);
    serial_puts(" CS=");
    serial_put_hex(frame->cs);
    serial_puts(" EFLAGS=");
    serial_put_hex(frame->eflags);
    serial_puts("\n");

    /* Allow software breakpoint (#BP) to return cleanly via iret for testing */
    if (frame->int_no == 3U) {
        return;
    }

    serial_puts("[KERNEL PANIC] Unrecoverable CPU exception. Halting.\n");
    for (;;) {
        __asm__ volatile ("cli; hlt");
    }
}

/* --- 8259 Programmable Interrupt Controller (PIC) --- */

#define PIC1_CMD   0x20U
#define PIC1_DATA  0x21U
#define PIC2_CMD   0xA0U
#define PIC2_DATA  0xA1U
#define PIC_EOI    0x20U

#define ICW1_ICW4  0x01U
#define ICW1_INIT  0x10U
#define ICW4_8086  0x01U

void pic_init(void) {
    /* ICW1: start initialization sequence in cascade mode */
    outb(PIC1_CMD, ICW1_INIT | ICW1_ICW4);
    io_wait();
    outb(PIC2_CMD, ICW1_INIT | ICW1_ICW4);
    io_wait();

    /* ICW2: remap Master to 0x20-0x27, Slave to 0x28-0x2F */
    outb(PIC1_DATA, PIC1_VECTOR_OFFSET);
    io_wait();
    outb(PIC2_DATA, PIC2_VECTOR_OFFSET);
    io_wait();

    /* ICW3: Master has Slave on IRQ2 (bit 2), Slave cascade identity is 2 */
    outb(PIC1_DATA, 0x04U);
    io_wait();
    outb(PIC2_DATA, 0x02U);
    io_wait();

    /* ICW4: 8086 mode */
    outb(PIC1_DATA, ICW4_8086);
    io_wait();
    outb(PIC2_DATA, ICW4_8086);
    io_wait();

    /* Mask all IRQs except IRQ0 (timer) on Master; mask all IRQs on Slave */
    outb(PIC1_DATA, 0xFEU);
    outb(PIC2_DATA, 0xFFU);
}

void pic_send_eoi(uint8_t irq) {
    if (irq >= 8U) {
        outb(PIC2_CMD, PIC_EOI);
    }
    outb(PIC1_CMD, PIC_EOI);
}

/* --- 8253/8254 Programmable Interval Timer (PIT Channel 0) --- */

#define PIT_CH0_DATA 0x40U
#define PIT_CMD      0x43U
#define PIT_CMD_MODE 0x36U  /* Channel 0, lobyte/hibyte, Mode 3 (square wave) */

void pit_init(uint32_t frequency) {
    uint32_t divisor;

    if (frequency == 0U) {
        frequency = PIT_FREQUENCY;
    }
    divisor = PIT_INPUT_FREQUENCY / frequency;
    if (divisor < 1U) {
        divisor = 1U;
    } else if (divisor > 65535U) {
        divisor = 65535U;
    }

    timer_ticks = 0;
    outb(PIT_CMD, PIT_CMD_MODE);
    outb(PIT_CH0_DATA, (uint8_t)(divisor & 0xFFU));
    outb(PIT_CH0_DATA, (uint8_t)((divisor >> 8) & 0xFFU));
}

void timer_isr(void) {
    timer_ticks++;
    /* Acknowledge IRQ0 before sleep_tick()/schedule() may context-switch away */
    pic_send_eoi(0U);
    sleep_tick();
    sched_tick();
}

uint32_t get_timer_ticks(void) {
    uint32_t flags = irq_save();
    uint32_t t = timer_ticks;
    irq_restore(flags);
    return t;
}
