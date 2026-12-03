// the cpu doesn't switch stacks on syscall, so the first thing to do is park
// the user rsp and move to the task's kernel stack. SFMASK clears IF on entry,
// which makes the two globals safe until everything is on the stack

.code64

.section .bss
.align 8
.global syscall_kernel_rsp
syscall_kernel_rsp:
    .quad 0
syscall_user_rsp:
    .quad 0

.section .text
.global syscall_entry
syscall_entry:
    mov %rsp, syscall_user_rsp(%rip)
    mov syscall_kernel_rsp(%rip), %rsp

    // the layout of syscall_frame_t, last push first
    push syscall_user_rsp(%rip)
    push %rcx           // user rip
    push %r11           // user rflags
    push %r9
    push %r8
    push %r10
    push %rdx
    push %rsi
    push %rdi
    push %rax

    // other tasks may run (and syscall) while this one is inside the kernel
    sti
    mov %rsp, %rdi
    call syscall_dispatch
    cli

    pop %rax
    pop %rdi
    pop %rsi
    pop %rdx
    pop %r10
    pop %r8
    pop %r9
    pop %r11
    pop %rcx
    pop %rsp
    sysretq
