#include "repeat.h"

#include <string.h>

#include "engine_info.h"
#include "film.h"
#include "guest.h"
#include "log.h"
#include "native32.h"
#include "win32hle.h"

#define SEED 2007
#define FIRST 0x1000
#define LAST 0x200000
#define NOTHING 0x100

static const uint16_t set_seed[] = {0xE8, NOTHING, NOTHING, NOTHING, NOTHING, 0x8B, 0x4C, 0x24, 0x04, 0x89, 0x48, 0x14, 0xC3, 0xE8, NOTHING, NOTHING, NOTHING, NOTHING, 0x8B, 0x48, 0x14, 0x69, 0xC9, 0xFD, 0x43, 0x03, 0x00};

static uint32_t find_code(void)
{
    const size_t length = sizeof set_seed / sizeof set_seed[0];
    for (uint32_t at = engine_info.image_base + FIRST; at < engine_info.image_base + LAST; at++) {
        const uint8_t *bytes = guest_pointer(at);
        size_t same = 0;
        while (same < length && (set_seed[same] == NOTHING || set_seed[same] == bytes[same]))
            same++;
        if (same == length)
            return at;
    }
    return 0;
}

void repeat_from_here(void)
{
    uint32_t code = find_code(), seed = SEED;
    if (!code) {
        log_line("repeatable: the random numbers of the game were not found");
        return;
    }
    mach_enter();
    native32_call_guest(code, 1, &seed);
    g_esp += sizeof seed;
    mach_leave();
    film_count_from_here();
    log_line("repeatable: from here on, seed set at %08X", code);
}
