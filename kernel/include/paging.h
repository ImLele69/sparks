#ifndef PAGING_H
#define PAGING_H

#include <stdint.h>

#define PAGE_PRESENT 0x1ULL
#define PAGE_WRITABLE 0x2ULL
#define PAGE_USER 0x4ULL
#define PAGE_WRITE_THROUGH 0x8ULL

// the kernel lives entirely in the first P4 entry, user programs get the second
// one. a new address space shares the kernel's P3 instead of copying it, so
// kernel mappings made later show up everywhere for free
#define USER_BASE 0x0000008000000000ULL
#define USER_END 0x0000010000000000ULL

// not for addresses in the first GiB: boot.S mapped that with 2MiB pages, there's no P1 to walk
void paging_map(uint64_t virt_addr, uint64_t phys_addr, uint64_t flags);

// address spaces are the physical address of their P4, what goes into CR3
uint64_t paging_kernel_space(void);
// 0 if out of memory
uint64_t paging_new_space(void);
// virt must be in [USER_BASE, USER_END). -1 if out of memory
int paging_map_user(uint64_t space, uint64_t virt_addr, uint64_t phys_addr, uint64_t flags);
// 1 if every byte of [virt, virt + len) is mapped present and USER in space
int paging_user_range(uint64_t space, uint64_t virt_addr, uint64_t len);
// frees every user page and table, then the P4 itself. never the loaded one
void paging_free_space(uint64_t space);

#endif
