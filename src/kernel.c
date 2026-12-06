/* kernel.c - Main Kernel, Null Process, Interactive Shell, and OS Demos */
#include "types.h"
#include "serial.h"
#include "string.h"
#include "memory.h"
#include "queue.h"
#include "process.h"
#include "scheduler.h"
#include "interrupts.h"

#define MAX_INPUT         128
#define WORKER_WORK_ITERS 8000000U
#define HOG_WORK_ITERS    120000000U

/* Safe multi-part line printing without disabling interrupts */
static void demo_print_step(const char* label, int step) {
    int32_t pid = get_pid();
    sched_defer(DEFER_START);
    serial_puts(" ");
    serial_puts(label);
    serial_puts(" - PID ");
    serial_put_int(pid);
    serial_puts(" - prio ");
    serial_put_int(get_proc_prio(pid));
    serial_puts(" - step ");
    serial_put_int(step);
    serial_puts("\n");
    sched_defer(DEFER_STOP);
}

static void cpu_busy_work(uint32_t iters) {
    volatile uint32_t acc = 0;
    uint32_t k;
    for (k = 0; k < iters; k++) {
        acc += (k & 0xFFU);
    }
    (void)acc;
}

/* --- Demo Process Functions (No manual sched_tick/yield: pure hardware preemption) --- */

static void demo_worker_a(void) {
    int i;
    for (i = 1; i <= 4; i++) {
        cpu_busy_work(WORKER_WORK_ITERS);
        demo_print_step("worker_A", i);
    }
    sched_defer(DEFER_START);
    serial_puts(" worker_A finished.\n");
    sched_defer(DEFER_STOP);
}

static void demo_worker_b(void) {
    int i;
    for (i = 1; i <= 4; i++) {
        cpu_busy_work(WORKER_WORK_ITERS);
        demo_print_step("worker_B", i);
    }
    sched_defer(DEFER_START);
    serial_puts(" worker_B finished.\n");
    sched_defer(DEFER_STOP);
}

static void demo_worker_c(void) {
    int i;
    for (i = 1; i <= 3; i++) {
        cpu_busy_work(WORKER_WORK_ITERS);
        demo_print_step("worker_C", i);
    }
    sched_defer(DEFER_START);
    serial_puts(" worker_C finished.\n");
    sched_defer(DEFER_STOP);
}

static void demo_hog_proc(void) {
    int i;
    for (i = 1; i <= 10; i++) {
        cpu_busy_work(HOG_WORK_ITERS);
        demo_print_step("high_proc", i);
    }
    sched_defer(DEFER_START);
    serial_puts(" high_proc finished.\n");
    sched_defer(DEFER_STOP);
}

static void demo_low_proc(void) {
    int i;
    for (i = 1; i <= 3; i++) {
        cpu_busy_work(WORKER_WORK_ITERS);
        demo_print_step("low_proc", i);
    }
    sched_defer(DEFER_START);
    serial_puts(" low_proc finished.\n");
    sched_defer(DEFER_STOP);
}

static int32_t ipc_receiver_pid = -1;

static void demo_ipc_receiver(void) {
    uint32_t m;
    serial_puts(" receiver - PID ");
    serial_put_int(get_pid());
    serial_puts(" - waiting for message (entering STATE_WAITING)...\n");
    m = recv_msg();
    serial_puts(" receiver - PID ");
    serial_put_int(get_pid());
    serial_puts(" - woke up! Received message: ");
    serial_put_uint(m);
    serial_puts("\n");
}

static void demo_ipc_sender(void) {
    uint32_t payload = 2026;
    serial_puts(" sender - PID ");
    serial_put_int(get_pid());
    serial_puts(" - sending message ");
    serial_put_uint(payload);
    serial_puts(" to PID ");
    serial_put_int(ipc_receiver_pid);
    serial_puts("...\n");
    send_msg(ipc_receiver_pid, payload);
    serial_puts(" sender - PID ");
    serial_put_int(get_pid());
    serial_puts(" - message sent.\n");
}

/* --- Demo Runners --- */

