#ifndef SR_RECOMP_DISK_H
#define SR_RECOMP_DISK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

FILE *disk_open(const char *path, const char *mode);
char *disk_read(const char *path, size_t *size);
bool disk_write_text(const char *path, const char *data, size_t size);
bool disk_write(const char *path, const char *data, size_t size);
bool disk_remove(const char *path);
bool disk_make_folder(const char *path);

#endif
