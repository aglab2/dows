#include <windows.h>
#include <winternl.h>

#include <ctype.h>
#include <errno.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <wchar.h>
#include <wctype.h>
#include "ntstatus.h"
#include "kernel32/kernel_private.h"

#ifndef __WINESRC__
# define __WINESRC__
#endif

static inline WCHAR casemap_ascii( WCHAR ch )
{
    if (ch >= 'a' && ch <= 'z') ch -= 'a' - 'A';
    return ch;
}

static inline int get_utf16( const WCHAR *src, unsigned int srclen, unsigned int *ch )
{
    if (IS_HIGH_SURROGATE( src[0] ))
    {
        if (srclen <= 1) return 0;
        if (!IS_LOW_SURROGATE( src[1] )) return 0;
        *ch = 0x10000 + ((src[0] & 0x3ff) << 10) + (src[1] & 0x3ff);
        return 2;
    }
    if (IS_LOW_SURROGATE( src[0] )) return 0;
    *ch = src[0];
    return 1;
}

static inline void put_utf16( WCHAR *dst, unsigned int ch )
{
    if (ch >= 0x10000)
    {
        ch -= 0x10000;
        dst[0] = 0xd800 | (ch >> 10);
        dst[1] = 0xdc00 | (ch & 0x3ff);
    }
    else dst[0] = ch;
}

static inline unsigned int decode_utf8_char( unsigned char ch, const char **str, const char *strend )
{
    /* number of following bytes in sequence based on first byte value (for bytes above 0x7f) */
    static const char utf8_length[128] =
    {
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0, /* 0x80-0x8f */
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0, /* 0x90-0x9f */
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0, /* 0xa0-0xaf */
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0, /* 0xb0-0xbf */
        0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1, /* 0xc0-0xcf */
        1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1, /* 0xd0-0xdf */
        2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2, /* 0xe0-0xef */
        3,3,3,3,3,0,0,0,0,0,0,0,0,0,0,0  /* 0xf0-0xff */
    };

    /* first byte mask depending on UTF-8 sequence length */
    static const unsigned char utf8_mask[4] = { 0x7f, 0x1f, 0x0f, 0x07 };

    unsigned int len = utf8_length[ch - 0x80];
    unsigned int res = ch & utf8_mask[len];
    const char *end = *str + len;

    if (end > strend)
    {
        *str = end;
        return ~0;
    }
    switch (len)
    {
    case 3:
        if ((ch = end[-3] ^ 0x80) >= 0x40) break;
        res = (res << 6) | ch;
        (*str)++;
        if (res < 0x10) break;
    case 2:
        if ((ch = end[-2] ^ 0x80) >= 0x40) break;
        res = (res << 6) | ch;
        if (res >= 0x110000 >> 6) break;
        (*str)++;
        if (res < 0x20) break;
        if (res >= 0xd800 >> 6 && res <= 0xdfff >> 6) break;
    case 1:
        if ((ch = end[-1] ^ 0x80) >= 0x40) break;
        res = (res << 6) | ch;
        (*str)++;
        if (res < 0x80) break;
        return res;
    }
    return ~0;
}

static inline NTSTATUS utf8_wcstombs_size( const WCHAR *src, unsigned int srclen, unsigned int *reslen )
{
    unsigned int val, len;
    NTSTATUS status = STATUS_SUCCESS;

    for (len = 0; srclen; srclen--, src++)
    {
        if (*src < 0x80) len++;  /* 0x00-0x7f: 1 byte */
        else if (*src < 0x800) len += 2;  /* 0x80-0x7ff: 2 bytes */
        else
        {
            if (!get_utf16( src, srclen, &val ))
            {
                val = 0xfffd;
                status = STATUS_SOME_NOT_MAPPED;
            }
            if (val < 0x10000) len += 3; /* 0x800-0xffff: 3 bytes */
            else   /* 0x10000-0x10ffff: 4 bytes */
            {
                len += 4;
                src++;
                srclen--;
            }
        }
    }
    *reslen = len;
    return status;
}

