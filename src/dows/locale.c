#define INITGUID

#include <windows.h>
#include <winternl.h>
#include <ntstatus.h>
#include <wchar.h>
#include <stdio.h>
#include <stdlib.h>
#include <wctype.h>
#include <time.h>

/* English (US) locale = 0x0409 */
#define ENGLISH_US_LCID 0x0409
#define ENGLISH_US_LANGID 0x09

static const struct {
    LCID lcid;
    LANGID langid;
} locale_table[] = {
    { ENGLISH_US_LCID, ENGLISH_US_LANGID },
};

LCID WINAPI GetUserDefaultLCID(void)
{
    return ENGLISH_US_LCID;
}

LANGID WINAPI GetUserDefaultLangID(void)
{
    return ENGLISH_US_LANGID;
}

INT WINAPI GetLocaleInfoW(LCID locale, LCTYPE type, LPWSTR buffer, INT buflen)
{
    if (!buffer || buflen <= 0) return 1;

    /* Use only the language ID portion for matching */
    LANGID lang = locale & 0x3FF;
    if (lang != ENGLISH_US_LANGID) {
        buffer[0] = '\0';
        return 1;
    }

    switch (type) {
    case LOCALE_SNAME:
        return (INT)swprintf(buffer, (size_t)buflen, L"en-US") + 1;
    case LOCALE_SLANGUAGE:
        return (INT)swprintf(buffer, (size_t)buflen, L"English") + 1;
    case LOCALE_SENGLANGUAGE:
        return (INT)swprintf(buffer, (size_t)buflen, L"English") + 1;
    case LOCALE_SSHORTDATE:
        return (INT)swprintf(buffer, (size_t)buflen, L"MM/dd/yyyy") + 1;
    case LOCALE_SLONGDATE:
        return (INT)swprintf(buffer, (size_t)buflen, L"dddd, MMMM dd, yyyy") + 1;
    case LOCALE_STIMEFORMAT:
        return (INT)swprintf(buffer, (size_t)buflen, L"h:mm:ss tt") + 1;
    case LOCALE_ICENTURY:
        return (INT)swprintf(buffer, (size_t)buflen, L"1") + 1;
    case LOCALE_ITIME:
        return (INT)swprintf(buffer, (size_t)buflen, L"1") + 1;
    case LOCALE_ILDATE:
        return (INT)swprintf(buffer, (size_t)buflen, L"1") + 1;
    case LOCALE_ICURRENCY:
        return (INT)swprintf(buffer, (size_t)buflen, L"1") + 1;
    case LOCALE_IINTLCURRDIGITS:
        return (INT)swprintf(buffer, (size_t)buflen, L"2") + 1;
    case LOCALE_S1159:
        return (INT)swprintf(buffer, (size_t)buflen, L"AM") + 1;
    case LOCALE_S2359:
        return (INT)swprintf(buffer, (size_t)buflen, L"PM") + 1;
    case LOCALE_SDECIMAL:
        return (INT)swprintf(buffer, (size_t)buflen, L".") + 1;
    case LOCALE_STHOUSAND:
        return (INT)swprintf(buffer, (size_t)buflen, L",") + 1;
    case LOCALE_SGROUPING:
        return (INT)swprintf(buffer, (size_t)buflen, L"3;0") + 1;
    case LOCALE_SMONDECIMALSEP:
        return (INT)swprintf(buffer, (size_t)buflen, L".") + 1;
    case LOCALE_SMONGROUPING:
        return (INT)swprintf(buffer, (size_t)buflen, L"3;0") + 1;
    case LOCALE_ICURRDIGITS:
        return (INT)swprintf(buffer, (size_t)buflen, L"0") + 1;
    case LOCALE_SMONTHOUSANDSEP:
        return (INT)swprintf(buffer, (size_t)buflen, L"") + 1;
    case LOCALE_SNATIVEDIGITS:
        return (INT)swprintf(buffer, (size_t)buflen, L"0123456789") + 1;
    case LOCALE_SNEGATIVESIGN:
        return (INT)swprintf(buffer, (size_t)buflen, L"-") + 1;
    case LOCALE_ILANGUAGE:
        return (INT)swprintf(buffer, (size_t)buflen, L"9") + 1;
    case LOCALE_SDATE:
        return (INT)swprintf(buffer, (size_t)buflen, L"/") + 1;
    case LOCALE_STIME:
        return (INT)swprintf(buffer, (size_t)buflen, L":") + 1;
    case LOCALE_ICALENDARTYPE:
        return (INT)swprintf(buffer, (size_t)buflen, L"1") + 1;
    case LOCALE_SDAYNAME1:
        return (INT)swprintf(buffer, (size_t)buflen, L"Sunday") + 1;
    case LOCALE_SDAYNAME2:
        return (INT)swprintf(buffer, (size_t)buflen, L"Monday") + 1;
    case LOCALE_SDAYNAME3:
        return (INT)swprintf(buffer, (size_t)buflen, L"Tuesday") + 1;
    case LOCALE_SDAYNAME4:
        return (INT)swprintf(buffer, (size_t)buflen, L"Wednesday") + 1;
    case LOCALE_SDAYNAME5:
        return (INT)swprintf(buffer, (size_t)buflen, L"Thursday") + 1;
    case LOCALE_SDAYNAME6:
        return (INT)swprintf(buffer, (size_t)buflen, L"Friday") + 1;
    case LOCALE_SDAYNAME7:
        return (INT)swprintf(buffer, (size_t)buflen, L"Saturday") + 1;
    case LOCALE_SABBREVDAYNAME1:
        return (INT)swprintf(buffer, (size_t)buflen, L"Sun") + 1;
    case LOCALE_SABBREVDAYNAME2:
        return (INT)swprintf(buffer, (size_t)buflen, L"Mon") + 1;
    case LOCALE_SABBREVDAYNAME3:
        return (INT)swprintf(buffer, (size_t)buflen, L"Tue") + 1;
    case LOCALE_SABBREVDAYNAME4:
        return (INT)swprintf(buffer, (size_t)buflen, L"Wed") + 1;
    case LOCALE_SABBREVDAYNAME5:
        return (INT)swprintf(buffer, (size_t)buflen, L"Thu") + 1;
    case LOCALE_SABBREVDAYNAME6:
        return (INT)swprintf(buffer, (size_t)buflen, L"Fri") + 1;
    case LOCALE_SABBREVDAYNAME7:
        return (INT)swprintf(buffer, (size_t)buflen, L"Sat") + 1;
    case LOCALE_SMONTHNAME1:
        return (INT)swprintf(buffer, (size_t)buflen, L"January") + 1;
    case LOCALE_SMONTHNAME2:
        return (INT)swprintf(buffer, (size_t)buflen, L"February") + 1;
    case LOCALE_SMONTHNAME3:
        return (INT)swprintf(buffer, (size_t)buflen, L"March") + 1;
    case LOCALE_SMONTHNAME4:
        return (INT)swprintf(buffer, (size_t)buflen, L"April") + 1;
    case LOCALE_SMONTHNAME5:
        return (INT)swprintf(buffer, (size_t)buflen, L"May") + 1;
    case LOCALE_SMONTHNAME6:
        return (INT)swprintf(buffer, (size_t)buflen, L"June") + 1;
    case LOCALE_SMONTHNAME7:
        return (INT)swprintf(buffer, (size_t)buflen, L"July") + 1;
    case LOCALE_SMONTHNAME8:
        return (INT)swprintf(buffer, (size_t)buflen, L"August") + 1;
    case LOCALE_SMONTHNAME9:
        return (INT)swprintf(buffer, (size_t)buflen, L"September") + 1;
    case LOCALE_SMONTHNAME10:
        return (INT)swprintf(buffer, (size_t)buflen, L"October") + 1;
    case LOCALE_SMONTHNAME11:
        return (INT)swprintf(buffer, (size_t)buflen, L"November") + 1;
    case LOCALE_SMONTHNAME12:
        return (INT)swprintf(buffer, (size_t)buflen, L"December") + 1;
    case LOCALE_SABBREVMONTHNAME1:
        return (INT)swprintf(buffer, (size_t)buflen, L"Jan") + 1;
    case LOCALE_SABBREVMONTHNAME2:
        return (INT)swprintf(buffer, (size_t)buflen, L"Feb") + 1;
    case LOCALE_SABBREVMONTHNAME3:
        return (INT)swprintf(buffer, (size_t)buflen, L"Mar") + 1;
    case LOCALE_SABBREVMONTHNAME4:
        return (INT)swprintf(buffer, (size_t)buflen, L"Apr") + 1;
    case LOCALE_SABBREVMONTHNAME5:
        return (INT)swprintf(buffer, (size_t)buflen, L"May") + 1;
    case LOCALE_SABBREVMONTHNAME6:
        return (INT)swprintf(buffer, (size_t)buflen, L"Jun") + 1;
    case LOCALE_SABBREVMONTHNAME7:
        return (INT)swprintf(buffer, (size_t)buflen, L"Jul") + 1;
    case LOCALE_SABBREVMONTHNAME8:
        return (INT)swprintf(buffer, (size_t)buflen, L"Aug") + 1;
    case LOCALE_SABBREVMONTHNAME9:
        return (INT)swprintf(buffer, (size_t)buflen, L"Sep") + 1;
    case LOCALE_SABBREVMONTHNAME10:
        return (INT)swprintf(buffer, (size_t)buflen, L"Oct") + 1;
    case LOCALE_SABBREVMONTHNAME11:
        return (INT)swprintf(buffer, (size_t)buflen, L"Nov") + 1;
    case LOCALE_SABBREVMONTHNAME12:
        return (INT)swprintf(buffer, (size_t)buflen, L"Dec") + 1;
    case LOCALE_SPOSITIVESIGN:
        return (INT)swprintf(buffer, (size_t)buflen, L"+") + 1;
    case LOCALE_IPAPERSIZE:
        return (INT)swprintf(buffer, (size_t)buflen, L"1") + 1;
    case LOCALE_IDIGITS:
        return (INT)swprintf(buffer, (size_t)buflen, L"2") + 1;
    default:
        buffer[0] = '\0';
        return 1;
    }
}

