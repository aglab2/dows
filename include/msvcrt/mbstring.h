/*
 * Standard I/O definitions.
 *
 * Derived from the mingw header written by Colin Peters.
 * Modified for Wine use by Jon Griffiths and Francois Gouget.
 * This file is in the public domain.
 */
#ifndef __WINE_MBSTRING_H
#define __WINE_MBSTRING_H

#include "corecrt_wstdio.h"
#include <ctype.h>
#include <errno.h>
#include <string.h>
#include <strings.h>
#include <wchar.h>
#include <wctype.h>

#ifdef __cplusplus
extern "C" {
#endif

static inline unsigned char* __cdecl _mbsinc(const unsigned char* str)
{
    return str ? (unsigned char*)(str + 1) : NULL;
}

static inline int __cdecl _ismbcdigit(unsigned int ch) { return isdigit((unsigned char)ch); }
static inline int __cdecl _ismbcspace(unsigned int ch) { return isspace((unsigned char)ch); }
static inline int __cdecl _mbscmp(const unsigned char* a, const unsigned char* b) { return strcmp((const char*)a, (const char*)b); }
static inline int __cdecl _mbsicmp(const unsigned char* a, const unsigned char* b) { return strcasecmp((const char*)a, (const char*)b); }
static inline int __cdecl _stricmp(const char* a, const char* b) { return strcasecmp(a, b); }
static inline int __cdecl _mbscoll(const unsigned char* a, const unsigned char* b) { return strcoll((const char*)a, (const char*)b); }
static inline int __cdecl _mbsicoll(const unsigned char* a, const unsigned char* b) { return strcasecmp((const char*)a, (const char*)b); }
static inline unsigned char* __cdecl _mbsstr(const unsigned char* block, const unsigned char* match) { return (unsigned char*)strstr((const char*)block, (const char*)match); }
static inline unsigned char* __cdecl _mbschr(const unsigned char* block, unsigned int ch) { return (unsigned char*)strchr((const char*)block, (int)ch); }
static inline unsigned char* __cdecl _mbsrchr(const unsigned char* block, unsigned int ch) { return (unsigned char*)strrchr((const char*)block, (int)ch); }
static inline unsigned char* __cdecl _mbspbrk(const unsigned char* block, const unsigned char* set) { return (unsigned char*)strpbrk((const char*)block, (const char*)set); }
static inline size_t __cdecl _mbsspn(const unsigned char* block, const unsigned char* set) { return strspn((const char*)block, (const char*)set); }
static inline size_t __cdecl _mbscspn(const unsigned char* block, const unsigned char* set) { return strcspn((const char*)block, (const char*)set); }
static inline size_t __cdecl _mbclen(const unsigned char* str) { return str ? 1 : 0; }
static inline unsigned char* __cdecl _mbsupr(unsigned char* str)
{
    for (unsigned char* p = str; p && *p; ++p) *p = (unsigned char)toupper(*p);
    return str;
}
static inline unsigned char* __cdecl _mbslwr(unsigned char* str)
{
    for (unsigned char* p = str; p && *p; ++p) *p = (unsigned char)tolower(*p);
    return str;
}
static inline unsigned char* __cdecl _mbsrev(unsigned char* str)
{
    if (!str) return NULL;
    size_t len = strlen((const char*)str);
    for (size_t i = 0; i < len / 2; ++i)
    {
        unsigned char ch = str[i];
        str[i] = str[len - i - 1];
        str[len - i - 1] = ch;
    }
    return str;
}
static inline errno_t __cdecl _mbsupr_s(unsigned char* str, size_t size)
{
    if (!str || size == 0) return EINVAL;
    if (memchr(str, 0, size) == NULL) return ERANGE;
    (void)_mbsupr(str);
    return 0;
}
static inline errno_t __cdecl _mbslwr_s(unsigned char* str, size_t size)
{
    if (!str || size == 0) return EINVAL;
    if (memchr(str, 0, size) == NULL) return ERANGE;
    (void)_mbslwr(str);
    return 0;
}

static inline int __cdecl _wcsicoll(const wchar_t* a, const wchar_t* b) { return wcscasecmp(a, b); }
static inline wchar_t* __cdecl _wcsupr(wchar_t* str)
{
    for (wchar_t* p = str; p && *p; ++p) *p = (wchar_t)towupper(*p);
    return str;
}
static inline wchar_t* __cdecl _wcslwr(wchar_t* str)
{
    for (wchar_t* p = str; p && *p; ++p) *p = (wchar_t)towlower(*p);
    return str;
}
static inline wchar_t* __cdecl _wcsrev(wchar_t* str)
{
    if (!str) return NULL;
    size_t len = wcslen(str);
    for (size_t i = 0; i < len / 2; ++i)
    {
        wchar_t ch = str[i];
        str[i] = str[len - i - 1];
        str[len - i - 1] = ch;
    }
    return str;
}

#ifdef __cplusplus
}
#endif