static inline NTSTATUS utf8_mbstowcs_size( const char *src, unsigned int srclen, unsigned int *reslen )
{
    unsigned int res, len;
    NTSTATUS status = STATUS_SUCCESS;
    const char *srcend = src + srclen;

    for (len = 0; src < srcend; len++)
    {
        unsigned char ch = *src++;
        if (ch < 0x80) continue;
        if ((res = decode_utf8_char( ch, &src, srcend )) > 0x10ffff)
            status = STATUS_SOME_NOT_MAPPED;
        else
            if (res > 0xffff) len++;
    }
    *reslen = len;
    return status;
}

static inline NTSTATUS utf8_mbstowcs( WCHAR *dst, unsigned int dstlen, unsigned int *reslen,
                                      const char *src, unsigned int srclen )
{
    unsigned int res;
    NTSTATUS status = STATUS_SUCCESS;
    const char *srcend = src + srclen;
    WCHAR *dstend = dst + dstlen;

    while ((dst < dstend) && (src < srcend))
    {
        unsigned char ch = *src++;
        if (ch < 0x80)  /* special fast case for 7-bit ASCII */
        {
            *dst++ = ch;
            continue;
        }
        if ((res = decode_utf8_char( ch, &src, srcend )) <= 0xffff)
        {
            *dst++ = res;
        }
        else if (res <= 0x10ffff)  /* we need surrogates */
        {
            res -= 0x10000;
            *dst++ = 0xd800 | (res >> 10);
            if (dst == dstend)
            {
                status = STATUS_BUFFER_TOO_SMALL;
                break;
            }
            *dst++ = 0xdc00 | (res & 0x3ff);
        }
        else
        {
            *dst++ = 0xfffd;
            status = STATUS_SOME_NOT_MAPPED;
        }
    }
    if (src < srcend) status = STATUS_BUFFER_TOO_SMALL;  /* overflow */
    *reslen = dstlen - (dstend - dst);
    return status;
}


static inline NTSTATUS utf8_wcstombs( char *dst, unsigned int dstlen, unsigned int *reslen,
                                      const WCHAR *src, unsigned int srclen )
{
    char *end;
    unsigned int val;
    NTSTATUS status = STATUS_SUCCESS;

    for (end = dst + dstlen; srclen; srclen--, src++)
    {
        WCHAR ch = *src;

        if (ch < 0x80)  /* 0x00-0x7f: 1 byte */
        {
            if (dst > end - 1) break;
            *dst++ = ch;
            continue;
        }
        if (ch < 0x800)  /* 0x80-0x7ff: 2 bytes */
        {
            if (dst > end - 2) break;
            dst[1] = 0x80 | (ch & 0x3f);
            ch >>= 6;
            dst[0] = 0xc0 | ch;
            dst += 2;
            continue;
        }
        if (!get_utf16( src, srclen, &val ))
        {
            val = 0xfffd;
            status = STATUS_SOME_NOT_MAPPED;
        }
        if (val < 0x10000)  /* 0x800-0xffff: 3 bytes */
        {
            if (dst > end - 3) break;
            dst[2] = 0x80 | (val & 0x3f);
            val >>= 6;
            dst[1] = 0x80 | (val & 0x3f);
            val >>= 6;
            dst[0] = 0xe0 | val;
            dst += 3;
        }
        else   /* 0x10000-0x10ffff: 4 bytes */
        {
            if (dst > end - 4) break;
            dst[3] = 0x80 | (val & 0x3f);
            val >>= 6;
            dst[2] = 0x80 | (val & 0x3f);
            val >>= 6;
            dst[1] = 0x80 | (val & 0x3f);
            val >>= 6;
            dst[0] = 0xf0 | val;
            dst += 4;
            src++;
            srclen--;
        }
    }
    if (srclen) status = STATUS_BUFFER_TOO_SMALL;
    *reslen = dstlen - (end - dst);
    return status;
}

