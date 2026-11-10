#include <pthread.h>
#include "windows.h"

_Static_assert(sizeof(pthread_mutex_t) <= sizeof(CRITICAL_SECTION),
               "pthread_mutex_t is larger than CRITICAL_SECTION");

void        WINAPI EnterCriticalSection(CRITICAL_SECTION *lpCrit)
{
    pthread_mutex_lock((pthread_mutex_t *)lpCrit);
}

void        WINAPI LeaveCriticalSection(CRITICAL_SECTION *lpCrit)
{
    pthread_mutex_unlock((pthread_mutex_t *)lpCrit);
}

void        WINAPI DeleteCriticalSection(CRITICAL_SECTION *lpCrit)
{
    pthread_mutex_destroy((pthread_mutex_t *)lpCrit);
}

WINBASEAPI BOOL        WINAPI InitializeCriticalSectionEx(CRITICAL_SECTION *lpCrit, DWORD dwSpinCount, DWORD Flags)
{
    pthread_mutex_init((pthread_mutex_t *)lpCrit, NULL);
    return TRUE;
}

WINBASEAPI BOOL        WINAPI InitializeCriticalSectionAndSpinCount(CRITICAL_SECTION *lpCrit, DWORD dwSpinCount)
{
    pthread_mutex_init((pthread_mutex_t *)lpCrit, NULL);
    return TRUE;
}
