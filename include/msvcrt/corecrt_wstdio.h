/**
 * This file has no copyright assigned and is placed in the Public Domain.
 * This file is part of the Wine project.
 * No warranty is given; refer to the file DISCLAIMER.PD within this package.
 */

#ifndef _WSTDIO_DEFINED
#define _WSTDIO_DEFINED

#include "corecrt.h"
#include "corecrt_stdio_config.h"
#include <wchar.h>

#ifndef RC_INVOKED
#include <stdarg.h>
#endif

#ifdef __cplusplus
extern "C" {
#endif

int __cdecl _vsnwprintf(wchar_t *buffer, size_t size, const wchar_t *format, va_list args);
int __cdecl _snwprintf(wchar_t *buffer, size_t size, const wchar_t* format, ...);
int __cdecl _swprintf_l(wchar_t *buffer, size_t size, const wchar_t* format, _locale_t locale, ...);
int __cdecl vswprintf_s(wchar_t *buffer, size_t size, const wchar_t *format, va_list args);
int __cdecl _vscwprintf(const wchar_t *format, va_list args);
int __cdecl swprintf_s(wchar_t *buffer, size_t size, const wchar_t* format, ...);
int __cdecl _vsnwprintf_s(wchar_t *buffer, size_t size, size_t count, const wchar_t *format, va_list args);
int __cdecl _swprintf(wchar_t *buffer, const wchar_t *format, ...);

#ifdef __cplusplus
}
#endif

#endif /* _WSTDIO_DEFINED */