#define EOF       (-1)
#define _MAX_PATH 260
#define _MAX_FNAME          256
#define _TRUNCATE ((size_t)-1)

#define _MAX_DRIVE          3
#define _MAX_DIR            _MAX_FNAME
#define _MAX_EXT            _MAX_FNAME
#define _MAX_PATH           260
#define _MAX_ENV            32767

#define USHRT_MAX   0xffff

#define __max(a,b) (((a) > (b)) ? (a) : (b))
#define __min(a,b) (((a) < (b)) ? (a) : (b))

#ifdef __cplusplus
extern "C" {
#endif

_ACRTIMP int __cdecl __stdio_common_vsprintf(unsigned __int64,char*,size_t,const char*,_locale_t,va_list);
_ACRTIMP int __cdecl __stdio_common_vsprintf_p(unsigned __int64,char*,size_t,const char*,_locale_t,va_list);
_ACRTIMP int __cdecl __stdio_common_vsprintf_s(unsigned __int64,char*,size_t,const char*,_locale_t,va_list);
_ACRTIMP int __cdecl __stdio_common_vsnprintf_s(unsigned __int64,char*,size_t,size_t,const char*,_locale_t,va_list);

_ACRTIMP int __cdecl __stdio_common_vsscanf(unsigned __int64,char const*,size_t,const char*,_locale_t,va_list);

static inline int __cdecl _vsnprintf(char *buffer, size_t size, const char *format, va_list args) __WINE_CRT_PRINTF_ATTR(3, 0);
static inline int __cdecl _vsnprintf(char *buffer, size_t size, const char *format, va_list args)
{
    int ret = __stdio_common_vsprintf(_CRT_INTERNAL_LOCAL_PRINTF_OPTIONS | _CRT_INTERNAL_PRINTF_LEGACY_VSPRINTF_NULL_TERMINATION,
                                      buffer, size, format, NULL, args);
    return ret < 0 ? -1 : ret;
}

static inline int __cdecl _vsnprintf_l(char *buffer, size_t size, const char *format, _locale_t locale, va_list args) __WINE_CRT_PRINTF_ATTR(3, 0);
static inline int __cdecl _vsnprintf_l(char *buffer, size_t size, const char *format, _locale_t locale, va_list args)
{
    int ret = __stdio_common_vsprintf(_CRT_INTERNAL_LOCAL_PRINTF_OPTIONS | _CRT_INTERNAL_PRINTF_LEGACY_VSPRINTF_NULL_TERMINATION,
                                      buffer, size, format, locale, args);
    return ret < 0 ? -1 : ret;
}

static inline int __cdecl _vsnprintf_s(char *buffer, size_t size, size_t count, const char *format, va_list args) __WINE_CRT_PRINTF_ATTR(4, 0);
static inline int __cdecl _vsnprintf_s(char *buffer, size_t size, size_t count, const char *format, va_list args)
{
    int ret = __stdio_common_vsnprintf_s(_CRT_INTERNAL_LOCAL_PRINTF_OPTIONS, buffer, size, count, format, NULL, args);
    return ret < 0 ? -1 : ret;
}

static inline int __cdecl _vsnprintf_s_l(char *buffer, size_t size, size_t count, const char *format, _locale_t locale, va_list args) __WINE_CRT_PRINTF_ATTR(4, 0);
static inline int __cdecl _vsnprintf_s_l(char *buffer, size_t size, size_t count, const char *format, _locale_t locale, va_list args)
{
    int ret = __stdio_common_vsnprintf_s(_CRT_INTERNAL_LOCAL_PRINTF_OPTIONS, buffer, size, count, format, locale, args);
    return ret < 0 ? -1 : ret;
}

static inline int __cdecl _snprintf_s(char *buffer, size_t size, size_t count, const char *format, ...) __WINE_CRT_PRINTF_ATTR(4, 5);
static inline int __cdecl _snprintf_s(char *buffer, size_t size, size_t count, const char *format, ...)
{
    int ret;
    va_list args;

    va_start(args, format);
    ret = __stdio_common_vsnprintf_s(_CRT_INTERNAL_LOCAL_PRINTF_OPTIONS, buffer, size, count, format, NULL, args);
    va_end(args);
    return ret;
}

static inline int __cdecl _snprintf_s_l(char *buffer, size_t size, size_t count, const char *format, _locale_t locale, ...) __WINE_CRT_PRINTF_ATTR(4, 6);
static inline int __cdecl _snprintf_s_l(char *buffer, size_t size, size_t count, const char *format, _locale_t locale, ...)
{
    int ret;
    va_list args;

    va_start(args, locale);
    ret = __stdio_common_vsnprintf_s(_CRT_INTERNAL_LOCAL_PRINTF_OPTIONS, buffer, size, count, format, locale, args);
    va_end(args);
    return ret;
}

static inline int __cdecl _vscprintf(const char *format, va_list args) __WINE_CRT_PRINTF_ATTR(1, 0);
static inline int __cdecl _vscprintf(const char *format, va_list args)
{
    int ret = __stdio_common_vsprintf(_CRT_INTERNAL_LOCAL_PRINTF_OPTIONS | _CRT_INTERNAL_PRINTF_STANDARD_SNPRINTF_BEHAVIOR,
                                      NULL, 0, format, NULL, args);
    return ret < 0 ? -1 : ret;
}

static inline int __cdecl _vscprintf_l(const char *format, _locale_t locale, va_list args) __WINE_CRT_PRINTF_ATTR(1, 0);
static inline int __cdecl _vscprintf_l(const char *format, _locale_t locale, va_list args)
{
    int ret = __stdio_common_vsprintf(_CRT_INTERNAL_LOCAL_PRINTF_OPTIONS | _CRT_INTERNAL_PRINTF_STANDARD_SNPRINTF_BEHAVIOR,
                                      NULL, 0, format, locale, args);
    return ret < 0 ? -1 : ret;
}

static inline int __cdecl _scprintf(const char *format, ...) __WINE_CRT_PRINTF_ATTR(1, 2);
static inline int __cdecl _scprintf(const char *format, ...)
{
    int ret;
    va_list args;

    va_start(args, format);
    ret = __stdio_common_vsprintf(_CRT_INTERNAL_LOCAL_PRINTF_OPTIONS | _CRT_INTERNAL_PRINTF_STANDARD_SNPRINTF_BEHAVIOR,
                                  NULL, 0, format, NULL, args);
    va_end(args);
    return ret;
}

static inline int __cdecl _scprintf_l(const char *format, _locale_t locale, ...) __WINE_CRT_PRINTF_ATTR(1, 3);
static inline int __cdecl _scprintf_l(const char *format, _locale_t locale, ...)
{
    int ret;
    va_list args;

    va_start(args, locale);
    ret = __stdio_common_vsprintf(_CRT_INTERNAL_LOCAL_PRINTF_OPTIONS | _CRT_INTERNAL_PRINTF_STANDARD_SNPRINTF_BEHAVIOR,
                                  NULL, 0, format, locale, args);
    va_end(args);
    return ret;
}

static inline int __cdecl _vsprintf_l(char *buffer, const char *format, _locale_t locale, va_list args) __WINE_CRT_PRINTF_ATTR(2, 0);
static inline int __cdecl _vsprintf_l(char *buffer, const char *format, _locale_t locale, va_list args)
{
    int ret = __stdio_common_vsprintf(_CRT_INTERNAL_LOCAL_PRINTF_OPTIONS | _CRT_INTERNAL_PRINTF_LEGACY_VSPRINTF_NULL_TERMINATION,
                                      buffer, -1, format, locale, args);
    return ret < 0 ? -1 : ret;
}

static inline int __cdecl vsprintf_s(char *buffer, size_t size, const char *format, va_list args) __WINE_CRT_PRINTF_ATTR(3, 0);
static inline int __cdecl vsprintf_s(char *buffer, size_t size, const char *format, va_list args)
{
    int ret = __stdio_common_vsprintf_s(_CRT_INTERNAL_LOCAL_PRINTF_OPTIONS, buffer, size, format, NULL, args);
    return ret < 0 ? -1 : ret;
}

static inline int __cdecl vsprintf_s_l(char *buffer, size_t size, const char *format, _locale_t locale, va_list args) __WINE_CRT_PRINTF_ATTR(3, 0);
static inline int __cdecl vsprintf_s_l(char *buffer, size_t size, const char *format, _locale_t locale, va_list args)
{
    int ret = __stdio_common_vsprintf_s(_CRT_INTERNAL_LOCAL_PRINTF_OPTIONS, buffer, size, format, locale, args);
    return ret < 0 ? -1 : ret;
}

static inline int __cdecl sprintf_s(char *buffer, size_t size, const char *format, ...) __WINE_CRT_PRINTF_ATTR(3, 4);
static inline int __cdecl sprintf_s(char *buffer, size_t size, const char *format, ...)
{
    int ret;
    va_list args;

    va_start(args, format);
    ret = __stdio_common_vsprintf_s(_CRT_INTERNAL_LOCAL_PRINTF_OPTIONS, buffer, size, format, NULL, args);
    va_end(args);
    return ret;
}

static inline int __cdecl sprintf_s_l(char *buffer, size_t size, const char *format, _locale_t locale, ...) __WINE_CRT_PRINTF_ATTR(3, 5);
static inline int __cdecl sprintf_s_l(char *buffer, size_t size, const char *format, _locale_t locale, ...)
{
    int ret;
    va_list args;

    va_start(args, locale);
    ret = __stdio_common_vsprintf_s(_CRT_INTERNAL_LOCAL_PRINTF_OPTIONS, buffer, size, format, locale, args);
    va_end(args);
    return ret;
}

static inline int __cdecl _vsprintf_p_l(char *buffer, size_t size, const char *format, _locale_t locale, va_list args) __WINE_CRT_PRINTF_ATTR(3, 0);
static inline int __cdecl _vsprintf_p_l(char *buffer, size_t size, const char *format, _locale_t locale, va_list args)
{
    int ret = __stdio_common_vsprintf_p(_CRT_INTERNAL_LOCAL_PRINTF_OPTIONS, buffer, size, format, locale, args);
    return ret < 0 ? -1 : ret;
}

static inline int __cdecl _sprintf_l(char *buffer, const char *format, _locale_t locale, ...) __WINE_CRT_PRINTF_ATTR(2, 4);
static inline int __cdecl _sprintf_l(char *buffer, const char *format, _locale_t locale, ...)
{
    int ret;
    va_list args;

    va_start(args, locale);
    ret = __stdio_common_vsprintf(_CRT_INTERNAL_LOCAL_PRINTF_OPTIONS | _CRT_INTERNAL_PRINTF_LEGACY_VSPRINTF_NULL_TERMINATION,
                                  buffer, -1, format, locale, args);
    va_end(args);
    return ret < 0 ? -1 : ret;
}

static inline int __cdecl sscanf_s(const char *buffer, const char *format, ...) __WINE_CRT_SCANF_ATTR(2, 3);
static inline int __cdecl sscanf_s(const char *buffer, const char *format, ...)
{
    int ret;
    va_list args;

    va_start(args, format);
    ret = __stdio_common_vsscanf(_CRT_INTERNAL_LOCAL_SCANF_OPTIONS | _CRT_INTERNAL_SCANF_SECURECRT, buffer, -1, format, NULL, args);
    va_end(args);
    return ret;
}

static inline int __cdecl _sscanf_s_l(const char *buffer, const char *format, _locale_t locale, ...) __WINE_CRT_SCANF_ATTR(2, 4);
static inline int __cdecl _sscanf_s_l(const char *buffer, const char *format, _locale_t locale, ...)
{
    int ret;
    va_list args;

    va_start(args, locale);
    ret = __stdio_common_vsscanf(_CRT_INTERNAL_LOCAL_SCANF_OPTIONS | _CRT_INTERNAL_SCANF_SECURECRT, buffer, -1, format, locale, args);
    va_end(args);
    return ret;
}

static inline int __cdecl _snscanf_l(const char *buffer, size_t size, const char *format, _locale_t locale, ...) __WINE_CRT_SCANF_ATTR(3, 5);
static inline int __cdecl _snscanf_l(const char *buffer, size_t size, const char *format, _locale_t locale, ...)
{
    int ret;
    va_list args;

    va_start(args, locale);
    ret = __stdio_common_vsscanf(_CRT_INTERNAL_LOCAL_SCANF_OPTIONS, buffer, size, format, locale, args);
    va_end(args);
    return ret;
}

static inline int __cdecl _vsscanf_l(const char *buffer, const char *format, _locale_t locale, va_list args) __WINE_CRT_SCANF_ATTR(2, 0);
static inline int __cdecl _vsscanf_l(const char *buffer, const char *format, _locale_t locale, va_list args)
{
    return __stdio_common_vsscanf(_CRT_INTERNAL_LOCAL_SCANF_OPTIONS, buffer, -1, format, locale, args);
}

static inline int __cdecl _sscanf_l(const char *buffer, const char *format, _locale_t locale, ...) __WINE_CRT_SCANF_ATTR(2, 4);
static inline int __cdecl _sscanf_l(const char *buffer, const char *format, _locale_t locale, ...)
{
    int ret;
    va_list args;

    va_start(args, locale);
    ret = __stdio_common_vsscanf(_CRT_INTERNAL_LOCAL_SCANF_OPTIONS, buffer, -1, format, locale, args);
    va_end(args);
    return ret;
}

#ifdef __cplusplus
}
#endif