static int wcstombs_utf8( DWORD flags, const WCHAR *src, int srclen, char *dst, int dstlen,
                          const char *defchar, BOOL *used )
{
    DWORD reslen;
    NTSTATUS status;

    if (used) *used = FALSE;
    if (!dstlen) dst = NULL;
    status = RtlUnicodeToUTF8N( dst, dstlen, &reslen, src, srclen * sizeof(WCHAR) );
    if (status == STATUS_SOME_NOT_MAPPED)
    {
        if (flags & WC_ERR_INVALID_CHARS)
        {
            SetLastError( ERROR_NO_UNICODE_TRANSLATION );
            return 0;
        }
        if (used) *used = TRUE;
    }
    else if (!set_ntstatus( status )) reslen = 0;
    return reslen;
}

static int mbstowcs_utf8( DWORD flags, const char *src, int srclen, WCHAR *dst, int dstlen )
{
    DWORD reslen;
    NTSTATUS status;

    if (!dstlen) dst = NULL;
    status = RtlUTF8ToUnicodeN( dst, dstlen * sizeof(WCHAR), &reslen, src, srclen );
    if (status == STATUS_SOME_NOT_MAPPED)
    {
        if (flags & MB_ERR_INVALID_CHARS)
        {
            SetLastError( ERROR_NO_UNICODE_TRANSLATION );
            return 0;
        }
    }
    else if (!set_ntstatus( status )) reslen = 0;

    return reslen / sizeof(WCHAR);
}

/* ========== Code unit conversion (UTF-8 only) ========== */

INT WINAPI WideCharToMultiByte(UINT codepage, DWORD flags, LPCWSTR src, INT srclen,
                               LPSTR dst, INT dstlen, LPCSTR defchar, BOOL *used)
{
    if (codepage != CP_UTF8 && codepage != CP_ACP && codepage != 1252) abort();
    if (!src || srclen == 0 || srclen < -1) return 0;
    if (dst && dstlen <= 0) return 0;

    size_t srccount = srclen == -1 ? wcslen(src) + 1 : (size_t)srclen;
    return wcstombs_utf8( flags, src, srccount, dst, dstlen, defchar, used );
}

INT WINAPI MultiByteToWideChar(UINT codepage, DWORD flags, const char *src, INT srclen,
                               WCHAR *dst, INT dstlen)
{
    if (codepage != CP_UTF8 && codepage != CP_ACP && codepage != 1252) abort();
    if (!src || srclen == 0 || srclen < -1) return 0;
    if (dst && dstlen <= 0) return 0;

    size_t srccount = srclen == -1 ? strlen(src) + 1 : (size_t)srclen;
    return mbstowcs_utf8( flags, src, srccount, dst, dstlen );
}

DWORD ntdll_umbstowcs( const char *src, DWORD srclen, WCHAR *dst, DWORD dstlen )
{
    unsigned int reslen;

    utf8_mbstowcs( dst, dstlen, &reslen, src, srclen );
    return reslen;
}

int ntdll_wcstoumbs( const WCHAR *src, DWORD srclen, char *dst, DWORD dstlen, BOOL strict )
{
    unsigned int i, reslen;
    NTSTATUS status = utf8_wcstombs( dst, dstlen, &reslen, src, srclen );
    if (strict && status == STATUS_SOME_NOT_MAPPED) return -1;
    return reslen;
}

/* ========== DBCS ========== */

BOOL WINAPI IsDBCSLeadByte(BYTE v)        { (void)v; return FALSE; }
BOOL WINAPI IsDBCSLeadByteEx(UINT cp, BYTE v) { (void)cp; (void)v; return FALSE; }

/* ========== String comparison ========== */

INT WINAPI lstrcmpA(LPCSTR a, LPCSTR b) { return strcmp(a, b); }
INT WINAPI lstrcmpW(LPCWSTR a, LPCWSTR b) { return wcscmp(a, b); }
INT WINAPI lstrcmpiA(LPCSTR a, LPCSTR b) { return strcasecmp(a, b); }
INT WINAPI lstrcmpiW(LPCWSTR a, LPCWSTR b) { return wcscasecmp(a, b); }

