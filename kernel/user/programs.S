// tiny ring 3 programs, linked into the kernel as plain bytes and copied to
// USER_BASE when spawned. everything has to be rip-relative, the addresses the
// kernel linker gives these labels mean nothing once they're copied

#define SYS_WRITE 0
#define SYS_EXIT 1
#define SYS_YIELD 2
#define SYS_GETPID 3

.macro PROGRAM name
.global user_\name\()_start
.global user_\name\()_end
.endm

.code64
.section .rodata

// says hi a few times, yielding in between, then exits
PROGRAM hello
user_hello_start:
    mov $SYS_GETPID, %eax
    syscall

    // pid to decimal, written backwards from the end of pid_buf. r13 and r14
    // keep the digits' start and length, syscalls leave them alone
    lea pid_buf_end(%rip), %r13
    mov $10, %ecx
1:
    xor %edx, %edx
    div %rcx
    add $'0', %dl
    dec %r13
    mov %dl, (%r13)
    test %rax, %rax
    jnz 1b
    lea pid_buf_end(%rip), %r14
    sub %r13, %r14

    mov $3, %r12d
2:
    mov $SYS_WRITE, %eax
    mov $1, %edi
    lea hello_msg(%rip), %rsi
    mov $(hello_msg_end - hello_msg), %edx
    syscall

    mov $SYS_WRITE, %eax
    mov %r13, %rsi
    mov %r14, %rdx
    syscall

    mov $SYS_WRITE, %eax
    lea newline(%rip), %rsi
    mov $1, %edx
    syscall

    mov $SYS_YIELD, %eax
    syscall
    dec %r12d
    jnz 2b

    mov $SYS_EXIT, %eax
    syscall

hello_msg:
    .ascii "user: hello from ring 3, pid "
hello_msg_end:
newline:
    .ascii "\n"
pid_buf:
    .skip 10
pid_buf_end:
user_hello_end:

// never yields and never exits, the timer has to take the cpu back
PROGRAM spin
user_spin_start:
    jmp user_spin_start
user_spin_end:

// reads the kernel's first page, mapped but not USER, so this has to page fault
PROGRAM fault
user_fault_start:
    mov $0x100000, %eax
    mov (%rax), %rax
    mov $SYS_EXIT, %eax
    syscall
user_fault_end:
