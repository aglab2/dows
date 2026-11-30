#include "windows.h"

#include <stdlib.h>

PVOID WINAPI RtlAllocateHeap(PVOID HeapHandle, ULONG Flags, SIZE_T Size)
{
    void* buf = malloc(Size);

    if (Flags & HEAP_ZERO_MEMORY)
    {
        memset(buf, 0, Size);
    }

    return buf;
}

BOOLEAN WINAPI RtlFreeHeap(PVOID HeapHandle, ULONG Flags, PVOID Address)
{
    free(Address);
    return TRUE;
}

BOOL        WINAPI HeapFree(HANDLE hHeap, DWORD dwFlags, LPVOID lpMem)
{
    return RtlFreeHeap(hHeap, dwFlags, lpMem);
}

LPVOID      WINAPI HeapAlloc(HANDLE hHeap, DWORD dwFlags, SIZE_T dwBytes)
{
    return RtlAllocateHeap(hHeap, dwFlags, dwBytes);
}
