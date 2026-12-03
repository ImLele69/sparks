#include "isr.h"
#include "serial.h"
#include "task.h"

#define VEC_PAGE_FAULT 14

static const char *const exception_messages[32] = {
    "Divide-by-zero Error",
    "Debug",
    "Non-maskable Interrupt",
    "Breakpoint",
    "Overflow",
    "Bound Range Exceeded",
    "Invalid Opcode",
    "Device Not Available",
    "Double Fault",
    "Coprocessor Segment Overrun",
    "Invalid TSS",
    "Segment Not Present",
    "Stack-Segment Fault",
    "General Protection Fault",
    "Page Fault",
    "Reserved",
    "x87 Floating-Point Exception",
    "Alignment Check",
    "Machine Check",
    "SIMD Floating-Point Exception",
    "Virtualization Exception",
    "Control Protection Exception",
    "Reserved",
    "Reserved",
    "Reserved",
    "Reserved",
    "Reserved",
    "Hypervisor Injection Exception",
    "VMM Communication Exception",
    "Security Exception",
    "Reserved",
    "Reserved",
};

static uint64_t read_cr2(void) {
    uint64_t cr2;
    __asm__ volatile("mov %%cr2, %0" : "=r"(cr2));
    return cr2;
}

// a user program can only hurt itself, so it dies and everything else goes on
static void kill_user_task(registers_t *regs) {
    serial_write("user: pid ");
    serial_write_dec(task_current_pid());
    serial_write(" killed, ");
    serial_write(exception_messages[regs->vector]);
    serial_write(" at ");
    serial_write_hex(regs->rip);
    if (regs->vector == VEC_PAGE_FAULT) {
        serial_write(" touching ");
        serial_write_hex(read_cr2());
    }
    serial_write("\n");
    task_exit();
}

void isr_handler(registers_t *regs) {
    if (regs->cs & 3) {
        kill_user_task(regs);
    }

    serial_write("\n*** ");
    serial_write(exception_messages[regs->vector]);
    serial_write(" ***\n  vector ");
    serial_write_dec(regs->vector);
    serial_write("  err ");
    serial_write_hex(regs->error_code);
    serial_write("\n  rip ");
    serial_write_hex(regs->rip);
    serial_write("  rsp ");
    serial_write_hex(regs->rsp);
    if (regs->vector == VEC_PAGE_FAULT) {
        serial_write("  cr2 ");
        serial_write_hex(read_cr2());
    }
    serial_write("\n");

    __asm__ volatile("cli");
    for (;;) {
        __asm__ volatile("hlt");
    }
}
