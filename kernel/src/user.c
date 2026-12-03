#include <stddef.h>
#include <stdint.h>

#include "kstring.h"
#include "paging.h"
#include "pmm.h"
#include "task.h"
#include "user.h"

#define PAGE_SIZE 4096
#define USER_STACK_PAGES 4
#define USER_STACK_TOP USER_END

extern const uint8_t user_hello_start[], user_hello_end[];
extern const uint8_t user_spin_start[], user_spin_end[];
extern const uint8_t user_fault_start[], user_fault_end[];

typedef struct {
    const char *name;
    const uint8_t *start;
    const uint8_t *end;
} program_t;

static const program_t programs[] = {
    {"hello", user_hello_start, user_hello_end},
    {"spin", user_spin_start, user_spin_end},
    {"fault", user_fault_start, user_fault_end},
};

#define PROGRAM_COUNT (sizeof(programs) / sizeof(programs[0]))

// copies len bytes of src (may be 0) into a fresh zeroed page mapped at virt
static int map_page(uint64_t space, uint64_t virt, const uint8_t *src, uint64_t len) {
    uint64_t frame = pmm_alloc_page();
    if (frame == 0) {
        return -1;
    }

    uint8_t *dst = (uint8_t *)frame;
    for (uint64_t i = 0; i < PAGE_SIZE; i++) {
        dst[i] = i < len ? src[i] : 0;
    }

    if (paging_map_user(space, virt, frame, PAGE_WRITABLE) < 0) {
        pmm_free_page(frame);
        return -1;
    }
    return 0;
}

static int load(uint64_t space, const program_t *p) {
    uint64_t size = (uint64_t)(p->end - p->start);

    for (uint64_t off = 0; off < size; off += PAGE_SIZE) {
        uint64_t left = size - off;
        if (map_page(space, USER_BASE + off, p->start + off, left < PAGE_SIZE ? left : PAGE_SIZE) < 0) {
            return -1;
        }
    }
    for (uint64_t i = 1; i <= USER_STACK_PAGES; i++) {
        if (map_page(space, USER_STACK_TOP - i * PAGE_SIZE, NULL, 0) < 0) {
            return -1;
        }
    }
    return 0;
}

int user_spawn(const char *name) {
    const program_t *p = NULL;
    for (size_t i = 0; i < PROGRAM_COUNT; i++) {
        if (kstreq(programs[i].name, name)) {
            p = &programs[i];
        }
    }
    if (p == NULL) {
        return -2;
    }

    uint64_t space = paging_new_space();
    if (space == 0) {
        return -1;
    }
    if (load(space, p) < 0) {
        paging_free_space(space);
        return -1;
    }

    int pid = task_create_user(p->name, space, USER_BASE, USER_STACK_TOP);
    if (pid < 0) {
        paging_free_space(space);
    }
    return pid;
}
