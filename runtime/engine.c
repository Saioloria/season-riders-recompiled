#include "engine.h"

#include <string.h>
#include <windows.h>

#include "engine_info.h"
#include "log.h"
#include "native32.h"
#include "options.h"
#include "pad_state.h"

#define WORLD_TIMEOUT 200
#define WORLD_LEFT 1000
#define MOUNT_DELAY 3000
#define METHOD_MESSAGE 0x08
#define METHOD_EVENT 0x90
#define EVENT_BUTTON_CLICK 0x2914
#define MESSAGE_ENTER_TRANSPORT 0x44B7

static char queued[256];
static request_t queued_request;
static volatile LONG waiting;

uint32_t engine_find(const char *path)
{
    if (!engine_info.engine_object || !engine_info.find_object || !MEM32(engine_info.engine_object))
        return 0;
    uint32_t arguments[3] = {(uint32_t)(uintptr_t)path, 0, 0};
    mach_enter();
    g_ecx = MEM32(engine_info.engine_object);
    native32_call_guest(engine_info.find_object, 3, arguments);
    uint32_t object = g_eax;
    mach_leave();
    return object;
}

static uint32_t call_method(uint32_t object, uint32_t method, uint32_t first, uint32_t second, uint32_t third)
{
    uint32_t arguments[3] = {first, second, third};
    mach_enter();
    g_ecx = object;
    native32_call_guest(MEM32(MEM32(object) + method), 3, arguments);
    uint32_t result = g_eax;
    mach_leave();
    return result;
}

uint32_t engine_message(uint32_t object, uint32_t message, uint32_t first, uint32_t second)
{
    return call_method(object, METHOD_MESSAGE, message, first, second);
}

bool engine_event(const char *path, uint32_t event)
{
    uint32_t object = engine_find(path);
    if (object)
        call_method(object, METHOD_EVENT, event, 0, 0);
    return object != 0;
}

void engine_queue(request_t request, const char *path)
{
    strcpy_s(queued, sizeof queued, path);
    queued_request = request;
    InterlockedExchange(&waiting, 1);
}

static bool mount(void)
{
    uint32_t player = engine_find("global/Player"), horse = engine_find("global/Horse");
    if (player && horse)
        engine_message(player, MESSAGE_ENTER_TRANSPORT, (uint32_t)(uintptr_t)&horse, 0);
    return player && horse;
}

static void ride_when_ready(void)
{
    static DWORD since;
    static bool done;
    DWORD now = GetTickCount();
    DWORD away = now - pad_state.world_seen;
    if (away > WORLD_LEFT)
        done = false;
    if (away > WORLD_TIMEOUT)
        since = 0;
    else if (!since)
        since = now;
    if (done || !since || now - since < MOUNT_DELAY)
        return;
    done = true;
    if (now - pad_state.ridden_seen > MOUNT_DELAY)
        engine_queue(REQUEST_MOUNT, "");
}

void engine_run_queue(void)
{
    if (options.ride)
        ride_when_ready();
    if (!InterlockedExchange(&waiting, 0))
        return;
    bool done = queued_request == REQUEST_MOUNT ? mount() : engine_event(queued, EVENT_BUTTON_CLICK);
    log_line("%s %s: %s", queued_request == REQUEST_MOUNT ? "mount" : "click on", queued,
             done ? "done" : "there is no such object");
}
