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
template <size_t size>
int sprintf_s(
   char (&buffer)[size],
   const char *format,
   ...
)
{
    va_list args;
    va_start(args, format);
    int ret = vsnprintf(buffer, size, format, args);
    va_end(args);
    return ret;
}
#endif

#ifdef __cplusplus
extern "C" {
#endif

errno_t __cdecl _mbslwr_s(unsigned char* str, size_t size);
unsigned char* __cdecl _mbsrev(unsigned char* str);
wchar_t* __cdecl _wcsupr(wchar_t* str);
wchar_t* __cdecl _wcsrev(wchar_t* str);
wchar_t* __cdecl _wcslwr(wchar_t* str);
int __cdecl _wcsicoll(const wchar_t* a, const wchar_t* b);
unsigned char* __cdecl _mbslwr(unsigned char* str);
unsigned char* __cdecl _mbsupr(unsigned char* str);
size_t __cdecl _mbsspn(const unsigned char* block, const unsigned char* set);
unsigned char* __cdecl _mbsinc(const unsigned char* str);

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

int __cdecl _vsnprintf_s(char *buffer, size_t size, size_t count, const char *format, va_list args) __WINE_CRT_PRINTF_ATTR(4, 0);
int __cdecl vsprintf_s(char *buffer, size_t size, const char *format, va_list args) __WINE_CRT_PRINTF_ATTR(3, 0);
int __cdecl sprintf_s(char *buffer, size_t size, const char *format, ...) __WINE_CRT_PRINTF_ATTR(3, 4);
int __cdecl _vscprintf(const char *format, va_list args) __WINE_CRT_PRINTF_ATTR(1, 0);
int __cdecl _snprintf(char *buffer, size_t size, const char *format, ...) __WINE_CRT_PRINTF_ATTR(3, 4);
int __cdecl _snprintf_l(char *buffer, size_t size, const char *format, _locale_t locale, ...) __WINE_CRT_PRINTF_ATTR(3, 5);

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

long _wtol(const wchar_t *str);
double _wtof(const wchar_t *str);

void _makepath(char *path, const char *drive, const char *dir, const char *fname, const char *ext);
void _splitpath(const char *path, char *drive, char *dir, char *fname, char *ext);

int __cdecl _vsnwprintf(wchar_t *buffer, size_t size, const wchar_t *format, va_list args);

#ifdef __cplusplus
}
#endif

#endif /* __WINE_MBSTRING_H */
