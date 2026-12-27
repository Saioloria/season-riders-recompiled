#include "computer.h"

#include <stdio.h>
#ifdef _WIN32
#include <windows.h>
#include <psapi.h>

double computer_time_used(void)
{
    FILETIME created, ended, kernel, user;
    if (!GetProcessTimes(GetCurrentProcess(), &created, &ended, &kernel, &user))
        return 0.0;
    return (double)(((ULONGLONG)kernel.dwHighDateTime << 32 | kernel.dwLowDateTime) + ((ULONGLONG)user.dwHighDateTime << 32 | user.dwLowDateTime)) / 10000.0;
}

double computer_memory_used(void)
{
    PROCESS_MEMORY_COUNTERS counters = {.cb = sizeof counters};
    return GetProcessMemoryInfo(GetCurrentProcess(), &counters, sizeof counters) ? (double)counters.PagefileUsage / 1048576.0 : 0.0;
}
#else
#include <sys/resource.h>
#include <unistd.h>

double computer_time_used(void)
{
    struct rusage used;
    if (getrusage(RUSAGE_SELF, &used))
        return 0.0;
    return (double)(used.ru_utime.tv_sec + used.ru_stime.tv_sec) * 1000.0 + (double)(used.ru_utime.tv_usec + used.ru_stime.tv_usec) / 1000.0;
}

double computer_memory_used(void)
{
    unsigned long all = 0, resident = 0;
    FILE *file = fopen("/proc/self/statm", "r");
    if (file && fscanf(file, "%lu %lu", &all, &resident) != 2)
        resident = 0;
    if (file)
        fclose(file);
    if (resident)
        return (double)resident * (double)sysconf(_SC_PAGESIZE) / 1048576.0;
    struct rusage used;
    return getrusage(RUSAGE_SELF, &used) ? 0.0 : (double)used.ru_maxrss / 1048576.0;
}
#endif
