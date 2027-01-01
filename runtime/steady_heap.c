#include "steady_heap.h"

#include <windows.h>
#include <stdbool.h>
#include <string.h>

#include "native32.h"

#define SIZE (640u << 20)
#define GROWTH (32u << 20)
#define ROOM (8u << 20)
#define SMALLEST 32u
#define CLASSES 128
#define HEADER 16u

typedef struct block {
    uint32_t size, class;
    struct block *next;
    uint32_t never_zero;
} block_t;

typedef struct {
    block_t *free[CLASSES];
    uint32_t used;
} state_t;

static state_t *state;
static uint32_t committed;
static SRWLOCK lock = SRWLOCK_INIT;

static uint32_t class_of(uint32_t size, uint32_t *room)
{
    uint32_t class = 0, step = SMALLEST / 4;
    *room = SMALLEST;
    for (; *room < size; class++) {
        *room += step;
        if (class % 4 == 3)
            step *= 2;
    }
    return class;
}

static void grow(void)
{
    if (committed - state->used > ROOM || committed == SIZE)
        return;
    uint32_t more = min(GROWTH, SIZE - committed);
    if (VirtualAlloc((uint8_t *)state + committed, more, MEM_COMMIT, PAGE_READWRITE))
        committed += more;
}

static LPVOID WINAPI allocate(HANDLE heap, DWORD flags, SIZE_T size)
{
    uint32_t room, class = class_of((uint32_t)size, &room);
    (void)heap;
    AcquireSRWLockExclusive(&lock);
    block_t *block = state->free[class];
    if (block) {
        state->free[class] = block->next;
    } else {
        while (state->used + HEADER + room > committed && committed < SIZE) {
            uint32_t before = committed, more = min(GROWTH, SIZE - committed);
            if (!VirtualAlloc((uint8_t *)state + committed, more, MEM_COMMIT, PAGE_READWRITE))
                break;
            committed = before + more;
        }
        if (state->used + HEADER + room <= committed) {
            block = (block_t *)((uint8_t *)state + state->used);
            block->class = class;
            state->used += HEADER + room;
        }
    }
    if (block)
        block->size = (uint32_t)size, block->never_zero = 1;
    ReleaseSRWLockExclusive(&lock);
    if (block && flags & HEAP_ZERO_MEMORY)
        memset((uint8_t *)block + HEADER, 0, size);
    return block ? (uint8_t *)block + HEADER : NULL;
}

static block_t *block_of(LPCVOID memory)
{
    return (block_t *)((uint8_t *)(uintptr_t)memory - HEADER);
}

static BOOL WINAPI release(HANDLE heap, DWORD flags, LPVOID memory)
{
    (void)heap;
    (void)flags;
    if (!memory)
        return TRUE;
    AcquireSRWLockExclusive(&lock);
    block_t *block = block_of(memory);
    block->next = state->free[block->class];
    state->free[block->class] = block;
    ReleaseSRWLockExclusive(&lock);
    return TRUE;
}

static SIZE_T WINAPI size_of(HANDLE heap, DWORD flags, LPCVOID memory)
{
    (void)heap;
    (void)flags;
    return block_of(memory)->size;
}

static LPVOID WINAPI resize(HANDLE heap, DWORD flags, LPVOID memory, SIZE_T size)
{
    uint32_t room, old = block_of(memory)->size;
    if (class_of((uint32_t)size, &room) == block_of(memory)->class) {
        block_of(memory)->size = (uint32_t)size;
        if (flags & HEAP_ZERO_MEMORY && size > old)
            memset((uint8_t *)memory + old, 0, size - old);
        return memory;
    }
    void *moved = flags & HEAP_REALLOC_IN_PLACE_ONLY ? NULL : allocate(heap, flags, size);
    if (moved) {
        memcpy(moved, memory, min(size, old));
        release(heap, flags, memory);
    }
    return moved;
}

void steady_heap_install(void)
{
    state = VirtualAlloc(NULL, SIZE, MEM_RESERVE, PAGE_READWRITE);
    if (!state || !VirtualAlloc(state, GROWTH, MEM_COMMIT, PAGE_READWRITE))
        return;
    committed = GROWTH;
    state->used = (sizeof *state + 4095u) & ~4095u;
    native32_redirect("HeapAlloc", (void *)(uintptr_t)allocate);
    native32_redirect("HeapFree", (void *)(uintptr_t)release);
    native32_redirect("HeapReAlloc", (void *)(uintptr_t)resize);
    native32_redirect("HeapSize", (void *)(uintptr_t)size_of);
}

void steady_heap_hold(bool on)
{
    if (on)
        AcquireSRWLockExclusive(&lock);
    else
        ReleaseSRWLockExclusive(&lock);
}

uint8_t *steady_heap_start(void)
{
    if (state)
        grow();
    return (uint8_t *)state;
}

uint8_t *steady_heap_end(void)
{
    return state ? (uint8_t *)state + committed : NULL;
}
