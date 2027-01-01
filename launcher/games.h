#ifndef SR_LAUNCHER_GAMES_H
#define SR_LAUNCHER_GAMES_H

#include <SDL3/SDL.h>
#include <stdbool.h>

#define GAMES 4
#define SAVES 64
#define ROW_NEW (-2)
#define GAME_LANGUAGES 7

typedef enum { GAME_MISSING, GAME_READ, GAME_PLAYABLE } game_state_t;

typedef struct {
    char name[64];
    SDL_Time time;
} save_t;

typedef struct {
    const char *id, *name;
    char engine[16], title[64], folder[512], saves_folder[512], program[1024], code[1024];
    game_state_t state;
    bool outdated, tried;
    save_t saves[SAVES];
    int save_count;
} game_t;

typedef enum { RUN_NOTHING, RUN_STARTING, RUN_PLAYING, RUN_ENDED, RUN_CRASHED } run_state_t;

extern game_t games[GAMES];
extern const char *const game_languages[GAME_LANGUAGES], *const game_language_names[GAME_LANGUAGES];

bool games_find_root(const char *asked);
const char *games_root(void);
const char *games_orig(void);
const char *games_code(void);
bool games_is_packed(void);
int games_find_outdated(void);
bool games_waits(int number);
const char *games_settings_folder(void);
bool games_usual_settings(char *folder, size_t size);
void games_refresh(void);
int games_by_id(const char *id);
bool games_play(int number, int row);
run_state_t games_running(void);
SDL_Time games_started(void);
bool games_back_up(int number, int save, char *name, size_t size);
bool games_unload(int number);
bool games_put_back(int number);
bool games_was_unloaded(int number);
void games_forget_unloaded(int number);
bool games_has_language(int language);
int games_language(void);
void games_set_language(int language);

#endif