INT WINAPI GetNumberFormatW(LCID locale, DWORD flags, LPCWSTR value,
                             const NUMBERFMTW *format, LPWSTR result, INT cchResult)
{
    if (!result || cchResult <= 0) return 0;

    LANGID lang = locale & 0x3FF;
    if (lang != ENGLISH_US_LANGID) {
        result[0] = '\0';
        return 0;
    }

    /* Simple number formatting: add thousands separators */
    wchar_t temp[64];
    if (!value) return 0;

    /* Copy input to temp */
    size_t vlen = wcslen(value);
    if (vlen >= sizeof(temp) / sizeof(temp[0])) return 0;
    wcscpy(temp, value);

    /* Find decimal point */
    wchar_t *dot = wcschr(temp, L'.');
    wchar_t intpart[32] = {0};
    wchar_t fracpart[32] = {0};
    if (dot) {
        size_t dlen = (size_t)(dot - temp);
        if (dlen >= sizeof(intpart)) dlen = sizeof(intpart) - 1;
        memcpy(intpart, temp, dlen * sizeof(wchar_t));
        intpart[dlen] = 0;
        wcscpy(fracpart, dot + 1);
    } else {
        wcscpy(intpart, temp);
    }

    /* Add thousands separators */
    result[0] = '\0';
    int slen = 0;
    int count = 0;
    for (int i = (int)wcslen(intpart) - 1; i >= 0; i--) {
        if (count > 0 && count % 3 == 0) {
            if (slen + 1 < cchResult) result[slen++] = L',';
            else return 0;
        }
        if (slen < cchResult - 1) result[slen++] = intpart[i];
        else return 0;
        count++;
    }

    /* Reverse */
    int start = 0, end = slen - 1;
    while (start < end) {
        wchar_t t = result[start];
        result[start] = result[end];
        result[end] = t;
        start++; end--;
    }

    /* Add decimal point and frac */
    if (dot) {
        if (slen < cchResult - 1) result[slen++] = L'.';
        else return 0;
        size_t flen = wcslen(fracpart);
        if (slen + (int)flen >= cchResult) return 0;
        wcscpy(result + slen, fracpart);
        slen += (int)flen;
    }
    result[slen] = 0;
    return slen + 1;
}

