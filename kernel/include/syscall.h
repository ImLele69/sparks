#ifndef SYSCALL_H
#define SYSCALL_H

#include <stdint.h>

// number in rax, args in rdi rsi rdx r10 r8 r9 like linux (rcx and r11 belong
// to syscall itself). result back in rax, negative on error
#define SYS_WRITE 0
#define SYS_EXIT 1
#define SYS_YIELD 2
#define SYS_GETPID 3

#define SYS_EBADF (-9)
#define SYS_EFAULT (-14)
#define SYS_ENOSYS (-38)

void syscall_init(void);

// where syscall_entry switches to, has to follow the running task like rsp0
void syscall_set_kernel_stack(uint64_t rsp);

#endif
