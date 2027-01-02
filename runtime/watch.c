#include "watch.h"

#include <SDL3/SDL.h>
#include <stdio.h>

#include "film.h"
#include "gamepad.h"
#include "options.h"
#include "pad_state.h"

void watch_camera(const char *who, float angle, const float place[3], const float eye[3])
{
    static FILE *file;
    touchpad_t left, right;
    float stick_x, stick_y, mouse_x, mouse_y;
    if (!options.watch[0])
        return;
    if (!file) {
        file = fopen(options.watch, "w");
        if (!file)
            return;
        fputs("ms;who;angle;height;stick x;stick y;camera x;camera y;behind;pad in use;left down;left x;left y;left pressure;left pressed;right down;right x;right y;right pressure;right pressed;mouse x;mouse y;mouse buttons;place x;place y;place z\n", file);
    }
    gamepad_stick(true, &stick_x, &stick_y);
    gamepad_touchpad(TOUCH_LEFT, &left);
    gamepad_touchpad(TOUCH_RIGHT, &right);
    SDL_MouseButtonFlags buttons = SDL_GetGlobalMouseState(&mouse_x, &mouse_y);
    fprintf(file, "%.1f;%s;%.4f;%.3f;%.3f;%.3f;%.3f;%.3f;%d;%d;%d;%.4f;%.4f;%.4f;%d;%d;%.4f;%.4f;%.4f;%d;%.0f;%.0f;%u;%.1f;%.1f;%.1f\n",
            (double)film_nanoseconds() / 1e6, who, (double)angle, (double)(eye[1] - place[1]), (double)stick_x, (double)stick_y, (double)pad_state.camera_x, (double)pad_state.camera_y,
            pad_state.behind, pad_state.in_use, left.down, (double)left.x, (double)left.y, (double)left.pressure, left.pressed,
            right.down, (double)right.x, (double)right.y, (double)right.pressure, right.pressed, (double)mouse_x, (double)mouse_y, (unsigned)buttons, (double)place[0], (double)place[1], (double)place[2]);
    fflush(file);
}