INT WINAPI GetTimeFormatW(LCID locale, DWORD flags, const SYSTEMTIME *time,
                           LPCWSTR format, LPWSTR result, INT cchResult)
{
    if (!result || cchResult <= 0) return 0;

    LANGID lang = locale & 0x3FF;
    if (lang != ENGLISH_US_LANGID) {
        abort();
        result[0] = '\0';
        return 0;
    }

    if (!time) return 0;

    if (!format) {
        /* Default: h:mm:ss AM/PM */
        const char *ampm = (time->wHour >= 12) ? "PM" : "AM";
        int hour = time->wHour % 12;
        if (hour == 0) hour = 12;
        return (INT)swprintf(result, (size_t)cchResult, L"%d:%02d:%02d %s",
                             hour, time->wMinute, time->wSecond, ampm) + 1;
    }

    /* Parse format and build output */
    result[0] = '\0';
    int pos = 0;

    for (int i = 0; format[i]; i++) {
        if (format[i] == L'h') {
            int hour = time->wHour % 12;
            if (hour == 0) hour = 12;
            int needed = (hour < 10) ? 2 : 3;
            if (pos + needed >= cchResult) return 0;
            if (hour < 10) result[pos++] = L'0';
            pos += (INT)swprintf(result + pos, (size_t)(cchResult - pos), L"%d", hour);
        } else if (format[i] == L'H') {
            int needed = (time->wHour < 10) ? 2 : 3;
            if (pos + needed >= cchResult) return 0;
            if (time->wHour < 10) result[pos++] = L'0';
            pos += (INT)swprintf(result + pos, (size_t)(cchResult - pos), L"%d", time->wHour);
        } else if (format[i] == L'm') {
            int needed = 3;
            if (pos + needed >= cchResult) return 0;
            result[pos++] = L':';
            if (time->wMinute < 10) result[pos++] = L'0';
            pos += (INT)swprintf(result + pos, (size_t)(cchResult - pos), L"%d", time->wMinute);
        } else if (format[i] == L's') {
            int needed = 3;
            if (pos + needed >= cchResult) return 0;
            result[pos++] = L':';
            if (time->wSecond < 10) result[pos++] = L'0';
            pos += (INT)swprintf(result + pos, (size_t)(cchResult - pos), L"%d", time->wSecond);
        } else if (format[i] == L't') {
            if (pos + 3 >= cchResult) return 0;
            const char *ampm = (time->wHour >= 12) ? "PM" : "AM";
            result[pos++] = L'A';
            result[pos++] = ampm[0];
            result[pos++] = ampm[1];
            i++; /* skip M */
        } else if (format[i] == L'/' || format[i] == L':' || format[i] == L' ') {
            if (pos + 1 >= cchResult) return 0;
            result[pos++] = format[i];
        } else {
            if (pos + 1 >= cchResult) return 0;
            result[pos++] = format[i];
        }
    }
    result[pos] = 0;
    return pos + 1;
}