int _strnicmp(const char *s1, const char *s2, size_t max)
{
    return strncasecmp(s1, s2, max);
}

/* ========== Locale (stubs) ========== */

locale_t _create_locale(unsigned int category, const char *locale) { (void)category; (void)locale; abort(); }
void   _free_locale(locale_t loc) { (void)loc; abort(); }

BOOL WINAPI GetCPInfo(UINT CodePage, LPCPINFO lpCPInfo)  { (void)CodePage; (void)lpCPInfo; return FALSE; }
UINT WINAPI GetACP(void)                                   { return CP_UTF8; }
UINT WINAPI GetOEMCP(void)                                 { return CP_UTF8; }
BOOL WINAPI IsValidLocale(LCID Locale, DWORD dwFlags)      { (void)Locale; (void)dwFlags; return TRUE; }

/* ========== Locale-aware comparison ========== */

INT WINAPI CompareStringW(LCID Locale, DWORD dwFlags, LPCWSTR a, INT c1, LPCWSTR b, INT c2)
{
    (void)Locale; (void)dwFlags;
    if (c1 == -1) c1 = (INT)wcslen(a);
    if (c2 == -1) c2 = (INT)wcslen(b);
    INT r = wcsncmp(a, b, (size_t)c1 < (size_t)c2 ? c1 : c2);
    if (r) return (r < 0) ? 2 : 3;
    return (c1 == c2) ? 2 : ((c1 < c2) ? 2 : 3);
}

INT WINAPI CompareStringOrdinal(LPCWSTR a, int c1, LPCWSTR b, int c2, BOOL bCaseSensitive)
{
    if (c1 == -1) c1 = (INT)wcslen(a);
    if (c2 == -1) c2 = (INT)wcslen(b);
    if (!bCaseSensitive) {
        for (int i = 0; i < c1 && i < c2; i++) {
            int d = towlower(a[i]) - towlower(b[i]);
            if (d) return (d < 0) ? 2 : 3;
        }
    } else {
        for (int i = 0; i < c1 && i < c2; i++) {
            if (a[i] != b[i]) return (a[i] < b[i]) ? 2 : 3;
        }
    }
    return (c1 == c2) ? 2 : ((c1 < c2) ? 2 : 3);
}

INT WINAPI LCMapStringW(LCID Locale, DWORD dwMapFlags, LPCWSTR src, int srclen, LPWSTR dst, int dstlen)
{
    (void)Locale; (void)dwMapFlags;
    if (!dst || !src) return 0;
    if (srclen == -1) srclen = (INT)wcslen(src);
    if (dstlen < srclen + 1) return 0;
    memcpy(dst, src, srclen * sizeof(WCHAR));
    dst[srclen] = 0;
    return srclen + 1;
}

BOOL WINAPI GetStringTypeW(DWORD dwInfoType, LPCWSTR lpSrc, INT cch, LPWORD lpCharTypes)
{
    (void)dwInfoType; (void)lpSrc; (void)cch; (void)lpCharTypes;
    return FALSE;
}

LCID WINAPI GetThreadLocale(void)               { return 0x0409; }
LCID WINAPI GetSystemDefaultLCID(void)          { return 0x0409; }
LCID WINAPI ConvertDefaultLocale(LCID p)        { return p; }

/* ========== Rtl Unicode/ANSI ========== */

WCHAR WINAPI RtlDowncaseUnicodeChar(WCHAR c) { return (WCHAR)towlower(c); }
WCHAR WINAPI RtlUpcaseUnicodeChar(WCHAR c)   { return (WCHAR)towupper(c); }

VOID WINAPI RtlInitUnicodeString(PUNICODE_STRING s, PCWSTR src)
{
    s->Length = src ? (UINT16)(wcslen(src) * sizeof(wchar_t)) : 0;
    s->MaximumLength = s->Length + sizeof(wchar_t);
    s->Buffer = (PWCHAR)src;
}

