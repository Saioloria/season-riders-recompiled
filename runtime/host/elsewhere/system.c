#ifndef _WIN32
#include <SDL3/SDL.h>
#include <windows.h>

#include "unicode.h"

static SDL_Mutex *mutex_of(CRITICAL_SECTION *section)
{
    return (SDL_Mutex *)section->LockSemaphore;
}

void WINAPI InitializeCriticalSection(CRITICAL_SECTION *section)
{
    section->LockSemaphore = (HANDLE)SDL_CreateMutex();
}

BOOL WINAPI InitializeCriticalSectionAndSpinCount(CRITICAL_SECTION *section, DWORD count)
{
    (void)count;
    InitializeCriticalSection(section);
    return section->LockSemaphore != NULL;
}

void WINAPI EnterCriticalSection(CRITICAL_SECTION *section)
{
    SDL_LockMutex(mutex_of(section));
}

void WINAPI LeaveCriticalSection(CRITICAL_SECTION *section)
{
    SDL_UnlockMutex(mutex_of(section));
}

static SDL_RWLock *lock_of(SRWLOCK *lock)
{
    SDL_RWLock *found = SDL_GetAtomicPointer((void **)&lock->Ptr);
    if (found)
        return found;
    SDL_RWLock *made = SDL_CreateRWLock();
    if (SDL_CompareAndSwapAtomicPointer((void **)&lock->Ptr, NULL, made))
        return made;
    SDL_DestroyRWLock(made);
    return SDL_GetAtomicPointer((void **)&lock->Ptr);
}

void WINAPI AcquireSRWLockExclusive(SRWLOCK *lock)
{
    SDL_LockRWLockForWriting(lock_of(lock));
}

void WINAPI ReleaseSRWLockExclusive(SRWLOCK *lock)
{
    SDL_UnlockRWLock(lock_of(lock));
}

void WINAPI AcquireSRWLockShared(SRWLOCK *lock)
{
    SDL_LockRWLockForReading(lock_of(lock));
}

void WINAPI ReleaseSRWLockShared(SRWLOCK *lock)
{
    SDL_UnlockRWLock(lock_of(lock));
}

DWORD WINAPI GetTickCount(void)
{
    return (DWORD)SDL_GetTicks();
}

ULONGLONG WINAPI GetTickCount64(void)
{
    return SDL_GetTicks();
}

BOOL WINAPI QueryPerformanceCounter(LARGE_INTEGER *count)
{
    count->QuadPart = (LONGLONG)SDL_GetPerformanceCounter();
    return TRUE;
}

BOOL WINAPI QueryPerformanceFrequency(LARGE_INTEGER *frequency)
{
    frequency->QuadPart = (LONGLONG)SDL_GetPerformanceFrequency();
    return TRUE;
}

void WINAPI Sleep(DWORD milliseconds)
{
    SDL_Delay(milliseconds);
}

BOOL WINAPI PtInRect(const RECT *area, POINT point)
{
    return point.x >= area->left && point.x < area->right && point.y >= area->top && point.y < area->bottom;
}

int WINAPI MultiByteToWideChar(UINT page, DWORD flags, const char *from, int size, WCHAR *to, int room)
{
    (void)page;
    (void)flags;
    return (int)unicode_wide(from, size, room ? (uint16_t *)to : NULL, (uint32_t)room);
}

int WINAPI WideCharToMultiByte(UINT page, DWORD flags, const WCHAR *from, int size, char *to, int room, const char *instead, BOOL *used)
{
    (void)page;
    (void)flags;
    (void)instead;
    if (used)
        *used = FALSE;
    return (int)unicode_narrow((const uint16_t *)from, size, room ? to : NULL, (uint32_t)room);
}
#endif
