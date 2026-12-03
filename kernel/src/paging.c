#include <stdint.h>

#include "paging.h"
#include "pmm.h"

#define ENTRIES_PER_TABLE 512
#define PAGE_ADDR_MASK 0x000FFFFFFFFFF000ULL
#define USER_P4_INDEX 1

// from boot.S, already in CR3
extern uint64_t p4_table[ENTRIES_PER_TABLE];

static uint64_t *table_at(uint64_t entry) {
    return (uint64_t *)(entry & PAGE_ADDR_MASK);
}

static void zero_table(uint64_t *table) {
    for (int i = 0; i < ENTRIES_PER_TABLE; i++) {
        table[i] = 0;
    }
}

// XXX: new tables are touched through the identity map, so a frame above 1GiB
// from the PMM would be unreachable. fine with qemu's default 128M
static uint64_t *get_or_alloc_table(uint64_t *table, uint64_t index, uint64_t flags) {
    if (!(table[index] & PAGE_PRESENT)) {
        uint64_t frame = pmm_alloc_page();
        if (frame == 0) {
            return 0;
        }
        zero_table((uint64_t *)frame);
        table[index] = frame | PAGE_PRESENT | PAGE_WRITABLE | flags;
    }

    return table_at(table[index]);
}

static int map_in(uint64_t *p4, uint64_t virt_addr, uint64_t phys_addr, uint64_t flags, uint64_t table_flags) {
    uint64_t p4_idx = (virt_addr >> 39) & 0x1FF;
    uint64_t p3_idx = (virt_addr >> 30) & 0x1FF;
    uint64_t p2_idx = (virt_addr >> 21) & 0x1FF;
    uint64_t p1_idx = (virt_addr >> 12) & 0x1FF;

    uint64_t *p3 = get_or_alloc_table(p4, p4_idx, table_flags);
    uint64_t *p2 = p3 ? get_or_alloc_table(p3, p3_idx, table_flags) : 0;
    uint64_t *p1 = p2 ? get_or_alloc_table(p2, p2_idx, table_flags) : 0;
    if (p1 == 0) {
        return -1;
    }

    p1[p1_idx] = (phys_addr & PAGE_ADDR_MASK) | flags | PAGE_PRESENT;
    __asm__ volatile("invlpg (%0)" : : "r"(virt_addr) : "memory");
    return 0;
}

void paging_map(uint64_t virt_addr, uint64_t phys_addr, uint64_t flags) {
    map_in(p4_table, virt_addr, phys_addr, flags, 0);
}

uint64_t paging_kernel_space(void) {
    return (uint64_t)p4_table;
}

uint64_t paging_new_space(void) {
    uint64_t frame = pmm_alloc_page();
    if (frame == 0) {
        return 0;
    }

    uint64_t *p4 = (uint64_t *)frame;
    zero_table(p4);
    for (int i = 0; i < ENTRIES_PER_TABLE; i++) {
        if (i != USER_P4_INDEX) {
            p4[i] = p4_table[i];
        }
    }
    return frame;
}

int paging_map_user(uint64_t space, uint64_t virt_addr, uint64_t phys_addr, uint64_t flags) {
    if (virt_addr < USER_BASE || virt_addr >= USER_END) {
        return -1;
    }
    // the USER bit has to be set at every level, the cpu ANDs them together
    return map_in((uint64_t *)space, virt_addr, phys_addr, flags | PAGE_USER, PAGE_USER);
}

static int user_page(uint64_t *p4, uint64_t virt_addr) {
    uint64_t *table = p4;

    for (int shift = 39; shift >= 12; shift -= 9) {
        uint64_t entry = table[(virt_addr >> shift) & 0x1FF];
        if ((entry & (PAGE_PRESENT | PAGE_USER)) != (PAGE_PRESENT | PAGE_USER)) {
            return 0;
        }
        table = table_at(entry);
    }
    return 1;
}

int paging_user_range(uint64_t space, uint64_t virt_addr, uint64_t len) {
    if (virt_addr < USER_BASE || virt_addr >= USER_END || len > USER_END - virt_addr) {
        return 0;
    }

    uint64_t first = virt_addr & ~0xFFFULL;
    uint64_t last = len ? (virt_addr + len - 1) & ~0xFFFULL : first;
    for (uint64_t page = first; page <= last; page += 0x1000) {
        if (!user_page((uint64_t *)space, page)) {
            return 0;
        }
    }
    return 1;
}

static void free_level(uint64_t *table, int level) {
    for (int i = 0; i < ENTRIES_PER_TABLE; i++) {
        if (table[i] & PAGE_PRESENT) {
            if (level > 1) {
                free_level(table_at(table[i]), level - 1);
            } else {
                pmm_free_page(table[i] & PAGE_ADDR_MASK);
            }
        }
    }
    pmm_free_page((uint64_t)table);
}

void paging_free_space(uint64_t space) {
    uint64_t *p4 = (uint64_t *)space;

    if (p4[USER_P4_INDEX] & PAGE_PRESENT) {
        free_level(table_at(p4[USER_P4_INDEX]), 3);
    }
    pmm_free_page(space);
}
