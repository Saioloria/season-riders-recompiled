#ifndef SR_PATHS_H
#define SR_PATHS_H

#include <stdbool.h>
#include <stddef.h>

#define PATHS_GAME "G:\\"
#define PATHS_USER "U:"
#define PATHS_DRIVES 40

bool paths_start(void);
void paths_to_host(const char *guest, char *host, size_t size);
void paths_to_guest(const char *host, char *guest, size_t size);
void paths_of_texts(char *path, size_t size);
void paths_forget_texts(void);
int paths_drives(char *names);
bool paths_is_disc(const char *root);

#endif
