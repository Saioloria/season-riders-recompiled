#include "ribbon.h"

#include "artwork.h"
#include "draw.h"
#include "pictures.h"

#define HOOK (-46.0f)
#define REACH 126.0f
#define MEDAL 118.0f
#define HIDDEN 7.0f
#define WIDTH 200.0f
#define HEIGHT 210.0f
#define KNOT 166.0f
#define START (-330.0f)
#define STEPS 4

static texture_t cloth, seam;
static struct {
    float angle, turn, medal, spin, height, fall;
} swing = {.height = START};

bool ribbon_start(void)
{
    picture_t pictures[] = {{"ribbon.png", &cloth}, {"ribbon-line.png", &seam}};
    return pictures_load(pictures, SDL_arraysize(pictures));
}

void ribbon_drop(void)
{
    swing.angle = 0.16f;
    swing.turn = 0.9f;
    swing.medal = 0.10f;
    swing.spin = 0.0f;
    swing.height = START;
    swing.fall = 0.0f;
}

void ribbon_update(float seconds, bool calm)
{
    float step = seconds / STEPS;
    if (calm) {
        SDL_zero(swing);
        return;
    }
    for (int i = 0; i < STEPS; i++) {
        float ribbon = -19.0f * SDL_sinf(swing.angle) - 1.5f * swing.turn;
        float medal = -95.0f * SDL_sinf(swing.medal - swing.angle) - 2.6f * (swing.spin - swing.turn);
        float height = -120.0f * swing.height - 18.0f * swing.fall;
        swing.turn += ribbon * step;
        swing.angle += swing.turn * step;
        swing.spin += medal * step;
        swing.medal += swing.spin * step;
        swing.fall += height * step;
        swing.height += swing.fall * step;
    }
}

void ribbon_draw(int game, SDL_FPoint place, SDL_FColor color)
{
    const artwork_t *art = &artworks[game];
    const SDL_FColor white = {1, 1, 1, color.a};
    SDL_FPoint knot = {place.x - SDL_sinf(swing.angle) * REACH, place.y + HOOK + SDL_cosf(swing.angle) * REACH + swing.height};
    SDL_FRect band = {knot.x - WIDTH / 2, knot.y - KNOT, WIDTH, HEIGHT};
    SDL_FRect medal = {knot.x - art->tip.x * MEDAL, knot.y - HIDDEN - art->tip.y * MEDAL, MEDAL, MEDAL};
    draw_turned(&cloth, band, knot, swing.angle, color);
    draw_turned(&seam, band, knot, swing.angle, white);
    draw_turned(&art->medal, medal, knot, swing.medal, white);
}