static void run_demo_mem(void) {
    void* p1;
    void* p2;
    void* p3;
    void* s1;

    serial_puts("\nDemo: Memory Manager (Heap, Stack, Splitting, Coalescing) \n");
    p1 = heap_alloc(128);
    p2 = heap_alloc(256);
    p3 = heap_alloc(512);
    s1 = stack_alloc(4096);

    serial_puts("Allocated p1(128B)="); serial_put_hex((uint32_t)p1);
    serial_puts(", p2(256B)="); serial_put_hex((uint32_t)p2);
    serial_puts(", p3(512B)="); serial_put_hex((uint32_t)p3);
    serial_puts(", s1(4KB)="); serial_put_hex((uint32_t)s1);
    serial_puts("\n");
    mem_print_stats();

    serial_puts("Freeing p1 and p3 (non-adjacent)\n");
    heap_free(p1);
    heap_free(p3);
    mem_print_stats();

    serial_puts("Freeing p2 (adjacent to both p1 and p3 -> triggers coalescing)\n");
    heap_free(p2);
    stack_free(s1);
    mem_print_stats();
}

static void run_demo_sched(void) {
    int32_t pid_a, pid_b, pid_c;

    serial_puts("\nDemo: Priority + Round-Robin Scheduler \n");
    serial_puts("Quantum = ");
    serial_put_uint(get_quantum());
    serial_puts(" ticks\n");

    sched_defer(DEFER_START);
    pid_a = create_proc(demo_worker_a, DEFAULT_STK_SZ, 10, "worker_A");
    pid_b = create_proc(demo_worker_b, DEFAULT_STK_SZ, 10, "worker_B");
    pid_c = create_proc(demo_worker_c, DEFAULT_STK_SZ, 5,  "worker_C");

    make_ready(pid_a, FALSE);
    make_ready(pid_b, FALSE);
    make_ready(pid_c, FALSE);
    sched_defer(DEFER_STOP);

    schedule();
    serial_puts("Scheduler Demo Complete \n");
}

static void run_demo_aging(void) {
    int32_t pid_hog, pid_low;

    serial_puts("\nDemo: Priority Aging (aging=");
    serial_puts(get_aging() ? "ON" : "OFF");
    serial_puts(")\n");

    sched_defer(DEFER_START);
    pid_hog = create_proc(demo_hog_proc, DEFAULT_STK_SZ, 10, "high_proc");
    pid_low = create_proc(demo_low_proc, DEFAULT_STK_SZ, 8,  "low_proc");

    make_ready(pid_hog, FALSE);
    make_ready(pid_low, FALSE);
    sched_defer(DEFER_STOP);

    schedule();
    serial_puts("Aging Demo Complete \n");
}

static void run_demo_ipc(void) {
    int32_t pid_s;

    serial_puts("\nDemo: Inter-Process Communication (send_msg / recv_msg) \n");
    sched_defer(DEFER_START);
    ipc_receiver_pid = create_proc(demo_ipc_receiver, DEFAULT_STK_SZ, 12, "ipc_recv");
    pid_s            = create_proc(demo_ipc_sender,   DEFAULT_STK_SZ, 10, "ipc_send");

    make_ready(ipc_receiver_pid, FALSE);
    make_ready(pid_s, FALSE);
    sched_defer(DEFER_STOP);

    schedule();
    serial_puts("IPC Demo Complete \n");
}

/* --- Shell Command Dispatcher --- */

static void bg_dummy_task(void) {
    serial_puts("  [bg_task] running...\n");
}

static void print_help(void) {
    serial_puts("\nAvailable kacchiOS Commands:\n");
    serial_puts("help          - Show this help message\n");
    serial_puts("ps            - Display process table\n");
    serial_puts("ticks         - Show PIT hardware timer tick count\n");
    serial_puts("spawn         - Create a suspended background process\n");
    serial_puts("cleanup       - Reclaim TERMINATED process slots\n");
    serial_puts("quantum [n]   - Get or set scheduler time quantum\n");
    serial_puts("aging [on|off]- Enable or disable priority aging\n");
    serial_puts("kill <pid>    - Terminate a process by PID\n");
    serial_puts("mem           - Run memory allocation & coalescing\n");
    serial_puts("sched         - Run Priority + Round-Robin scheduling\n");
    serial_puts("aging         - Run priority aging anti-starvation\n");
    serial_puts("ipc           - Run IPC send_msg/recv_msg\n\n");
}

