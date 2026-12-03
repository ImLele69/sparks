#include <stdint.h>

#include "console.h"
#include "gdt.h"
#include "paging.h"
#include "serial.h"
#include "syscall.h"
#include "task.h"

#define MSR_EFER 0xC0000080
#define MSR_STAR 0xC0000081
#define MSR_LSTAR 0xC0000082
#define MSR_SFMASK 0xC0000084

#define EFER_SCE 0x1ULL
#define RFLAGS_TF 0x100ULL
#define RFLAGS_IF 0x200ULL
#define RFLAGS_DF 0x400ULL

#define WRITE_MAX 4096

typedef struct {
    uint64_t rax, rdi, rsi, rdx, r10, r8, r9;
    uint64_t rflags, rip, rsp;
} syscall_frame_t;

extern void syscall_entry(void);
extern uint64_t syscall_kernel_rsp;

void syscall_dispatch(syscall_frame_t *f);

static uint64_t rdmsr(uint32_t msr) {
    uint32_t lo, hi;
    __asm__ volatile("rdmsr" : "=a"(lo), "=d"(hi) : "c"(msr));
    return ((uint64_t)hi << 32) | lo;
}

static void wrmsr(uint32_t msr, uint64_t val) {
    __asm__ volatile("wrmsr" : : "c"(msr), "a"((uint32_t)val), "d"((uint32_t)(val >> 32)));
}

void syscall_init(void) {
    wrmsr(MSR_EFER, rdmsr(MSR_EFER) | EFER_SCE);

    // syscall loads cs from 47:32 and ss right after it. sysret takes 63:48,
    // ss = base + 8 and cs = base + 16, hence user data before user code
    uint64_t star = ((uint64_t)(GDT_KERNEL_DATA | RPL_USER) << 48) | ((uint64_t)GDT_KERNEL_CODE << 32);
    wrmsr(MSR_STAR, star);
    wrmsr(MSR_LSTAR, (uint64_t)syscall_entry);
    wrmsr(MSR_SFMASK, RFLAGS_TF | RFLAGS_IF | RFLAGS_DF);
}

void syscall_set_kernel_stack(uint64_t rsp) {
    syscall_kernel_rsp = rsp;
}

static int64_t sys_write(uint64_t fd, uint64_t buf, uint64_t len) {
    if (fd != 1) {
        return SYS_EBADF;
    }
    if (len > WRITE_MAX) {
        len = WRITE_MAX;
    }
    if (!paging_user_range(task_current_space(), buf, len)) {
        return SYS_EFAULT;
    }

    const char *s = (const char *)buf;
    for (uint64_t i = 0; i < len; i++) {
        console_putc(s[i]);
        serial_putc(s[i]);
    }
    return (int64_t)len;
}

void syscall_dispatch(syscall_frame_t *f) {
    int64_t ret;

    switch (f->rax) {
        case SYS_WRITE: ret = sys_write(f->rdi, f->rsi, f->rdx); break;
        case SYS_EXIT: task_exit();
        case SYS_YIELD: task_yield(); ret = 0; break;
        case SYS_GETPID: ret = task_current_pid(); break;
        default: ret = SYS_ENOSYS; break;
    }

    f->rax = (uint64_t)ret;
}
