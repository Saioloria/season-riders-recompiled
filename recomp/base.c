#include "base.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define POOL_BLOCK (1u << 20)
#define ALIGNMENT 8

struct block {
    block_t *previous, *next;
    size_t size, filler;
};

_Noreturn void task_stop(task_t *task, const char *format, ...)
{
    va_list arguments;
    va_start(arguments, format);
    if (task->error_size)
        vsnprintf(task->error, task->error_size, format, arguments);
    va_end(arguments);
    longjmp(task->out, 1);
}

_Noreturn void task_unsupported(task_t *task, uint32_t address, const char *what)
{
    task_stop(task, "0x%08X: %s. Only the Python translator handles this", (unsigned)address, what);
}

void task_at_end(task_t *task, ending_t ending, void *data)
{
    if (task->endings == sizeof task->ending / sizeof task->ending[0]) {
        ending(data);
        task_stop(task, "too many things to close at the end");
    }
    task->ending[task->endings] = ending;
    task->ending_data[task->endings++] = data;
}

void task_end(task_t *task)
{
    while (task->endings) {
        task->endings--;
        task->ending[task->endings](task->ending_data[task->endings]);
    }
    while (task->blocks) {
        block_t *next = task->blocks->next;
        free(task->blocks);
        task->blocks = next;
    }
}

void *task_resize(task_t *task, void *memory, size_t count, size_t size)
{
    block_t *old = memory ? (block_t *)memory - 1 : NULL;
    if (size && count > (SIZE_MAX - sizeof(block_t)) / size)
        task_stop(task, "out of memory");
    size_t bytes = count * size, before = old ? old->size : 0;
    block_t *block = realloc(old, sizeof *block + bytes);
    if (!block)
        task_stop(task, "out of memory");
    if (!old) {
        block->previous = NULL;
        block->next = task->blocks;
    }
    block->size = bytes;
    if (block->next)
        block->next->previous = block;
    if (block->previous)
        block->previous->next = block;
    else
        task->blocks = block;
    if (bytes > before)
        memset((char *)(block + 1) + before, 0, bytes - before);
    return block + 1;
}

void *task_take(task_t *task, size_t count, size_t size)
{
    return task_resize(task, NULL, count, size);
}

void task_give(task_t *task, void *memory)
{
    if (!memory)
        return;
    block_t *block = (block_t *)memory - 1;
    if (block->next)
        block->next->previous = block->previous;
    if (block->previous)
        block->previous->next = block->next;
    else
        task->blocks = block->next;
    free(block);
}

void pool_start(pool_t *pool, task_t *task)
{
    *pool = (pool_t){.task = task, .scratch = {.task = task}};
}

void *pool_take(pool_t *pool, size_t size)
{
    size = (size + ALIGNMENT - 1) / ALIGNMENT * ALIGNMENT;
    if (!pool->block || size > pool->room - pool->used) {
        size_t room = size > POOL_BLOCK - sizeof(char *) * 2 ? size + sizeof(char *) * 2 : POOL_BLOCK;
        char *block = task_take(pool->task, room, 1);
        memcpy(block, &pool->block, sizeof pool->block);
        pool->block = block;
        pool->room = room;
        pool->used = sizeof(char *) * 2;
    }
    void *memory = pool->block + pool->used;
    pool->used += size;
    return memory;
}

void pool_clear(pool_t *pool)
{
    while (pool->block) {
        char *previous;
        memcpy(&previous, pool->block, sizeof previous);
        if (!previous) {
            pool->used = sizeof(char *) * 2;
            return;
        }
        task_give(pool->task, pool->block);
        pool->block = previous;
        pool->room = POOL_BLOCK;
    }
}

void pool_give(pool_t *pool)
{
    pool_clear(pool);
    task_give(pool->task, pool->block);
    task_give(pool->task, pool->scratch.data);
    pool_start(pool, pool->task);
}

