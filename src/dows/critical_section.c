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

extern NTSTATUS WINAPI RtlInitializeCriticalSectionEx( RTL_CRITICAL_SECTION *crit, ULONG spincount, ULONG flags );
WINBASEAPI BOOL        WINAPI InitializeCriticalSectionEx(CRITICAL_SECTION *lpCrit, DWORD dwSpinCount, DWORD Flags)
{
    return !RtlInitializeCriticalSectionEx(lpCrit, dwSpinCount, Flags);
}

extern NTSTATUS WINAPI RtlInitializeCriticalSectionAndSpinCount( RTL_CRITICAL_SECTION *crit, ULONG spincount );
WINBASEAPI BOOL        WINAPI InitializeCriticalSectionAndSpinCount(CRITICAL_SECTION *lpCrit, DWORD dwSpinCount)
{
    return !RtlInitializeCriticalSectionAndSpinCount(lpCrit, dwSpinCount);
}