INT WINAPI GetCurrencyFormatW(LCID locale, DWORD flags, LPCWSTR value,
                               const CURRENCYFMTW *format, LPWSTR result, INT cchResult)
{
    if (!result || cchResult <= 0) return 0;

    LANGID lang = locale & 0x3FF;
    if (lang != ENGLISH_US_LANGID) {
        abort();
        result[0] = '\0';
        return 0;
    }

    if (!value) return 0;

    /* Check if negative */
    int negative = 0;
    const wchar_t *p = value;
    if (*p == L'-') {
        negative = 1;
        p++;
    }

    /* Parse decimal */
    wchar_t intpart[32] = {0};
    wchar_t fracpart[32] = {0};
    wchar_t *dot = wcschr((wchar_t *)p, L'.');
    if (dot) {
        size_t dlen = (size_t)(dot - p);
        if (dlen >= sizeof(intpart)) dlen = sizeof(intpart) - 1;
        memcpy(intpart, p, dlen * sizeof(wchar_t));
        intpart[dlen] = 0;
        wcscpy(fracpart, dot + 1);
    } else {
        wcscpy(intpart, p);
    }

    /* Add thousands separators to intpart */
    wchar_t nums[64];
    int npos = 0;
    int count = 0;
    for (int i = (int)wcslen(intpart) - 1; i >= 0; i--) {
        if (count > 0 && count % 3 == 0) {
            if (npos + 1 < (int)sizeof(nums) / sizeof(nums[0])) nums[npos++] = L',';
        }
        if (npos < (int)sizeof(nums) / sizeof(nums[0]) - 1) nums[npos++] = intpart[i];
        count++;
    }

    /* Build result: -$###,###.## */
    int rpos = 0;
    if (negative) {
        if (rpos < cchResult - 1) result[rpos++] = L'-';
    }
    if (rpos < cchResult - 1) result[rpos++] = L'$';
    /* Reverse nums */
    for (int i = npos - 1; i >= 0; i--) {
        if (rpos < cchResult - 1) result[rpos++] = nums[i];
    }
    if (wcscmp(fracpart, L"0") != 0) {
        if (rpos < cchResult - 1) result[rpos++] = L'.';
        size_t flen = wcslen(fracpart);
        if (rpos + (int)flen >= cchResult) return 0;
        wcscpy(result + rpos, fracpart);
        rpos += (int)flen;
    }
    result[rpos] = 0;
    return rpos + 1;
}

