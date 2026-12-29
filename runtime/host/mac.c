#include "mac.h"

#ifdef __APPLE__
#include <objc/message.h>
#include <objc/runtime.h>

#define SCROLL_WHEEL 22

extern int CGCursorIsVisible(void);

static id object_of(id object, const char *name)
{
    return ((id(*)(id, SEL))objc_msgSend)(object, sel_registerName(name));
}

static unsigned long number_of(id object, const char *name)
{
    return ((unsigned long (*)(id, SEL))objc_msgSend)(object, sel_registerName(name));
}

static bool answer_of(id object, const char *name)
{
    return ((BOOL(*)(id, SEL))objc_msgSend)(object, sel_registerName(name));
}

bool mac_is_swipe(bool *glides)
{
    id event = object_of(object_of((id)objc_getClass("NSApplication"), "sharedApplication"), "currentEvent");
    *glides = false;
    if (!event || number_of(event, "type") != SCROLL_WHEEL || !answer_of(event, "hasPreciseScrollingDeltas"))
        return false;
    *glides = number_of(event, "momentumPhase") != 0;
    return true;
}

void mac_hide_pointer(bool hidden)
{
    static bool now;
    if (hidden != now)
        object_of((id)objc_getClass("NSCursor"), hidden ? "hide" : "unhide");
    now = hidden;
}

bool mac_shows_pointer(void)
{
    return CGCursorIsVisible() != 0;
}
#endif