static void handle_command(const char* cmd) {
    if (strcmp(cmd, "help") == 0) {
        print_help();
    } else if (strcmp(cmd, "ps") == 0) {
        print_proc_table();
    } else if (strcmp(cmd, "ticks") == 0) {
        serial_puts("Timer ticks: ");
        serial_put_uint(get_timer_ticks());
        serial_puts("\n");
    } else if (strcmp(cmd, "spawn") == 0) {
        int32_t pid = create_proc(bg_dummy_task, DEFAULT_STK_SZ, 5, "bg_task");
        if (pid != SYSERR) {
            serial_puts("Spawned 'bg_task' with PID ");
            serial_put_int(pid);
            serial_puts(" (SUSPENDED)\n");
        } else {
            serial_puts("Failed to spawn process (table/memory full)\n");
        }
    } else if (strcmp(cmd, "cleanup") == 0) {
        cleanup_terminated();
        serial_puts("Reclaimed TERMINATED process slots.\n");
    } else if (strcmp(cmd, "mem") == 0) {
        run_demo_mem();
    } else if (strcmp(cmd, "sched") == 0) {
        run_demo_sched();
    } else if (strcmp(cmd, "aging") == 0) {
        run_demo_aging();
    } else if (strcmp(cmd, "ipc") == 0) {
        run_demo_ipc();
    } else if (strcmp(cmd, "quantum") == 0) {
        serial_puts("Current time quantum: ");
        serial_put_uint(get_quantum());
        serial_puts(" ticks\n");
    } else if (strncmp(cmd, "quantum ", 8) == 0) {
        int q = atoi(cmd + 8);
        if (q >= 1) {
            set_quantum((uint32_t)q);
            serial_puts("Time quantum set to ");
            serial_put_uint(get_quantum());
            serial_puts(" ticks\n");
        } else {
            serial_puts("Invalid quantum (must be >= 1)\n");
        }
    } else if (strncmp(cmd, "aging ", 6) == 0) {
        if (strcmp(cmd + 6, "on") == 0) {
            set_aging(TRUE);
            serial_puts("Priority aging enabled.\n");
        } else if (strcmp(cmd + 6, "off") == 0) {
            set_aging(FALSE);
            serial_puts("Priority aging disabled.\n");
        } else {
            serial_puts("Usage: aging on | aging off\n");
        }
    } else if (strncmp(cmd, "kill ", 5) == 0) {
        int pid = atoi(cmd + 5);
        if (kill_proc(pid) == OK) {
            serial_puts("Killed process PID ");
            serial_put_int(pid);
            serial_puts("\n");
        } else {
            serial_puts("Failed to kill PID ");
            serial_put_int(pid);
            serial_puts("\n");
        }
    } else {
        serial_puts("Unknown command: ");
        serial_puts(cmd);
        serial_puts(" (type 'help' for commands)\n");
    }
}

void kmain(void) {
    char input[MAX_INPUT];
    int pos = 0;

    /* Initialize hardware and OS subsystems */
    serial_init();
    gdt_init();
    idt_init();
    pic_init();
    mem_init();
    proc_init();
    sched_init();
    pit_init(PIT_FREQUENCY);

    /* Enable maskable hardware interrupts once all subsystems are ready */
    irq_enable_init();

    serial_puts("\n");
    serial_puts("================================================\n");
    serial_puts("   kacchiOS - Extended Educational OS Kernel\n");
    serial_puts("================================================\n");
    serial_puts("Subsystems initialized: Memory, Process, Scheduler\n");
    serial_puts("Running Null Process (PID 0). Type 'help' to begin.\n\n");

    /* Null Process main shell loop */
    while (1) {
        reclaim_terminated_stacks();
        serial_puts("kacchiOS> ");
        pos = 0;

        while (1) {
            char c = serial_getc();

            if (c == '\r' || c == '\n') {
                input[pos] = '\0';
                serial_puts("\n");
                break;
            } else if ((c == '\b' || c == 0x7F) && pos > 0) {
                pos--;
                serial_puts("\b \b");
            } else if (c >= 32 && c < 127 && pos < MAX_INPUT - 1) {
                input[pos++] = c;
                serial_putc(c);
            }
        }

        if (pos > 0) {
            handle_command(input);
        }
    }

    for (;;) {
        __asm__ volatile ("hlt");
    }
}
