/* interrupts_asm.S - GDT/IDT loading and low-level interrupt dispatchers */
.section .text

.globl gdt_flush
.globl idt_load

/* void gdt_flush(uint32_t gdtr_ptr) */
gdt_flush:
    movl 4(%esp), %eax
    lgdt (%eax)
    ljmp $0x08, $.gdt_reload_cs
.gdt_reload_cs:
    movw $0x10, %ax
    movw %ax, %ds
    movw %ax, %es
    movw %ax, %fs
    movw %ax, %gs
    movw %ax, %ss
    ret

/* void idt_load(uint32_t idtr_ptr) */
idt_load:
    movl 4(%esp), %eax
    lidt (%eax)
    ret

/* Exception stub macros: uniform stack layout (err_code then int_no) */
.macro ISR_NOERR vec
.globl isr\vec
isr\vec:
    pushl $0
    pushl $\vec
    jmp isr_common_stub
.endm

.macro ISR_ERR vec
.globl isr\vec
isr\vec:
    pushl $\vec
    jmp isr_common_stub
.endm

ISR_NOERR 0
ISR_NOERR 1
ISR_NOERR 2
ISR_NOERR 3
ISR_NOERR 4
ISR_NOERR 5
ISR_NOERR 6
ISR_NOERR 7
ISR_ERR   8
ISR_NOERR 9
ISR_ERR   10
ISR_ERR   11
ISR_ERR   12
ISR_ERR   13
ISR_ERR   14
ISR_NOERR 15
ISR_NOERR 16
ISR_ERR   17
ISR_NOERR 18
ISR_NOERR 19
ISR_NOERR 20
ISR_ERR   21
ISR_NOERR 22
ISR_NOERR 23
ISR_NOERR 24
ISR_NOERR 25
ISR_NOERR 26
ISR_NOERR 27
ISR_NOERR 28
ISR_NOERR 29
ISR_ERR   30
ISR_NOERR 31

.extern exception_handler

/* Common assembly dispatcher for CPU exceptions 0-31 */
isr_common_stub:
    pushal
    pushl %ds
    pushl %es
    pushl %fs
    pushl %gs

    movw $0x10, %ax
    movw %ax, %ds
    movw %ax, %es
    movw %ax, %fs
    movw %ax, %gs

    cld
    movl %esp, %ebx
    subl $4, %esp
    andl $-16, %esp
    movl %ebx, (%esp)
    call exception_handler
    movl %ebx, %esp

    popl %gs
    popl %fs
    popl %es
    popl %ds
    popal
    addl $8, %esp
    iret

.globl irq0_stub
.globl irq_spurious_stub
.extern timer_isr

/* Low-level IRQ0 (PIT timer) assembly dispatcher */
irq0_stub:
    pushal
    pushl %ds
    pushl %es
    pushl %fs
    pushl %gs

    movw $0x10, %ax
    movw %ax, %ds
    movw %ax, %es
    movw %ax, %fs
    movw %ax, %gs

    cld
    movl %esp, %ebx
    andl $-16, %esp
    call timer_isr
    movl %ebx, %esp

    popl %gs
    popl %fs
    popl %es
    popl %ds
    popal
    iret

/* Safe no-op return for masked/spurious PIC vectors */
irq_spurious_stub:
    iret
