#ifndef SR_LAUNCHER_PACK_FILES_H
#define SR_LAUNCHER_PACK_FILES_H

#include <stdbool.h>

int pack_files_count(const char *folder, double *megabytes);
bool pack_files_delete(const char *folder, bool for_good);

#endif
