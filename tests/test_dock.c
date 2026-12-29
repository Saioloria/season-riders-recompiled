#include <stdio.h>

#include "dock.h"
#include "log.h"
#include "settings.h"

static int failures;

void log_line(const char *format, ...)
{
    (void)format;
}

static void expect(const char *what, bool right)
{
    if (right)
        return;
    printf("wrong: %s\n", what);
    failures++;
}

static bool stays(dock_t *dock, Uint64 from, Uint64 until, float distance, bool half, bool reacts)
{
    bool open = false;
    for (Uint64 now = from; now <= until; now += 10)
        open = dock_step(dock, now, distance, half, reacts);
    return open;
}

int main(void)
{
    dock_t dock = {0};
    expect("a short touch of the edge does nothing", !stays(&dock, 1000, 1500, 0.0f, false, true));
    expect("leaving the edge starts again", !stays(&dock, 1510, 1520, 50.0f, false, true) && !stays(&dock, 1530, 2200, 0.0f, false, true));
    expect("staying at the edge brings the Dock", stays(&dock, 2210, 2400, 0.0f, false, true));
    expect("it stays while the pointer is on the Dock", stays(&dock, 2410, 9000, 90.0f, false, true));
    expect("it goes after the pointer has left", stays(&dock, 9010, 9500, 400.0f, false, true) && !stays(&dock, 9510, 9800, 400.0f, false, true));
    expect("half fullscreen reacts at once", stays(&dock, 10000, 10200, 1.0f, true, false));
    dock = (dock_t){0};
    expect("it can be switched off", !stays(&dock, 20000, 30000, 0.0f, false, false));
    printf("%d failures\n", failures);
    return failures != 0;
}