static size_t put_number(char *to, unsigned value, unsigned base, size_t least)
{
    char digits[16];
    size_t count = 0;
    do {
        digits[count++] = "0123456789ABCDEF"[value % base];
        value /= base;
    } while (value);
    while (count < least)
        digits[count++] = '0';
    for (size_t i = 0; i < count; i++)
        to[i] = digits[count - 1 - i];
    return count;
}

void text_add_bytes(text_t *text, const char *data, size_t size)
{
    if (size >= text->room - text->size) {
        size_t room = text->room ? text->room : 4096;
        while (room - text->size <= size) {
            if (room > SIZE_MAX / 2)
                task_stop(text->task, "out of memory");
            room *= 2;
        }
        text->data = task_resize(text->task, text->data, room, 1);
        text->room = room;
    }
    memcpy(text->data + text->size, data, size);
    text->size += size;
    text->data[text->size] = 0;
}

void text_add_list(text_t *text, const char *format, va_list arguments)
{
    while (*format) {
        size_t plain = strcspn(format, "%");
        if (plain)
            text_add_bytes(text, format, plain);
        format += plain;
        if (!*format)
            return;
        char number[16];
        size_t length = 1;
        if (!strncmp(format, "%08X", 4)) {
            text_add_bytes(text, number, put_number(number, va_arg(arguments, unsigned), 16, 8));
            format += 4;
            continue;
        }
        if (format[1] == 's') {
            const char *string = va_arg(arguments, const char *);
            text_add_bytes(text, string, strlen(string));
        } else if (format[1] == 'X') {
            text_add_bytes(text, number, put_number(number, va_arg(arguments, unsigned), 16, 1));
        } else if (format[1] == 'd') {
            int value = va_arg(arguments, int);
            number[0] = '-';
            length = value < 0;
            length += put_number(number + length, value < 0 ? 0u - (unsigned)value : (unsigned)value, 10, 1);
            text_add_bytes(text, number, length);
        } else if (format[1] == '%') {
            text_add_bytes(text, "%", 1);
        } else {
            task_stop(text->task, "unknown format %s", format);
        }
        format += 2;
    }
}

void text_add(text_t *text, const char *format, ...)
{
    va_list arguments;
    va_start(arguments, format);
    text_add_list(text, format, arguments);
    va_end(arguments);
}

char *pool_text(pool_t *pool, const char *format, ...)
{
    va_list arguments;
    va_start(arguments, format);
    pool->scratch.size = 0;
    text_add_bytes(&pool->scratch, "", 0);
    text_add_list(&pool->scratch, format, arguments);
    va_end(arguments);
    char *copy = pool_take(pool, pool->scratch.size + 1);
    memcpy(copy, pool->scratch.data, pool->scratch.size + 1);
    return copy;
}

void addresses_add(addresses_t *addresses, uint32_t address)
{
    if (addresses->count == addresses->room) {
        addresses->room = addresses->room ? addresses->room * 2 : 16;
        addresses->list = task_resize(addresses->task, addresses->list, addresses->room, sizeof *addresses->list);
    }
    addresses->list[addresses->count++] = address;
}

static int compare(const void *a, const void *b)
{
    uint32_t first = *(const uint32_t *)a, second = *(const uint32_t *)b;
    return (first > second) - (first < second);
}

void addresses_sort(addresses_t *addresses)
{
    size_t kept = 0;
    if (!addresses->count)
        return;
    qsort(addresses->list, addresses->count, sizeof *addresses->list, compare);
    for (size_t i = 1; i < addresses->count; i++)
        if (addresses->list[i] != addresses->list[kept])
            addresses->list[++kept] = addresses->list[i];
    addresses->count = kept + 1;
}

bool addresses_have(const addresses_t *addresses, uint32_t address)
{
    size_t low = 0, high = addresses->count;
    while (low < high) {
        size_t middle = (low + high) / 2;
        if (addresses->list[middle] < address)
            low = middle + 1;
        else
            high = middle;
    }
    return low < addresses->count && addresses->list[low] == address;
}

void addresses_give(addresses_t *addresses)
{
    task_give(addresses->task, addresses->list);
    addresses->list = NULL;
    addresses->count = addresses->room = 0;
}
