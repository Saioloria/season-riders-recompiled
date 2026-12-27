/* From The Found Expedition by fthomys, https://github.com/fthomys/the-found-expedition
 * License: GPL-3.0-or-later. Changed for this project on 2026-12-27. */
#ifndef SR_LAUNCHER_UPDATES_H
#define SR_LAUNCHER_UPDATES_H

#include <stdbool.h>

typedef enum { CHANNEL_AS_PACKAGE, CHANNEL_OFF, CHANNEL_STABLE, CHANNEL_NIGHTLY, CHANNELS } channel_t;
typedef enum { UPDATE_NONE, UPDATE_LOOKING, UPDATE_OFFERED, UPDATE_LOADING, UPDATE_READY, UPDATE_FAILED } update_state_t;

typedef struct {
    char version[96], page[300], address[400], name[160], sha256[65];
    long long time;
    int size;
} offer_t;

bool updates_read(const char *answer, offer_t *offer);
bool updates_packaged(void);
channel_t updates_channel(void);
void updates_look(void);
update_state_t updates_state(void);
const offer_t *updates_offer(void);
float updates_part(void);
void updates_start(void);
void updates_cancel(void);
bool updates_install(void);
void updates_close(void);

#endif
