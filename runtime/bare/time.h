#ifndef SR_BARE_TIME_H
#define SR_BARE_TIME_H

typedef long time_t;

struct timespec {
    time_t tv_sec;
    long tv_nsec;
};

#ifdef __APPLE__
#define CLOCK_MONOTONIC 6
#else
#define CLOCK_MONOTONIC 1
#endif

int clock_gettime(int clock, struct timespec *time);

#endif
