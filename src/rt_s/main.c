#include "mbstring.h"

int CDECL memcpy_s(void *dest, size_t numberOfElements, const void *src, size_t count)
{
    if(!count)
        return 0;

    if (dest == NULL) return -1;
    if (src == NULL)
    {
        memset(dest, 0, numberOfElements);
        return -1;
    }
    if (count > numberOfElements)
    {
        memset(dest, 0, numberOfElements);
        return -1;
    }

    memmove(dest, src, count);
    return 0;
}

INT CDECL wcscat_s(wchar_t* dst, size_t elem, const wchar_t* src)
{
    wchar_t* ptr = dst;

    if (!dst || elem == 0) return -1;
    if (!src)
    {
        dst[0] = '\0';
        return -1;
    }

    /* seek to end of dst string (or elem if no end of string is found */
    while (ptr < dst + elem && *ptr != '\0') ptr++;
    while (ptr < dst + elem)
    {
        if ((*ptr++ = *src++) == '\0') return 0;
    }
    /* not enough space */
    dst[0] = '\0';
    return -1;
}

int CDECL wmemcpy_s(wchar_t *dest, size_t numberOfElements,
        const wchar_t *src, size_t count)
{
    if (!count)
        return 0;

    if (dest == NULL) return -1;

    if (src == NULL) {
        memset(dest, 0, numberOfElements*sizeof(wchar_t));
        return -1;
    }
    if (count > numberOfElements) {
        memset(dest, 0, numberOfElements*sizeof(wchar_t));
        return -1;
    }

    memmove(dest, src, sizeof(wchar_t)*count);
    return 0;
}

int CDECL memmove_s(void *dest, size_t numberOfElements, const void *src, size_t count)
{
    if(!count)
        return 0;

    if (dest == NULL) return -1;
    if (src == NULL) return -1;
    if (count > numberOfElements) return -1;

    memmove(dest, src, count);
    return 0;
}

int CDECL strcpy_s( char* dst, size_t elem, const char* src )
{
    size_t i;
    if (dst == NULL) return -1;
    if (elem == 0) return -1;
    if (src == NULL)
    {
        dst[0] = '\0';
        return -1;
    }

    for(i = 0; i < elem; i++)
    {
        if((dst[i] = src[i]) == '\0') return 0;
    }
    dst[0] = '\0';
    return -1;
}

int CDECL wcscpy_s( wchar_t *dst, size_t len, const wchar_t *src )
{
    size_t i;

    if (!dst || !len) return -1;
    if (!src)
    {
        *dst = 0;
        return -1;
    }

    for (i = 0; i < len; i++) if (!(dst[i] = src[i])) return 0;
    *dst = 0;
    return -1;
}

int __cdecl strncpy_s( char *dst, size_t elem, const char *src, size_t count )
{
    char *p = dst;
    BOOL truncate = (count == _TRUNCATE);

    if (!count)
    {
        if (dst && elem) *dst = 0;
        return 0;
    }

    if (dst == NULL) return -1;
    if (elem == 0) return -1;
    if (src == NULL)
    {
        *dst = 0;
        return -1;
    }

    while (elem && count && *src)
    {
        *p++ = *src++;
        elem--;
        count--;
    }
    if (!elem && truncate)
    {
        *(p-1) = 0;
        return STRUNCATE;
    }
    else if (!elem)
    {
        *dst = 0;
        return ERANGE;
    }
    *p = 0;
    return 0;
}

int CDECL strncpy_s( char *dst, size_t elem, const char *src, size_t count )
{
    char *p = dst;
    BOOL truncate = (count == _TRUNCATE);

    if (!count)
    {
        if (dst && elem) *dst = 0;
        return 0;
    }

    if (dst == NULL) return -1;
    if (elem == 0) return -1;
    if (src == NULL)
    {
        *dst = 0;
        return -1;
    }

    while (elem && count && *src)
    {
        *p++ = *src++;
        elem--;
        count--;
    }
    if (!elem && truncate)
    {
        *(p-1) = 0;
        return STRUNCATE;
    }
    else if (!elem)
    {
        *dst = 0;
        return ERANGE;
    }
    *p = 0;
    return 0;
}

int CDECL wcsncpy_s( wchar_t *dst, size_t elem, const wchar_t *src, size_t count )
{
    WCHAR *p = dst;
    BOOL truncate = (count == _TRUNCATE);

    if (!count)
    {
        if (dst && elem) *dst = 0;
        return 0;
    }

    if (dst == NULL) return -1;
    if (elem == 0) return -1;
    if (src == NULL)
    {
        *dst = 0;
        return EINVAL;
    }

    while (elem && count && *src)
    {
        *p++ = *src++;
        elem--;
        count--;
    }
    if (!elem && truncate)
    {
        *(p-1) = 0;
        return STRUNCATE;
    }
    else if (!elem)
    {
        *dst = 0;
        return ERANGE;
    }
    *p = 0;
    return 0;
}

int CDECL strcat_s( char* dst, size_t elem, const char* src )
{
    size_t i, j;
    if (dst == NULL) return -1;
    if (elem == 0) return -1;
    if (src == NULL)
    {
        dst[0] = '\0';
        return EINVAL;
    }

    for(i = 0; i < elem; i++)
    {
        if(dst[i] == '\0')
        {
            for(j = 0; (j + i) < elem; j++)
            {
                if((dst[j + i] = src[j]) == '\0') return 0;
            }
        }
    }

    dst[0] = '\0';
    return ERANGE;
}