#include <stddef.h>
#include <stdint.h>

#include "gdt.h"

#define DF_STACK_SIZE (16 * 1024)

#define ACCESS_PRESENT 0x80
#define ACCESS_DPL3 0x60
#define ACCESS_SEGMENT 0x10
#define ACCESS_CODE 0x0A // executable, readable
#define ACCESS_DATA 0x02 // writable
#define ACCESS_TSS 0x09  // available 64-bit TSS

#define FLAG_LONG 0x20

typedef struct __attribute__((packed)) {
    uint32_t reserved0;
    uint64_t rsp0;
    uint64_t rsp1;
    uint64_t rsp2;
    uint64_t reserved1;
    uint64_t ist1;
    uint64_t ist2;
    uint64_t ist3;
    uint64_t ist4;
    uint64_t ist5;
    uint64_t ist6;
    uint64_t ist7;
    uint64_t reserved2;
    uint16_t reserved3;
    uint16_t iomap_base;
} tss_t;

typedef struct __attribute__((packed)) {
    uint16_t limit_low;
    uint16_t base_low;
    uint8_t base_mid;
    uint8_t access;
    uint8_t limit_high_flags;
    uint8_t base_high;
} gdt_entry_t;

typedef struct __attribute__((packed)) {
    uint16_t limit_low;
    uint16_t base_low;
    uint8_t base_mid;
    uint8_t access;
    uint8_t limit_high_flags;
    uint8_t base_high;
    uint32_t base_upper;
    uint32_t reserved;
} tss_descriptor_t;

typedef struct __attribute__((packed)) {
    gdt_entry_t null_entry;
    gdt_entry_t kernel_code;
    gdt_entry_t kernel_data;
    gdt_entry_t user_data;
    gdt_entry_t user_code;
    tss_descriptor_t tss_entry;
} gdt_table_t;

_Static_assert(offsetof(gdt_table_t, user_code) == GDT_USER_CODE, "gdt layout");
_Static_assert(offsetof(gdt_table_t, tss_entry) == GDT_TSS, "gdt layout");

typedef struct __attribute__((packed)) {
    uint16_t limit;
    uint64_t base;
} gdt_ptr_t;

static tss_t tss;
static gdt_table_t gdt;
static gdt_ptr_t gdt_ptr;

static uint8_t df_stack[DF_STACK_SIZE] __attribute__((aligned(16)));

// base and limit are ignored in long mode, only access and the L bit count
static gdt_entry_t segment(uint8_t access, uint8_t flags) {
    return (gdt_entry_t){.access = (uint8_t)(ACCESS_PRESENT | ACCESS_SEGMENT | access), .limit_high_flags = flags};
}

void gdt_init(void) {
    uint64_t tss_base = (uint64_t)&tss;
    uint64_t tss_limit = sizeof(tss_t) - 1;

    for (size_t i = 0; i < sizeof(tss_t); i++) {
        ((uint8_t *)&tss)[i] = 0;
    }
    tss.ist1 = (uint64_t)(df_stack + sizeof(df_stack));
    tss.iomap_base = sizeof(tss_t);

    gdt.null_entry = (gdt_entry_t){0};
    gdt.kernel_code = segment(ACCESS_CODE, FLAG_LONG);
    gdt.kernel_data = segment(ACCESS_DATA, 0);
    gdt.user_data = segment(ACCESS_DPL3 | ACCESS_DATA, 0);
    gdt.user_code = segment(ACCESS_DPL3 | ACCESS_CODE, FLAG_LONG);

    gdt.tss_entry = (tss_descriptor_t){
        .limit_low = (uint16_t)(tss_limit & 0xFFFF),
        .base_low = (uint16_t)(tss_base & 0xFFFF),
        .base_mid = (uint8_t)((tss_base >> 16) & 0xFF),
        .access = ACCESS_PRESENT | ACCESS_TSS,
        .limit_high_flags = (uint8_t)((tss_limit >> 16) & 0x0F),
        .base_high = (uint8_t)((tss_base >> 24) & 0xFF),
        .base_upper = (uint32_t)(tss_base >> 32),
        .reserved = 0,
    };

    gdt_ptr.limit = sizeof(gdt) - 1;
    gdt_ptr.base = (uint64_t)&gdt;

    __asm__ volatile("lgdt (%0)" : : "r"(&gdt_ptr));

    // boot.S left the data segments null and cs pointing at its own table. cs
    // can only be reloaded with a far jump, lretq is the easy one in 64-bit
    __asm__ volatile("pushq %[code]\n"
                     "lea 1f(%%rip), %%rax\n"
                     "push %%rax\n"
                     "lretq\n"
                     "1:\n"
                     "mov %[data], %%ax\n"
                     "mov %%ax, %%ds\n"
                     "mov %%ax, %%es\n"
                     "mov %%ax, %%ss\n"
                     :
                     : [code] "i"(GDT_KERNEL_CODE), [data] "i"(GDT_KERNEL_DATA)
                     : "rax", "memory");

    __asm__ volatile("ltr %0" : : "r"((uint16_t)GDT_TSS));
}

void tss_set_rsp0(uint64_t rsp0) {
    tss.rsp0 = rsp0;
}