VOID WINAPI RtlInitAnsiString(PANSI_STRING s, PCSZ src)
{
    s->Length = src ? (UINT16)strlen(src) : 0;
    s->MaximumLength = s->Length + 1;
    s->Buffer = (PCHAR)src;
}

VOID WINAPI RtlFreeUnicodeString(PUNICODE_STRING s)
{
    if (s && s->Buffer) RtlFreeHeap(GetProcessHeap(), 0, s->Buffer);
    memset(s, 0, sizeof(*s));
}

BOOLEAN WINAPI RtlCreateUnicodeStringFromAsciiz(PUNICODE_STRING target, LPCSTR src)
{
    STRING ansi;
    RtlInitAnsiString( &ansi, src );
    return !RtlAnsiStringToUnicodeString( target, &ansi, TRUE );
}

DWORD WINAPI RtlAnsiStringToUnicodeSize( const STRING *str )
{
    DWORD ret;
    RtlMultiByteToUnicodeSize( &ret, str->Buffer, str->Length );
    return ret + sizeof(WCHAR);
}

NTSTATUS WINAPI RtlAnsiStringToUnicodeString(PUNICODE_STRING uni, PCANSI_STRING ansi, BOOLEAN doalloc)
{
    DWORD total = RtlAnsiStringToUnicodeSize( ansi );

    if (total > 0xffff) return STATUS_INVALID_PARAMETER_2;
    uni->Length = total - sizeof(WCHAR);
    if (doalloc)
    {
        uni->MaximumLength = total;
        if (!(uni->Buffer = RtlAllocateHeap( GetProcessHeap(), 0, total )))
            return STATUS_NO_MEMORY;
    }
    else if (total > uni->MaximumLength) return STATUS_BUFFER_OVERFLOW;

    RtlMultiByteToUnicodeN( uni->Buffer, uni->Length, NULL, ansi->Buffer, ansi->Length );
    uni->Buffer[uni->Length / sizeof(WCHAR)] = 0;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlUnicodeToMultiByteN(char *dst, DWORD dstlen, DWORD *reslen, const WCHAR *src, DWORD srclen)
{
    unsigned int ret;
    utf8_wcstombs( dst, dstlen, &ret, src, srclen / sizeof(WCHAR) );

    if (reslen) *reslen = ret;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlUnicodeToMultiByteSize(DWORD *size, const WCHAR *str, DWORD len)
{
    unsigned int ret;
    utf8_wcstombs_size( str, len / sizeof(WCHAR), &ret );
    *size = ret;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlMultiByteToUnicodeN(WCHAR *dst, DWORD dstlen, DWORD *reslen, const char *src, DWORD srclen)
{
    unsigned int ret;
    utf8_mbstowcs( dst, dstlen / sizeof(WCHAR), &ret, src, srclen );

    if (reslen) *reslen = ret * sizeof(WCHAR);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlMultiByteToUnicodeSize(DWORD *size, const char *str, DWORD len)
{
    unsigned int ret;
    utf8_mbstowcs_size( str, len, &ret );
    *size = ret * sizeof(WCHAR);
    return STATUS_SUCCESS;
}

/**********************************************************************
 *      RtlUTF8ToUnicodeN  (ntdll.so)
 */
NTSTATUS WINAPI RtlUTF8ToUnicodeN( WCHAR *dst, DWORD dstlen, DWORD *reslen, const char *src, DWORD srclen )
{
    unsigned int ret;
    NTSTATUS status;

    if (!dst)
        status = utf8_mbstowcs_size( src, srclen, &ret );
    else
        status = utf8_mbstowcs( dst, dstlen / sizeof(WCHAR), &ret, src, srclen );

    *reslen = ret * sizeof(WCHAR);
    return status;
}

/**************************************************************************
 *	RtlUnicodeToUTF8N   (ntdll.so)
 */
NTSTATUS WINAPI RtlUnicodeToUTF8N( char *dst, DWORD dstlen, DWORD *reslen, const WCHAR *src, DWORD srclen )
{
    unsigned int ret;
    NTSTATUS status;

    if (!dst)
        status = utf8_wcstombs_size( src, srclen / sizeof(WCHAR), &ret );
    else
        status = utf8_wcstombs( dst, dstlen, &ret, src, srclen / sizeof(WCHAR) );

    *reslen = ret;
    return status;
}

/* ========== CustomCP stubs ========== */

NTSTATUS WINAPI RtlUnicodeToCustomCPN(CPTABLEINFO *t, char *o, DWORD omax, DWORD *olen, const WCHAR *i, DWORD isize)
{
    return RtlUnicodeToUTF8N(o, omax, olen, i, isize);
}

NTSTATUS WINAPI RtlCustomCPToUnicodeN(CPTABLEINFO *t, WCHAR *i, DWORD imax, DWORD *ilen, const char *o, DWORD obytes)
{
    return RtlUTF8ToUnicodeN(i, imax, ilen, o, obytes);
}

VOID     WINAPI RtlInitCodePageTable(USHORT *t, CPTABLEINFO *info)
{
    (void)t; memset(info, 0, sizeof(*info));
    info->CodePage = t ? t[1] : CP_UTF8;
}

/* ========== CharUpper/CharLower ========== */

static WCHAR *char_caseW(WCHAR *s, int (*fn)(WCHAR))
{
    for (WCHAR *p = s; *p; p++) *p = (WCHAR)fn(*p);
    return s;
}

// TODO: This is incorrect because UTF-8 characters dont work like that
static char *char_caseA(char *s, int (*fn)(int))
{
    abort();
    for (char *p = s; *p; p++) *p = (char)fn(*p);
    return s;
}

LPSTR WINAPI CharUpperA(LPSTR s)    { if (s) char_caseA(s, toupper); return s; }
LPWSTR WINAPI CharUpperW(LPWSTR s)  { if (s) char_caseW(s, towupper); return s; }
LPSTR WINAPI CharLowerA(LPSTR s)    { if (s) char_caseA(s, tolower); return s; }
LPWSTR WINAPI CharLowerW(LPWSTR s)  { if (s) char_caseW(s, towlower); return s; }

DWORD WINAPI CharUpperBuffW(LPWSTR s, DWORD n)
{
    if (!s || !n) return 0;
    DWORD i = 0;
    while (i < n && s[i]) { s[i] = (WCHAR)towupper(s[i]); i++; }
    return i;
}

DWORD WINAPI CharLowerBuffW(LPWSTR s, DWORD n)
{
    if (!s || !n) return 0;
    DWORD i = 0;
    while (i < n && s[i]) { s[i] = (WCHAR)towlower(s[i]); i++; }
    return i;
}

/* ========== Path/Env stubs ========== */

DWORD WINAPI ExpandEnvironmentStringsW(LPCWSTR s, LPWSTR d, DWORD n)
{ (void)s; (void)d; (void)n; abort(); }

DWORD WINAPI ExpandEnvironmentStringsA(LPCSTR s, LPSTR d, DWORD n)
{ (void)s; (void)d; (void)n; abort(); }

BOOLEAN WINAPI RtlDosPathNameToNtPathName_U(PCWSTR d, PUNICODE_STRING n, PWSTR *p, CURDIR *c)
{
    if (c) abort();

    size_t len = wcslen(d);
    n->Buffer = wcsdup(d);
    if (p)
    {
        PWSTR sep = NULL;
        for (PWSTR q = n->Buffer; *q; q++)
            if (*q == L'/' || *q == L'\\') sep = q;
        PWSTR part = sep ? sep + 1 : n->Buffer;
        *p = *part ? part : NULL;
    }
    n->Length = len * sizeof(WCHAR);
    n->MaximumLength = (len + 1) * sizeof(WCHAR);

    return TRUE;
}

HRESULT WINAPI PathCchFindExtension(PWSTR p, ULONG c, PWSTR *e, PWSTR *x)
{ (void)p; (void)c; (void)e; (void)x; abort(); }
