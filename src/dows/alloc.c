#include "windows.h"

#include <malloc.h>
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

BOOL        WINAPI GlobalUnlock(HGLOBAL hMem)
{
    return 0;
}

HGLOBAL     WINAPI GlobalFree(HGLOBAL hMem)
{
    free((void*) hMem);
    return NULL;
}

LPVOID      WINAPI GlobalLock(HGLOBAL hMem)
{
    return (LPVOID) hMem;
}

SIZE_T      WINAPI GlobalSize(HGLOBAL hMem)
{
    return malloc_usable_size(hMem);
}

HGLOBAL     WINAPI GlobalAlloc(UINT flag,SIZE_T dwBytes)
{
    void* buf = malloc(dwBytes);
    if (flag & GMEM_ZEROINIT)
    {
        memset(buf, 0, dwBytes);
    }

    return (HGLOBAL) buf;
}

HGLOBAL     WINAPI GlobalReAlloc(HGLOBAL ptr, SIZE_T size, UINT flags)
{
    if (!(flags & GMEM_ZEROINIT))
        return realloc(ptr, size);

    const size_t usize = malloc_usable_size(ptr);
    char* newptr = (char*) realloc(ptr, size);
    if (newptr == ptr)
        return ptr;

    size_t newusize = malloc_usable_size(newptr);
    if (newusize > usize)
        memset(newptr + usize, 0, newusize - usize);

    return newptr;
}

HLOCAL WINAPI LocalReAlloc(HLOCAL ptr, SIZE_T size, UINT flags)
{
    if (!(flags & LMEM_ZEROINIT))
        return realloc(ptr, size);

    const size_t usize = malloc_usable_size(ptr);
    char* newptr = (char*) realloc(ptr, size);
    if (newptr == ptr)
        return ptr;

    size_t newusize = malloc_usable_size(newptr);
    if (newusize > usize)
        memset(newptr + usize, 0, newusize - usize);

    return newptr;
}

SIZE_T      WINAPI LocalSize(HLOCAL ptr)
{
    return malloc_usable_size(ptr);
}

LPVOID      WINAPI LocalLock(HLOCAL hMem)
{
    return hMem;
}

BOOL        WINAPI LocalUnlock(HLOCAL h)
{
    return 0;
}

HLOCAL      WINAPI LocalFree(HLOCAL mem)
{
    free(mem);
    return NULL;
}

HLOCAL      WINAPI LocalAlloc(UINT flags, SIZE_T sz)
{
    void* ptr = malloc(sz);
    if (flags & LMEM_ZEROINIT)
        memset(ptr, 0, malloc_usable_size(ptr));

    return ptr;
}

LPVOID      WINAPI HeapReAlloc(HANDLE hM, DWORD flags, LPVOID ptr, SIZE_T size)
{
    if (!(flags & LMEM_ZEROINIT))
        return realloc(ptr, size);

    const size_t usize = malloc_usable_size(ptr);
    char* newptr = (char*) realloc(ptr, size);
    if (newptr == ptr)
        return ptr;

    size_t newusize = malloc_usable_size(newptr);
    if (newusize > usize)
        memset(newptr + usize, 0, newusize - usize);

    return newptr;
}

LPVOID WINAPI CoTaskMemAlloc(SIZE_T size)
{
    return malloc(size);
}

void WINAPI CoTaskMemFree(LPVOID ptr)
{
    return free(ptr);
}

LPVOID WINAPI CoTaskMemRealloc(LPVOID ptr, SIZE_T size)
{
    return realloc(ptr, size);
}

BOOL WINAPI HeapValidate(HANDLE HeapHandle, DWORD Flags, LPCVOID HeapInformation)
{
    return TRUE;
}

SIZE_T WINAPI HeapSize(HANDLE hHeap, DWORD dwFlags, LPCVOID lpMem)
{
    return 0; // malloc_usable_size(lpMem);
}

void * MIDL_user_allocate(SIZE_T size)
{
    return malloc(size);
}

void MIDL_user_free(void *p)
{
    free(p);
}
