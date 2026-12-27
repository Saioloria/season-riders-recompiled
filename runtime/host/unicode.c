#include "unicode.h"

#include <SDL3/SDL.h>
#include <string.h>

uint32_t unicode_wide(const char *from, int size, uint16_t *to, uint32_t room)
{
    size_t left = size < 0 ? strlen(from) + 1 : (size_t)size;
    uint32_t used = 0;
    while (left) {
        Uint32 letter = SDL_StepUTF8(&from, &left);
        int parts = letter > 0xFFFF ? 2 : 1;
        if (to && used + (uint32_t)parts > room)
            return 0;
        if (to && parts == 1)
            to[used] = (uint16_t)letter;
        if (to && parts == 2) {
            to[used] = (uint16_t)(0xD800 + ((letter - 0x10000) >> 10));
            to[used + 1] = (uint16_t)(0xDC00 + (letter & 0x3FF));
        }
        used += (uint32_t)parts;
        if (!letter && size < 0)
            break;
        if (!letter && left) {
            from++;
            left--;
        }
    }
    return used;
}

uint32_t unicode_narrow(const uint16_t *from, int size, char *to, uint32_t room)
{
    uint32_t used = 0;
    for (int i = 0; size < 0 || i < size; i++) {
        char bytes[4];
        Uint32 letter = from[i];
        if (letter >= 0xD800 && letter < 0xDC00)
            letter = 0x10000 + ((letter - 0xD800) << 10) + (from[++i] & 0x3FFu);
        uint32_t length = letter ? (uint32_t)(SDL_UCS4ToUTF8(letter, bytes) - bytes) : 1;
        if (!letter)
            bytes[0] = 0;
        if (to && used + length > room)
            return 0;
        if (to)
            memcpy(to + used, bytes, length);
        used += length;
        if (!letter && size < 0)
            break;
    }
    return used;
}