NTSTATUS WINAPI NtInitializeNlsFiles(void **output, LCID *locale, LARGE_INTEGER *maxVersion)
{
#if 0
    if (output) {
        /* Minimal NLS data structure pointer */
        static NLS_LOCALE_DATA dummy;
        output[0] = &dummy;
    }
    if (locale) *locale = ENGLISH_US_LCID;
    if (maxVersion) {
        maxVersion->LowPart = 1;
        maxVersion->HighPart = 0;
    }
    return STATUS_SUCCESS;
#else
    return -1;
#endif
}

NTSTATUS WINAPI NtQueryDefaultLocale(BOOLEAN userDefault, LCID *locale)
{
    if (!locale) return STATUS_INVALID_PARAMETER;
    *locale = ENGLISH_US_LCID;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtGetNlsSectionPtr(ULONG sectionType, ULONG version, void *sectionData, void **sectionPtr, SIZE_T *size)
{
    (void)sectionType;
    (void)version;
    (void)sectionData;
    *sectionPtr = NULL;
    return 0;
}

/******************************************************************************
 *	RtlHashUnicodeString   (NTDLL.@)
 */
NTSTATUS WINAPI RtlHashUnicodeString( const UNICODE_STRING *string, BOOLEAN case_insensitive,
                                      ULONG alg, ULONG *hash )
{
    unsigned int i;

    if (!string || !hash) return STATUS_INVALID_PARAMETER;

    switch (alg)
    {
    case HASH_STRING_ALGORITHM_DEFAULT:
    case HASH_STRING_ALGORITHM_X65599:
        break;
    default:
        return STATUS_INVALID_PARAMETER;
    }

    *hash = 0;
    if (!case_insensitive)
        for (i = 0; i < string->Length / sizeof(WCHAR); i++)
            *hash = *hash * 65599 + string->Buffer[i];
    else
        for (i = 0; i < string->Length / sizeof(WCHAR); i++)
            *hash = *hash * 65599 + towupper(string->Buffer[i]);

    return STATUS_SUCCESS;
}


/******************************************************************************
 *	RtlCompareUnicodeStrings   (NTDLL.@)
 */
LONG WINAPI RtlCompareUnicodeStrings( const WCHAR *s1, SIZE_T len1, const WCHAR *s2, SIZE_T len2,
                                      BOOLEAN case_insensitive )
{
    LONG ret = 0;
    SIZE_T len = min( len1, len2 );

    if (case_insensitive)
    {
        while (!ret && len--) ret = towupper( *s1++ ) -
                                    towupper( *s2++ );
    }
    else
    {
        while (!ret && len--) ret = *s1++ - *s2++;
    }
    if (!ret) ret = len1 - len2;
    return ret;
}

static BOOL systemtime_to_tm(const SYSTEMTIME *st, struct tm *tm)
{
    if (st->wYear < 1601 || st->wMonth < 1 || st->wMonth > 12 || st->wDay < 1 || st->wDay > 31)
        return FALSE;
    *tm = (struct tm){ .tm_year = st->wYear - 1900, .tm_mon = st->wMonth - 1, .tm_mday = st->wDay,
                       .tm_hour = st->wHour, .tm_min = st->wMinute, .tm_sec = st->wSecond };
    return TRUE;
}

INT WINAPI GetDateFormatW(LCID locale, DWORD flags, const SYSTEMTIME *date,
                          LPCWSTR format, LPWSTR output, int output_len)
{
    static const WCHAR short_fmt[] = L"M/d/yyyy", long_fmt[] = L"dddd, MMMM d, yyyy", ym_fmt[] = L"MMMM yyyy";
    SYSTEMTIME now;
    struct tm tm;
    wchar_t buf[256];
    size_t n = 0;

    if (output_len < 0 || (output_len && !output)) { SetLastError(ERROR_INVALID_PARAMETER); return 0; }
    if ((locale & 0x3FF) != ENGLISH_US_LANGID) abort();

    if (!date) { GetLocalTime(&now); date = &now; }
    if (!systemtime_to_tm(date, &tm)) { SetLastError(ERROR_INVALID_PARAMETER); return 0; }
    timegm(&tm); /* normalizes and fills tm_wday */

    if (!format)
        format = (flags & DATE_LONGDATE) ? long_fmt : (flags & DATE_YEARMONTH) ? ym_fmt : short_fmt;

    for (const WCHAR *f = format; *f && n < ARRAY_SIZE(buf) - 8; )
    {
        WCHAR c = *f;
        if (c == L'\'')
        {
            for (f++; *f; f++)
            {
                if (*f == L'\'') { if (*++f != L'\'') break; }
                if (n < ARRAY_SIZE(buf) - 1) buf[n++] = *f;
            }
            continue;
        }
        if (c != L'd' && c != L'M' && c != L'y') { buf[n++] = *f++; continue; }

        int cnt = 0;
        while (*f == c) { cnt++; f++; }
        switch (c)
        {
        case L'd':
            if (cnt <= 2) n += swprintf(buf + n, 8, cnt == 1 ? L"%d" : L"%02d", tm.tm_mday);
            else n += wcsftime(buf + n, 64, cnt == 3 ? L"%a" : L"%A", &tm);
            break;
        case L'M':
            if (cnt <= 2) n += swprintf(buf + n, 8, cnt == 1 ? L"%d" : L"%02d", tm.tm_mon + 1);
            else n += wcsftime(buf + n, 64, cnt == 3 ? L"%b" : L"%B", &tm);
            break;
        case L'y':
            if (cnt == 1) n += swprintf(buf + n, 8, L"%d", (tm.tm_year + 1900) % 100);
            else if (cnt == 2) n += swprintf(buf + n, 8, L"%02d", (tm.tm_year + 1900) % 100);
            else n += swprintf(buf + n, 8, L"%04d", tm.tm_year + 1900);
            break;
        }
    }
    buf[n] = 0;

    if (!output_len) return n + 1;
    if (n + 1 > (size_t)output_len) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return 0; }
    wcscpy(output, buf);
    return n + 1;
}

BOOL WINAPI SystemTimeToTzSpecificLocalTime(const TIME_ZONE_INFORMATION *timezone,
                                            const SYSTEMTIME *universal,
                                            LPSYSTEMTIME local)
{
    if (timezone) abort();

    struct tm tm, out;
    time_t t;

    if (!universal || !local || !systemtime_to_tm(universal, &tm))
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    t = timegm(&tm);
    if (!localtime_r(&t, &out))
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    local->wYear = out.tm_year + 1900;
    local->wMonth = out.tm_mon + 1;
    local->wDay = out.tm_mday;
    local->wDayOfWeek = out.tm_wday;
    local->wHour = out.tm_hour;
    local->wMinute = out.tm_min;
    local->wSecond = out.tm_sec;
    local->wMilliseconds = universal->wMilliseconds;
    return TRUE;
}
