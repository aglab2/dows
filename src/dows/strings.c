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

#ifndef __WINESRC__
# define __WINESRC__
#endif

/* ========== Code unit conversion (UTF-8 only) ========== */

INT WINAPI WideCharToMultiByte(UINT codepage, DWORD flags, LPCWSTR src, INT srclen,
                               LPSTR dst, INT dstlen, LPCSTR defchar, BOOL *used)
{
    if (codepage != CP_UTF8 && codepage != CP_ACP && codepage != 1252) abort();
    if (!src || srclen == 0 || srclen < -1) return 0;
    if (dst && dstlen <= 0) return 0;

    size_t srccount = srclen == -1 ? wcslen(src) + 1 : (size_t)srclen;
    size_t r = wcsnrtombs(dst, &src, srccount, dst ? (size_t)dstlen : SIZE_MAX, NULL);
    if (r == (size_t)-1) return 0;
    return (INT)r + (src ? 0 : 1) + (dst ? 0 : 1);
}

INT WINAPI MultiByteToWideChar(UINT codepage, DWORD flags, const char *src, INT srclen,
                               WCHAR *dst, INT dstlen)
{
    if (codepage != CP_UTF8 && codepage != CP_ACP && codepage != 1252) abort();
    if (!src || srclen == 0 || srclen < -1) return 0;
    if (dst && dstlen <= 0) return 0;

    size_t srccount = srclen == -1 ? strlen(src) + 1 : (size_t)srclen;
    size_t r = mbsnrtowcs(dst, &src, srccount, dst ? (size_t)dstlen : SIZE_MAX, NULL);
    if (r == (size_t)-1) return 0;
    return (INT)r + (src ? 0 : 1) + (dst ? 0 : 1);
}

DWORD ntdll_umbstowcs( const char *src, DWORD srclen, WCHAR *dst, DWORD dstlen )
{
    size_t ret = mbsnrtowcs(dst, &src, srclen, dstlen, NULL);
    if (ret == (size_t)-1)
        return 0;

    return (DWORD)ret + (src ? 0 : 1) + (dst ? 0 : 1);
}

int ntdll_wcstoumbs( const WCHAR *src, DWORD srclen, char *dst, DWORD dstlen, BOOL strict )
{
    size_t ret = wcsnrtombs(dst, &src, srclen, dstlen, NULL);
    if (ret == (size_t)-1)
        return 0;

    return (DWORD)ret + (src ? 0 : 1) + (dst ? 0 : 1);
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

BOOLEAN WINAPI RtlCreateUnicodeStringFromAsciiz(PUNICODE_STRING s, PCSZ src)
{
    if (!src) return FALSE;
    UINT16 len = (UINT16)strlen(src);
    UINT16 max = len + 1;
    s->Buffer = (PWCHAR)RtlAllocateHeap(GetProcessHeap(), 0, max * sizeof(wchar_t));
    if (!s->Buffer) return FALSE;
    INT r = MultiByteToWideChar(CP_UTF8, 0, src, len, s->Buffer, max);
    if (r < 0) { RtlFreeUnicodeString(s); return FALSE; }
    s->Buffer[r] = 0;
    s->Length = (UINT16)(r * sizeof(wchar_t));
    s->MaximumLength = max * sizeof(wchar_t);
    return TRUE;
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

NTSTATUS WINAPI RtlUnicodeToMultiByteN(LPSTR mb, DWORD mbmax, LPDWORD mblen, LPCWSTR u, DWORD ubytes)
{
    INT wlen = (INT)(ubytes / sizeof(WCHAR));
    INT r = WideCharToMultiByte(CP_UTF8, 0, u, wlen, mb, (INT)mbmax, NULL, NULL);
    if (r < 0) return STATUS_INVALID_PARAMETER;
    *mblen = (DWORD)r;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlUnicodeToMultiByteSize(PULONG bytes, PCWSTR u, DWORD ubytes)
{
    INT r = WideCharToMultiByte(CP_UTF8, 0, u, (INT)(ubytes / sizeof(WCHAR)), NULL, 0, NULL, NULL);
    if (r < 0) return STATUS_INVALID_PARAMETER;
    *bytes = (ULONG)r;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlMultiByteToUnicodeN(LPWSTR u, DWORD umax, LPDWORD ulen, LPCSTR mb, DWORD mbytes)
{
    INT r = MultiByteToWideChar(CP_UTF8, 0, mb, (INT)mbytes, u, (INT)umax);
    if (r < 0) return STATUS_INVALID_PARAMETER;
    if (ulen) *ulen = (DWORD)(r * sizeof(WCHAR));
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlMultiByteToUnicodeSize(DWORD *ulen, LPCSTR mb, DWORD mbytes)
{
    INT r = MultiByteToWideChar(CP_UTF8, 0, mb, (INT)mbytes, NULL, 0);
    if (r < 0) return STATUS_INVALID_PARAMETER;
    *ulen = (DWORD)(r * sizeof(WCHAR));
    return STATUS_SUCCESS;
}

/* ========== UTF-8 conversion (direct) ========== */

NTSTATUS WINAPI RtlUnicodeToUTF8N(LPSTR utf8, DWORD utf8max, LPDWORD utf8len, LPCWSTR u, DWORD ubytes)
{
    INT r = WideCharToMultiByte(CP_UTF8, 0, u, ubytes / sizeof(WCHAR), utf8, utf8 ? utf8max : 0, NULL, NULL);
    if (!r && ubytes) return STATUS_INVALID_PARAMETER;
    *utf8len = (DWORD)r;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlUTF8ToUnicodeN(WCHAR *u, DWORD umax, DWORD *ulen, const char *utf8, DWORD utf8bytes)
{
    INT r = MultiByteToWideChar(CP_UTF8, 0, utf8, utf8bytes, u, u ? (umax / sizeof(WCHAR)) : 0);
    if (!r && utf8bytes) return STATUS_INVALID_PARAMETER;
    *ulen = (DWORD)r * sizeof(WCHAR);
    return STATUS_SUCCESS;
}

/* ========== CustomCP stubs ========== */

NTSTATUS WINAPI RtlUnicodeToCustomCPN(CPTABLEINFO *t, char *o, DWORD omax, DWORD *olen, const WCHAR *i, DWORD isize)
{ (void)t; (void)o; (void)omax; (void)olen; (void)i; (void)isize; abort(); }

NTSTATUS WINAPI RtlCustomCPToUnicodeN(CPTABLEINFO *t, WCHAR *i, DWORD imax, DWORD *ilen, const char *o, DWORD obytes)
{
    return RtlUTF8ToUnicodeN(i, imax, ilen, o, obytes);
}

VOID     WINAPI RtlInitCodePageTable(USHORT *t, CPTABLEINFO *info)
{ (void)t; memset(info, 0, sizeof(*info)); }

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

DWORD WINAPI GetFullPathNameW(LPCWSTR f, DWORD bufsize, LPWSTR buf, LPWSTR *part)
{ (void)f; (void)bufsize; (void)buf; (void)part; abort(); }

DWORD WINAPI GetFinalPathNameByHandleW(HANDLE h, LPWSTR p, DWORD n, DWORD f)
{ (void)h; (void)p; (void)n; (void)f; abort(); }

BOOLEAN WINAPI RtlDosPathNameToNtPathName_U(PCWSTR d, PUNICODE_STRING n, PWSTR *p, CURDIR *c)
{ (void)d; (void)n; (void)p; (void)c; abort(); }

HRESULT WINAPI PathCchFindExtension(PWSTR p, ULONG c, PWSTR *e, PWSTR *x)
{ (void)p; (void)c; (void)e; (void)x; abort(); }
