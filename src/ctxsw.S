/* ctxsw.S - Low-level x86 Context Switch (32-bit) */
.section .text
.globl switch_context

/*
 * void switch_context(uint32_t** old_sp, uint32_t** new_sp)
 *
 * Stack on entry:
 *   8(%esp) -> new_sp
 *   4(%esp) -> old_sp
 *   0(%esp) -> return address
 */
switch_context:
    pushl %ebp
    movl  %esp, %ebp
    pushfl                  /* Save EFLAGS */
    pushal                  /* Save EAX, ECX, EDX, EBX, ESP, EBP, ESI, EDI */

    /* Save current ESP into *old_sp */
    movl  8(%ebp), %eax
    movl  %esp, (%eax)

    /* Load new ESP from *new_sp */
    movl  12(%ebp), %eax
    movl  (%eax), %esp

    /* Restore registers and return to new process */
    popal
    movl  4(%esp), %ebp     /* Restore EBP from saved frame */
    popfl                   /* Restore EFLAGS */
    addl  $4, %esp          /* Skip saved EBP slot */
    ret
