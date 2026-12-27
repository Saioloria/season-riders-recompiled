#include "letters.h"

#include <SDL3/SDL.h>
#include <string.h>
#include <windows.h>

#include "engine.h"
#include "log.h"
#include "pointer.h"
#include "view.h"

#define ROWS 4
#define COLUMNS 10
#define KEY_WIDTH 43.0f
#define KEY_HEIGHT 42.0f
#define LEFT 272.0f
#define LABEL_WIDTH 56.0f
#define ERASE_LEFT 664.0f
#define CASE_LEFT 711.0f
#define TOP 392.0f
#define DESIGN_WIDTH 1024.0f

static const SDL_Scancode places[ROWS][COLUMNS] = {
    {SDL_SCANCODE_1, SDL_SCANCODE_2, SDL_SCANCODE_3, SDL_SCANCODE_4, SDL_SCANCODE_5, SDL_SCANCODE_6, SDL_SCANCODE_7,
     SDL_SCANCODE_8, SDL_SCANCODE_9, SDL_SCANCODE_0},
    {SDL_SCANCODE_Q, SDL_SCANCODE_W, SDL_SCANCODE_E, SDL_SCANCODE_R, SDL_SCANCODE_T, SDL_SCANCODE_Y, SDL_SCANCODE_U,
     SDL_SCANCODE_I, SDL_SCANCODE_O, SDL_SCANCODE_P},
    {SDL_SCANCODE_A, SDL_SCANCODE_S, SDL_SCANCODE_D, SDL_SCANCODE_F, SDL_SCANCODE_G, SDL_SCANCODE_H, SDL_SCANCODE_J,
     SDL_SCANCODE_K, SDL_SCANCODE_L},
    {SDL_SCANCODE_Z, SDL_SCANCODE_X, SDL_SCANCODE_C, SDL_SCANCODE_V, SDL_SCANCODE_B, SDL_SCANCODE_N, SDL_SCANCODE_M},
};

typedef struct {
    uint32_t object;
    char letter;
} key_t;

static key_t keys[LETTER_KEYS];
static int count;
static uint32_t owner, labels[2];
static bool is_open, large;

static char letter_at(SDL_Scancode place)
{
    SDL_Keycode key = SDL_GetKeyFromScancode(place, SDL_KMOD_NONE, false);
    if (place >= SDL_SCANCODE_1 && place <= SDL_SCANCODE_0)
        return place == SDL_SCANCODE_0 ? '0' : (char)('1' + place - SDL_SCANCODE_1);
    if (key >= 'a' && key <= 'z')
        return (char)key;
    return (char)('a' + place - SDL_SCANCODE_A);
}

static void show_letters(void)
{
    for (int i = 0; i < count; i++) {
        char text[2] = {large ? (char)SDL_toupper(keys[i].letter) : keys[i].letter, 0};
        engine_set_text(keys[i].object, text);
    }
}

static void build(uint32_t window, uint32_t pattern)
{
    count = 0;
    owner = window;
    for (int y = 0; y < ROWS; y++)
        for (int x = 0; x < COLUMNS; x++) {
            if (!places[y][x])
                continue;
            uint32_t key = engine_copy(pattern, window);
            if (!key)
                return;
            view_remove_click(key, pattern);
            engine_set_name(key, "LettersKey");
            view_center_text(key);
            keys[count].object = key;
            keys[count++].letter = letter_at(places[y][x]);
        }
    for (int i = 0; i < 2; i++) {
        labels[i] = engine_copy(pattern, window);
        view_remove_click(labels[i], pattern);
        engine_set_name(labels[i], "LettersLabel");
        view_center_text(labels[i]);
    }
    engine_set_text(labels[0], "Del");
    engine_set_text(labels[1], "aA");
}

static void place_keys(float width)
{
    float shift = max(0.0f, (width - DESIGN_WIDTH) / 2.0f);
    int number = 0;
    for (int y = 0; y < ROWS; y++)
        for (int x = 0; x < COLUMNS; x++)
            if (places[y][x] && number < count)
                view_place_part(keys[number++].object, LEFT + shift + ((float)x + (float)y * 0.25f) * KEY_WIDTH,
                                TOP + (float)y * KEY_HEIGHT, KEY_WIDTH, KEY_HEIGHT);
    view_place_part(labels[0], ERASE_LEFT + shift, TOP + 3 * KEY_HEIGHT, LABEL_WIDTH, KEY_HEIGHT);
    view_place_part(labels[1], CASE_LEFT + shift, TOP + 2 * KEY_HEIGHT, LABEL_WIDTH, KEY_HEIGHT);
}

static void show(bool shown)
{
    for (int i = 0; i < count; i++) {
        engine_set_active(keys[i].object, false);
        engine_set_active(keys[i].object, shown);
    }
    for (int i = 0; i < 2; i++)
        engine_set_active(labels[i], shown);
}

bool letters_open(void)
{
    return is_open;
}

void letters_start(uint32_t window, uint32_t pattern, float width)
{
    if (owner != window)
        build(window, pattern);
    if (!count)
        return;
    is_open = large = true;
    place_keys(width);
    show_letters();
    show(true);
    log_line("keyboard on the screen: %d keys", count);
}

void letters_stop(void)
{
    if (is_open)
        show(false);
    is_open = false;
}

int letters_keys(uint32_t *objects)
{
    for (int i = 0; i < count; i++)
        objects[i] = keys[i].object;
    for (int i = 0; i < 2; i++)
        objects[count + i] = labels[i];
    return is_open ? count + 2 : 0;
}

bool letters_has(uint32_t object)
{
    uint32_t objects[LETTER_KEYS];
    int all = letters_keys(objects);
    for (int i = 0; i < all; i++)
        if (objects[i] == object)
            return true;
    return false;
}

uint32_t letters_first(void)
{
    return count > COLUMNS ? keys[COLUMNS].object : 0;
}

bool letters_press(uint32_t key)
{
    if (is_open && key == labels[0]) {
        letters_erase();
        return true;
    }
    if (is_open && key == labels[1]) {
        letters_change_case();
        return true;
    }
    for (int i = 0; is_open && i < count; i++) {
        if (keys[i].object != key)
            continue;
        PostMessageA(pointer_window(), WM_CHAR, (WPARAM)(large ? SDL_toupper(keys[i].letter) : keys[i].letter), 1);
        if (large) {
            large = false;
            show_letters();
        }
        return true;
    }
    return false;
}

void letters_erase(void)
{
    PostMessageA(pointer_window(), WM_CHAR, '\b', 1);
}

void letters_change_case(void)
{
    large = !large;
    show_letters();
}

void letters_labels(uint32_t *erase, uint32_t *change_case)
{
    *erase = labels[0];
    *change_case = labels[1];
}
