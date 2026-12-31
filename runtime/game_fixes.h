#ifndef SR_GAME_FIXES_H
#define SR_GAME_FIXES_H

const char *game_fixes_script(const char *script);
const char *game_fixes_path(const char *path, int *shorter);
void game_fixes_loaded(void);
void game_fixes_update(void);

#endif
