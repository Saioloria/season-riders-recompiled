#ifndef SR_RECOMP_BASE_H
#define SR_RECOMP_BASE_H

#include <setjmp.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct block block_t;
typedef void (*ending_t)(void *data);

typedef struct {
    block_t *blocks;
    ending_t ending[4];
    void *ending_data[4];
    int endings;
    char *error;
    size_t error_size;
    jmp_buf out;
} task_t;

_Noreturn void task_stop(task_t *task, const char *format, ...);
_Noreturn void task_unsupported(task_t *task, uint32_t address, const char *what);
void task_at_end(task_t *task, ending_t ending, void *data);
void task_end(task_t *task);

void *task_take(task_t *task, size_t count, size_t size);
void *task_resize(task_t *task, void *memory, size_t count, size_t size);
void task_give(task_t *task, void *memory);

typedef struct {
    task_t *task;
    char *data;
    size_t size, room;
} text_t;

void text_add(text_t *text, const char *format, ...);
void text_add_list(text_t *text, const char *format, va_list arguments);
void text_add_bytes(text_t *text, const char *data, size_t size);

typedef struct {
    task_t *task;
    char *block;
    size_t used, room;
    text_t scratch;
} pool_t;

void pool_start(pool_t *pool, task_t *task);
void *pool_take(pool_t *pool, size_t size);
void pool_clear(pool_t *pool);
void pool_give(pool_t *pool);
char *pool_text(pool_t *pool, const char *format, ...);

typedef struct {
    task_t *task;
    uint32_t *list;
    size_t count, room;
} addresses_t;

void addresses_add(addresses_t *addresses, uint32_t address);
void addresses_sort(addresses_t *addresses);
bool addresses_have(const addresses_t *addresses, uint32_t address);
void addresses_give(addresses_t *addresses);

#endif
