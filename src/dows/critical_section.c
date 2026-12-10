#include "windows.h"
#include <winternl.h>

#include "ntstatus.h"

extern NTSTATUS WINAPI RtlEnterCriticalSection( RTL_CRITICAL_SECTION *crit );
void        WINAPI EnterCriticalSection(CRITICAL_SECTION *lpCrit)
{
    return (void) RtlEnterCriticalSection(lpCrit);
}

extern NTSTATUS WINAPI RtlLeaveCriticalSection( RTL_CRITICAL_SECTION *crit );
void        WINAPI LeaveCriticalSection(CRITICAL_SECTION *lpCrit)
{
    return (void) RtlLeaveCriticalSection(lpCrit);
}

extern NTSTATUS WINAPI RtlDeleteCriticalSection( RTL_CRITICAL_SECTION *crit );
void        WINAPI DeleteCriticalSection(CRITICAL_SECTION *lpCrit)
{
    return (void) RtlDeleteCriticalSection(lpCrit);
}

WINBASEAPI VOID        WINAPI ReleaseSRWLockExclusive(PSRWLOCK ptr)
{
    return (void) RtlReleaseSRWLockExclusive(ptr);
}

WINBASEAPI VOID        WINAPI ReleaseSRWLockShared(PSRWLOCK ptr)
{
    return (void) RtlReleaseSRWLockShared(ptr);
}

WINBASEAPI VOID        WINAPI AcquireSRWLockExclusive(PSRWLOCK ptr)
{
    return (void) RtlAcquireSRWLockExclusive(ptr);
}

WINBASEAPI VOID        WINAPI InitializeSRWLock(PSRWLOCK ptr)
{
    return (void) RtlInitializeSRWLock(ptr);
}

WINBASEAPI VOID        WINAPI AcquireSRWLockShared(PSRWLOCK ptr)
{
    return (void) RtlAcquireSRWLockShared(ptr);
}

WINBASEAPI void        WINAPI InitializeCriticalSection(CRITICAL_SECTION *lpCrit)
{
    return (void) RtlInitializeCriticalSection( lpCrit );
}
