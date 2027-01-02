#include "rider.h"

#include <math.h>
#include <string.h>

#include "film.h"
#include "guest.h"
#include "log.h"
#include "native32.h"
#include "options.h"
#include "view.h"

#define SEEN 200
#define SADDLE_LOW 1.0f
#define SADDLE_HIGH 2.6f

static uint32_t rider, kind, seen;

void rider_seen(uint32_t object)
{
    rider = object;
    kind = MEM32(object);
    seen = film_ticks();
}

bool rider_changed_place(void)
{
    static uint32_t who;
    static float last[3];
    float place[3];
    if (options.original || !rider || film_ticks() - seen > SEEN || !guest_readable(rider, sizeof kind) || MEM32(rider) != kind) {
        who = 0;
        return false;
    }
    view_place(rider, place);
    float up = fabsf(place[1] - last[1]), aside = hypotf(place[0] - last[0], place[2] - last[2]);
    bool changed = who == rider && up > SADDLE_LOW && up < SADDLE_HIGH && aside < SADDLE_HIGH;
    who = rider;
    if (changed && (options.seconds || options.watch[0]))
        log_line("picture: held, the rider changes from %s", place[1] < last[1] ? "the horse to the ground" : "the ground to the horse");
    memcpy(last, place, sizeof last);
    return changed;
}