static inline int __cdecl _snprintf(char *buffer, size_t size, const char *format, ...) __WINE_CRT_PRINTF_ATTR(3, 4);
static inline int __cdecl _snprintf(char *buffer, size_t size, const char *format, ...)
{
    int ret;
    va_list args;

    va_start(args, format);
    ret = _vsnprintf(buffer, size, format, args);
    va_end(args);
    return ret;
}

static inline int __cdecl _snprintf_l(char *buffer, size_t size, const char *format, _locale_t locale, ...) __WINE_CRT_PRINTF_ATTR(3, 5);
static inline int __cdecl _snprintf_l(char *buffer, size_t size, const char *format, _locale_t locale, ...)
{
    int ret;
    va_list args;

    va_start(args, locale);
    ret = _vsnprintf_l(buffer, size, format, locale, args);
    va_end(args);
    return ret;
}

_ACRTIMP errno_t        __cdecl _mbslwr_s(unsigned char*, size_t);
_ACRTIMP errno_t        __cdecl _mbsnbcat_s(unsigned char*,size_t,const unsigned char*,size_t);
_ACRTIMP errno_t        __cdecl _mbsncpy_s(unsigned char*,size_t,const unsigned char*,size_t);
_ACRTIMP unsigned char* __cdecl _mbstok_s(unsigned char*,const unsigned char*,unsigned char**);
_ACRTIMP errno_t        __cdecl _mbsupr_s(unsigned char*, size_t);

_ACRTIMP errno_t       __cdecl _gcvt_s(char*, size_t, double, int);
_ACRTIMP errno_t       __cdecl _i64toa_s(__int64, char*, size_t, int);
_ACRTIMP errno_t       __cdecl _itoa_s(int,char*,size_t,int);
_ACRTIMP errno_t       __cdecl _ltoa_s(__msvcrt_long, char*, size_t, int);
_ACRTIMP errno_t       __cdecl _ui64toa_s(unsigned __int64,char*,size_t,int);
_ACRTIMP errno_t       __cdecl _ultoa_s(__msvcrt_ulong,char*,size_t,int);

_ACRTIMP void          __cdecl _splitpath(const char*,char*,char*,char*,char*);
_ACRTIMP errno_t       __cdecl _splitpath_s(const char*,char*,size_t,char*,size_t,char*,size_t,char*,size_t);

_ACRTIMP errno_t       __cdecl _get_errno(int*);
_ACRTIMP errno_t       __cdecl _set_errno(int);

#endif /* __WINE_MBSTRING_H */
