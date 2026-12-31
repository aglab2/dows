#pragma once

#include <stdlib.h>
#include <malloc/malloc.h>

#ifdef __cplusplus
extern "C" {
#endif

static inline size_t malloc_usable_size( const void *ptr )
{
    return malloc_size( ptr );
}

static inline void *memalign( size_t alignment, size_t size )
{
    void *ptr;
    if (alignment < sizeof(void *)) alignment = sizeof(void *);
    return posix_memalign( &ptr, alignment, size ) ? NULL : ptr;
}

#ifdef __cplusplus
}
#endif
