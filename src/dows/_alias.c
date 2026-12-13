#include <windows.h>

#include <winternl.h>

BOOL WINAPI DECLSPEC_HOTPATCH QueryPerformanceCounter( LARGE_INTEGER *counter )
{
    NtQueryPerformanceCounter( counter, NULL );
    return TRUE;
}
