#ifndef SR_WORDS_H
#define SR_WORDS_H

#include <stdbool.h>
#include <stddef.h>

typedef enum {
    WORD_CONTROLS, WORD_MODERN, WORD_ORIGINAL, WORD_CAMERA_SPEED, WORD_INVERT_CAMERA, WORD_SWAP_STICKS, WORD_VIBRATION,
    WORD_ON, WORD_OFF, WORD_BORDERLESS, WORD_FULLSCREEN, WORD_KEYBOARD, WORD_CONTROLLER, WORD_PRESS_KEY, WORD_PRESS_BUTTON, WORD_FORWARD,
    WORD_BACKWARD, WORD_LEFT, WORD_RIGHT, WORD_JUMP, WORD_STOP, WORD_SPRINT, WORD_USE, WORD_CLOSE, WORD_WINDOWS,
    WORD_PREVIOUS, WORD_NEXT, WORD_BEHIND, WORD_QUESTS_DONE,
    WORD_QUESTS_NOW, WORD_QUESTION, WORD_LIKE_MODERN, WORD_LIKE_ORIGINAL, WORD_MOUSE,
    WORD_BACK, WORD_PICTURE, WORD_SOUND, WORD_LANGUAGE, WORD_AUTOSAVE, WORD_BUTTON_LOOK, WORD_AUTOMATIC, WORD_BUTTON_COLOR,
    WORD_WHITE, WORD_COLORED, WORD_WHEEL, WORD_RIDER, WORD_HORSE, WORD_HELP, WORD_EDGES, WORD_TEXTURES, WORD_HOLD, WORD_LOADING, WORD_RELOAD, WORD_NO_PACKS, WORD_RATE, WORD_SHOW_RATE, WORD_MONITOR, WORD_UNLIMITED, WORD_QUALITY, WORD_LOW, WORD_MEDIUM, WORD_HIGH, WORD_HIGHEST, WORD_RESOLUTION, WORD_MOUSE_SPEED, WORDS
} word_t;

int words_language(void);
const char *words_language_name(void);
#define WORDS_FILE "Data\\Word.pxw"

bool words_next_language(int step);
bool words_translate(const char *before, char *now, size_t size);
const char *words_file(const char *name, char *path, size_t size);
const char *word(word_t number);
bool words_find(const char *key, char *text, size_t size);
const char *word_of_game(const char *key, const char *otherwise);

#endif
