#ifndef GDT_H
#define GDT_H

#include <stdint.h>

// the order is fixed by sysret: user data has to sit right before user code
#define GDT_KERNEL_CODE 0x08
#define GDT_KERNEL_DATA 0x10
#define GDT_USER_DATA 0x18
#define GDT_USER_CODE 0x20
#define GDT_TSS 0x28

#define RPL_USER 3

// replaces the minimal GDT from boot.S and loads the TSS
void gdt_init(void);

// stack the cpu switches to when an interrupt comes in from ring 3
void tss_set_rsp0(uint64_t rsp0);

#endif
