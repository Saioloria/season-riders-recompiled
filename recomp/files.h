#ifndef SR_RECOMP_FILES_H
#define SR_RECOMP_FILES_H

#include <SDL3/SDL.h>
#include <stdbool.h>
#include <stdint.h>

char *files_path(const char *format, ...);
char *files_program(char *path);
bool files_exist(const char *path);
bool files_is_folder(const char *path);
uint64_t files_size(const char *path);
const char *files_name(const char *path);
bool files_make_parent(const char *path);
bool files_copy(const char *from, const char *to);
bool files_remove_tree(const char *path);
char *files_find(const char *folder, const char *name);
bool files_hash(const char *path, char text[65]);
char *files_read(const char *path, size_t *size);
bool files_write(const char *path, const char *text);
uint64_t files_free_space(const char *folder);
uint32_t files_stamp(const char *path);
uint32_t files_number(const uint8_t *data, int bytes);

#endif
