#include "windows.h"

#include <malloc.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <map>
#include <memory>
#include <mutex>

extern "C" PVOID WINAPI RtlAllocateHeap(PVOID HeapHandle, ULONG Flags, SIZE_T Size)
{
    void* buf = malloc(Size);

    if (Flags & HEAP_ZERO_MEMORY)
    {
        memset(buf, 0, malloc_usable_size(buf));
    }

    return buf;
}

extern "C" BOOLEAN WINAPI RtlFreeHeap(PVOID HeapHandle, ULONG Flags, PVOID Address)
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

struct mem_handle
{
    void* data;
    SIZE_T size;
    UINT lock;
};

#define MEM_HANDLE_TAG 2

static std::map<void*, std::unique_ptr<mem_handle>> mem_handles;
static std::mutex  mem_handles_mutex;

static inline int mem_is_handle(const void* h)
{
    return ((uintptr_t) h & MEM_HANDLE_TAG) != 0;
}

static inline struct mem_handle* mem_to_header(const void* h)
{
    return (struct mem_handle*) ((uintptr_t) h & ~(uintptr_t) MEM_HANDLE_TAG);
}

static inline void* header_to_mem(struct mem_handle* ptr)
{
    return (void*) ((uintptr_t) ptr | MEM_HANDLE_TAG);
}

static void* mem_alloc(UINT flags, SIZE_T size)
{
    if (flags & GMEM_MOVEABLE)
    {
        auto hdr = std::make_unique<mem_handle>();

        /* never keep a NULL data pointer, so GlobalLock() of an empty block works */
        hdr->data = malloc(size ? size : 1);

        if (flags & GMEM_ZEROINIT)
            memset(hdr->data, 0, malloc_usable_size(hdr->data));

        hdr->size = size;
        hdr->lock = 0;

        std::lock_guard lck(mem_handles_mutex);
        auto ptr = hdr.get();
        mem_handles[hdr->data] = std::move(hdr);

        return header_to_mem(ptr);
    }

    void* buf = malloc(size);
    if (buf && (flags & GMEM_ZEROINIT))
        memset(buf, 0, malloc_usable_size(buf));

    return buf;
}

static void mem_free(void* h)
{
    if (!mem_is_handle(h))
    {
        free(h);
        return;
    }

    struct mem_handle* hdr = mem_to_header(h);

    std::lock_guard lck(mem_handles_mutex);
    free(hdr->data);
    mem_handles.erase(hdr->data);
}

static void* mem_lock(void* h)
{
    if (!mem_is_handle(h))
        return h;

    struct mem_handle* hdr = mem_to_header(h);

    std::lock_guard lck(mem_handles_mutex);
    if (hdr->lock < GMEM_LOCKCOUNT)
        hdr->lock++;
    return hdr->data;
}

static BOOL mem_unlock(void* h)
{
    if (!mem_is_handle(h))
        return FALSE;

    struct mem_handle* hdr = mem_to_header(h);

    std::lock_guard lck(mem_handles_mutex);
    if (!hdr->lock)
        return FALSE;

    return --hdr->lock != 0;
}

static SIZE_T mem_size(void* h)
{
    if (!h)
        return 0;

    if (mem_is_handle(h))
    {
        std::lock_guard lck(mem_handles_mutex);
        return mem_to_header(h)->size;
    }

    return malloc_usable_size(h);
}

static UINT mem_flags(void* h)
{
    if (mem_is_handle(h))
    {
        std::lock_guard lck(mem_handles_mutex);
        return mem_to_header(h)->lock;
    }
    return 0;
}

/* realloc a plain malloc() block, optionally zeroing the added part. On failure returns NULL and leaves ptr valid. */
static void* realloc_fixed(void* ptr, SIZE_T size, int zero)
{
    const size_t usize = ptr ? malloc_usable_size(ptr) : 0;
    char* newptr = (char*) realloc(ptr, size ? size : 1);
    if (!newptr)
        return NULL;

    if (zero)
    {
        const size_t from = size < usize ? size : usize;
        memset(newptr + from, 0, malloc_usable_size(newptr) - from);
    }

    return newptr;
}

static void* mem_realloc(void* h, SIZE_T size, UINT flags)
{
    if (!h)
        return NULL;

    /* only flags change, the memory stays as it is */
    if (flags & GMEM_MODIFY)
        return h;

    if (!mem_is_handle(h))
        return realloc_fixed(h, size, flags & GMEM_ZEROINIT);

    std::lock_guard lck(mem_handles_mutex);

    struct mem_handle* hdr = mem_to_header(h);
    void* data = realloc(hdr->data, size ? size : 1);
    if (!data)
        return NULL;

    if ((flags & GMEM_ZEROINIT) && size > hdr->size)
        memset((char*) data + hdr->size, 0, size - hdr->size);

    void* key = hdr->data;
    hdr->data = data;
    hdr->size = size;

    auto node = mem_handles.extract(key);
    node.key() = data;
    mem_handles.insert(std::move(node));

    return h;
}

static void* mem_handle_from_pointer(void* ptr)
{
    if (!ptr || mem_is_handle(ptr))
        return ptr;

    std::lock_guard lck(mem_handles_mutex);
    auto it = mem_handles.find(ptr);
    if (it == mem_handles.end())
        return ptr;

    return header_to_mem(it->second.get());
}

HGLOBAL     WINAPI GlobalAlloc(UINT flags, SIZE_T dwBytes)  { return mem_alloc(flags, dwBytes); }
HGLOBAL     WINAPI GlobalFree(HGLOBAL hMem)                 { mem_free(hMem); return NULL; }
LPVOID      WINAPI GlobalLock(HGLOBAL hMem)                 { return mem_lock(hMem); }
BOOL        WINAPI GlobalUnlock(HGLOBAL hMem)               { return mem_unlock(hMem); }
SIZE_T      WINAPI GlobalSize(HGLOBAL hMem)                 { return mem_size(hMem); }
UINT        WINAPI GlobalFlags(HGLOBAL hMem)                { return mem_flags(hMem); }
HGLOBAL     WINAPI GlobalHandle(LPCVOID pMem)               { return mem_handle_from_pointer((void*) pMem); }
HGLOBAL     WINAPI GlobalReAlloc(HGLOBAL h, SIZE_T size, UINT flags) { return mem_realloc(h, size, flags); }

HLOCAL      WINAPI LocalAlloc(UINT flags, SIZE_T sz)        { return mem_alloc(flags, sz); }
HLOCAL      WINAPI LocalFree(HLOCAL mem)                    { mem_free(mem); return NULL; }
LPVOID      WINAPI LocalLock(HLOCAL hMem)                   { return mem_lock(hMem); }
BOOL        WINAPI LocalUnlock(HLOCAL h)                    { return mem_unlock(h); }
SIZE_T      WINAPI LocalSize(HLOCAL ptr)                    { return mem_size(ptr); }
UINT        WINAPI LocalFlags(HLOCAL h)                     { return mem_flags(h); }
HLOCAL      WINAPI LocalHandle(LPCVOID pMem)                { return mem_handle_from_pointer((void*) pMem); }
HLOCAL      WINAPI LocalReAlloc(HLOCAL h, SIZE_T size, UINT flags) { return mem_realloc(h, size, flags); }

LPVOID      WINAPI HeapReAlloc(HANDLE hM, DWORD flags, LPVOID ptr, SIZE_T size)
{
    return realloc_fixed(ptr, size, flags & HEAP_ZERO_MEMORY);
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
