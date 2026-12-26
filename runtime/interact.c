#include "interact.h"

#include <windows.h>

#include "controls.h"
#include "log.h"
#include "options.h"
#include "pointer.h"
#include "prompts.h"
#include "view.h"

#define COLUMNS 9
#define ROWS 6
#define LEFT 0.18f
#define TOP 0.24f
#define STEP_X 0.08f
#define STEP_Y 0.09f
#define PATIENCE 4
#define ICON_SIZE 40.0f
#define SCREEN_HEIGHT 768.0f
#define PRESS_FRAMES 5
#define NEAR_SIZE 0.75f

static int sample, misses, pressing;
static bool locked;
static float aim_x, aim_y;
static uint32_t target, logged;
static float logged_size;

static void next_sample(const RECT *area)
{
    static const signed char columns[COLUMNS] = {0, -1, 1, -2, 2, -3, 3, -4, 4};
    static const signed char rows[ROWS] = {2, 3, 1, 4, 0, 5};
    sample = (sample + 1) % (COLUMNS * ROWS);
    int column = columns[sample / ROWS] + COLUMNS / 2, row = rows[sample % ROWS];
    aim_x = (LEFT + (float)column * STEP_X) * (float)area->right;
    aim_y = (TOP + (float)row * STEP_Y) * (float)area->bottom;
}

void interact_stop(void)
{
    locked = false;
    target = 0;
    misses = pressing = 0;
    sample = -1;
}

bool interact_update(bool confirm)
{
    RECT area;
    cursor_hit_t hit = view_cursor_hit();
    GetClientRect(pointer_window(), &area);
    if (pressing) {
        pointer_aim(aim_x, aim_y);
        return pressing-- > 2;
    }
    if (hit.object && hit.icon && hit.size > NEAR_SIZE) {
        if (options.seconds && (logged != hit.object || logged_size != hit.size))
            log_line("talk: %s, class %02X, icon %d size %.2f at %.0f %.0f", view_name(hit.object),
                     view_class(hit.object), hit.icon, hit.size, aim_x, aim_y);
        logged = hit.object;
        logged_size = hit.size;
        locked = true;
        target = hit.object;
        misses = 0;
    } else if (locked && ++misses > PATIENCE) {
        interact_stop();
    }
    if (!locked)
        next_sample(&area);
    pointer_aim(aim_x, aim_y);
    if (!locked || misses)
        return false;
    float size = ICON_SIZE * (float)area.bottom / SCREEN_HEIGHT;
    prompts_add(controls_input(CONTROL_CLICK), aim_x, aim_y, size);
    if (confirm)
        pressing = PRESS_FRAMES;
    return false;
}
