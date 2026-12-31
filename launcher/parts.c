#include "parts.h"

#include "gamepad.h"
#include "phrases.h"
#include "pictures.h"
#include "spacing.h"
#include "ui.h"

#define ASCENT 1.02f
#define TALL 1.20f
#define PADDING 7.0f
#define PICTURE 28.0f
#define NOTE_GAP 9.0f
#define NOTE_LINE 21.0f
#define NOTE_SIZE 17.0f

const SDL_FColor parts_white = {1, 1, 1, 1}, parts_text = {0.80f, 0.83f, 0.894f, 1}, parts_quiet = {0.596f, 0.639f, 0.729f, 1};

static texture_t stroke, arrow, knob, icons, logo;
static SDL_FColor stroke_color = {1, 1, 1, 1};

bool parts_start(void)
{
    picture_t pictures[] = {{"stroke.png", &stroke}, {"arrow.png", &arrow}, {"knob.png", &knob}, {"icons.png", &icons}, {"logo.png", &logo}};
    return pictures_load(pictures, SDL_arraysize(pictures));
}

void parts_stroke(SDL_FColor color)
{
    stroke_color = color;
}

float parts_baseline(float top, float line, float size)
{
    return top + (line - TALL * size) / 2.0f + ASCENT * size;
}

void parts_mark(float x, float y, float width, float height, float amount, float opacity)
{
    SDL_FColor color = stroke_color;
    color.a = opacity;
    if (amount > 0.02f)
        draw_part(&stroke, (SDL_FRect){x, y, width * amount, height}, (SDL_FRect){0, 0, amount, 1}, color);
}

void parts_icon(icon_t icon, float x, float y, float size, float opacity)
{
    draw_part(&icons, (SDL_FRect){x, y, size, size}, (SDL_FRect){(float)icon / ICONS, 0, 1.0f / ICONS, 1}, (SDL_FColor){1, 1, 1, opacity});
}

void parts_arrow(float x, float y, bool right, float opacity)
{
    SDL_FRect area = {x - 6.5f, y - 9.0f, 13.0f, 18.0f}, part = {right ? 1.0f : 0.0f, 0, right ? -1.0f : 1.0f, 1};
    draw_part(&arrow, area, part, (SDL_FColor){1, 1, 1, opacity});
}

void parts_knob(float x, float y)
{
    draw_picture(&knob, (SDL_FRect){x - 9.0f, y - 11.0f, 18.0f, 22.0f}, parts_white);
}

void parts_logo(SDL_FRect area)
{
    draw_picture(&logo, area, parts_white);
}

void parts_prompt(const char *key, const char *button, float x, float y, float size)
{
    char name[40];
    if (input.device == DEVICE_PAD)
        SDL_snprintf(name, sizeof name, "%s_%s", gamepad_family(), button);
    else
        SDL_strlcpy(name, key, sizeof name);
    draw_prompt(name, x, y, size, 1.0f);
}

bool parts_entry(int id, SDL_FPoint at, float width, float size, float line, const char *text, const char *note)
{
    float height = PADDING * 2 + line + (note ? NOTE_GAP + NOTE_LINE : 0.0f), warm = ui_warmth(id), needed = draw_text_width(FONT_BOLD, size, text);
    bool pressed = ui_item(id, (SDL_FRect){at.x - 8.0f, at.y, width + 16.0f, height});
    float used = SDL_min(size, size * (width - 14.0f) / needed), x = at.x + SLIDE * warm;
    parts_mark(x - 6.0f, at.y + PADDING + line - 4.0f, needed * used / size + 32.0f, 15.0f, warm, 1.0f);
    draw_text(FONT_BOLD, used, x, parts_baseline(at.y + PADDING, line, size), ALIGN_LEFT, draw_mix(parts_text, parts_white, warm), text);
    if (note)
        draw_fitting(FONT_TEXT, NOTE_SIZE, at.x, parts_baseline(at.y + PADDING + line + NOTE_GAP, NOTE_LINE, NOTE_SIZE), width, ALIGN_LEFT, parts_quiet, note);
    return pressed;
}

bool parts_back(int id, SDL_FPoint at, float width, float size, float line)
{
    const char *text = phrase(SAY_BACK);
    bool pressed = parts_entry(id, at, width, size, line, text, NULL), chosen = ui_chosen(id) && input.device != DEVICE_MOUSE;
    parts_prompt(chosen ? "key_enter" : "key_escape", chosen ? "south" : "east", at.x + SLIDE * ui_warmth(id) + draw_text_width(FONT_BOLD, size, text) + PICTURE_BEHIND(PICTURE), at.y + PADDING + line / 2.0f, PICTURE);
    return pressed;
}

float parts_hint_width(const char *const keys[2], const char *const buttons[2], const char *text)
{
    const char *const *names = input.device == DEVICE_PAD ? buttons : keys;
    return (names[0] ? 31.0f : 0.0f) + (names[0] && names[1] ? 31.0f : 0.0f) + 5.0f + draw_text_width(FONT_TEXT, 16.0f, text) + 20.0f;
}

float parts_hint(float x, float y, const char *const keys[2], const char *const buttons[2], const char *text)
{
    const char *const *names = input.device == DEVICE_PAD ? buttons : keys;
    for (int i = 0; i < 2 && names[i]; i++, x += 31.0f)
        parts_prompt(names[i], names[i], x + 14.0f, y, 28.0f);
    x += 5.0f;
    return x + draw_text(FONT_TEXT, 16.0f, x, y + 5.3f, ALIGN_LEFT, draw_color("#b9c2d6", 1.0f), text) + 20.0f;
}
