#ifndef SR_LAUNCHER_PACKAGE_H
#define SR_LAUNCHER_PACKAGE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    char name[200];
    uint32_t size;
    int64_t time;
} entry_t;

bool package_open(const char *path);
bool package_open_texmod(const char *path, char *note, size_t size);
void package_close(void);
int package_count(void);
entry_t package_entry(int number);
uint64_t package_size(void);
int64_t package_start(void);
void *package_read(int number);
void *package_find(const char *name, size_t *size);

#endif
