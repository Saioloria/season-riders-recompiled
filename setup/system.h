#ifndef SR_SETUP_SYSTEM_H
#define SR_SETUP_SYSTEM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define PROGRAM "season-riders-launcher.exe"
#define SETUP_PROGRAM "season-riders-setup.exe"
#define PRODUCT "Season Riders Recompiled"

bool system_folder(char *folder, size_t size);
bool system_installed(char *folder, size_t size);
bool system_add(const char *folder, bool desktop, bool menu, unsigned kilobytes);
void system_forget(void);
bool system_has_shortcut(bool desktop);
bool system_open(const char *folder);
bool system_remove_later(const char *folder);
bool system_running(const char *folder);
uint64_t system_space(const char *folder);
bool system_copy_self(const char *folder, int64_t size);

#endif
