#include <windows.h>
#include <winternl.h>
#include <winspool.h>
#include <wingdi.h>

struct _IStream; typedef struct _IStream IStream;
typedef IStream *LPSTREAM;

typedef wchar_t OLECHAR;
typedef OLECHAR *LPOLESTR;

#include <errno.h>
#include <stdlib.h>

// Some function I want to be explicitly mapped to be UTF-8

INT WINAPI DECLSPEC_HOTPATCH WideCharToMultiByte( UINT codepage, DWORD flags, LPCWSTR src, INT srclen,
                                                  LPSTR dst, INT dstlen, LPCSTR defchar, BOOL *used )
{
    return wcstombs( dst, src, dstlen );
}

INT WINAPI DECLSPEC_HOTPATCH MultiByteToWideChar( UINT codepage, DWORD flags, const char *src, INT srclen,
                                                  WCHAR *dst, INT dstlen )
{
    return mbstowcs( dst, src, dstlen );
}

BOOL        WINAPI IsDBCSLeadByte(BYTE v)
{
    return FALSE;
}

BOOL        WINAPI IsDBCSLeadByteEx(UINT codepage, BYTE v)
{
    return FALSE;
}

BOOL        WINAPI HeapFree(HANDLE hHeap, DWORD dwFlags, LPVOID lpMem)
{
    free( lpMem );
    return TRUE;
}

LPVOID      WINAPI HeapAlloc(HANDLE hHeap, DWORD dwFlags, SIZE_T dwBytes)
{
    if ( dwFlags & HEAP_ZERO_MEMORY )
        return calloc( 1, dwBytes );
    else
        return malloc( dwBytes );
}

HMODULE     WINAPI GetModuleHandleW(LPCWSTR lpModuleName)
{
    abort();
}

HMODULE     WINAPI LoadLibraryW(LPCWSTR lpLibFileName)
{
    abort();
}

HMODULE     WINAPI LoadLibraryA(LPCSTR lpLibFileName)
{
    abort();
}

WINBASEAPI BOOL        WINAPI FreeLibrary(HMODULE hModule)
{
    abort();
}

FARPROC     WINAPI GetProcAddress(HMODULE hModule, LPCSTR lpProcName)
{
    abort();
}

BOOL        WINAPI GlobalUnlock(HGLOBAL hMem)
{
    abort();
}

HGLOBAL     WINAPI GlobalFree(HGLOBAL hMem)
{
    abort();
}

LPVOID      WINAPI GlobalLock(HGLOBAL hMem)
{
    abort();
}

void        WINAPI EnterCriticalSection(CRITICAL_SECTION *lpCrit)
{
    abort();
}

void        WINAPI LeaveCriticalSection(CRITICAL_SECTION *lpCrit)
{
    abort();
}

void        WINAPI DeleteCriticalSection(CRITICAL_SECTION *lpCrit)
{
    abort();
}

WINBASEAPI BOOL        WINAPI InitializeCriticalSectionEx(CRITICAL_SECTION *,DWORD,DWORD)
{
    abort();
}

SIZE_T      WINAPI GlobalSize(HGLOBAL hMem)
{
    abort();
}

HGLOBAL     WINAPI GlobalAlloc(UINT flag,SIZE_T dwBytes)
{
    abort();
}

HGLOBAL     WINAPI GlobalReAlloc(HGLOBAL hMem, SIZE_T dwBytes, UINT flag)
{
    abort();
}

HRESULT WINAPI CoUnmarshalInterface(LPSTREAM pStm, REFIID riid, LPVOID* ppv)
{
    abort();
}

BOOL        WINAPI CloseHandle(HANDLE)
{
    abort();
}

LCID        WINAPI GetUserDefaultLCID(void)
{
    abort();
}

INT         WINAPI GetLocaleInfoW(LCID,LCTYPE,LPWSTR,INT)
{
    abort();
}

HANDLE      WINAPI OpenProcess(DWORD,BOOL,DWORD)
{
    abort();
}

LPVOID      WINAPI MapViewOfFile(HANDLE,DWORD,DWORD,DWORD,SIZE_T)
{
    abort();
}

BOOL        WINAPI DuplicateHandle(HANDLE,HANDLE,HANDLE,HANDLE*,DWORD,BOOL,DWORD)
{
    abort();
}

SIZE_T      WINAPI VirtualQuery(LPCVOID,PMEMORY_BASIC_INFORMATION,SIZE_T)
{
    abort();
}

HRESULT WINAPI CreateStreamOnHGlobal (HGLOBAL hGlobal, BOOL fDeleteOnRelease, IStream** ppstm)
{
    abort();
}

BOOL        WINAPI UnmapViewOfFile(LPCVOID)
{
    abort();
}

DWORD       WINAPI GetVersion(void)
{
    abort();
}

DWORD       WINAPI SearchPathW(LPCWSTR,LPCWSTR,LPCWSTR,DWORD,LPWSTR,LPWSTR*)
{
    abort();
}

HRSRC       WINAPI FindResourceW(HMODULE,LPCWSTR,LPCWSTR)
{
    abort();
}

HGLOBAL     WINAPI LoadResource(HMODULE,HRSRC)
{
    abort();
}

LPVOID      WINAPI LockResource(HGLOBAL)
{
    abort();
}

DWORD       WINAPI SizeofResource(HMODULE,HRSRC)
{
    abort();
}

BOOL        WINAPI FreeResource(HGLOBAL)
{
    abort();
}

HANDLE      WINAPI CreateFileW(LPCWSTR,DWORD,DWORD,LPSECURITY_ATTRIBUTES,DWORD,DWORD,HANDLE)
{
    abort();
}

HANDLE      WINAPI CreateFileMappingW(HANDLE,LPSECURITY_ATTRIBUTES,DWORD,DWORD,DWORD,LPCWSTR)
{
    abort();
}

UINT        WINAPI GetProfileIntA(LPCSTR,LPCSTR,INT)
{
    abort();
}

UINT        WINAPI GetWindowsDirectoryW(LPWSTR,UINT)
{
    abort();
}

HRSRC       WINAPI FindResourceA(HMODULE,LPCSTR,LPCSTR)
{
    abort();
}

DWORD       WINAPI GetFileSize(HANDLE,LPDWORD)
{
    abort();
}

INT         WINAPI MulDiv(INT,INT,INT)
{
    abort();
}

BOOL        WINAPI SetCurrentDirectoryW(LPCWSTR lpPathName)
{
    abort();
}

UINT        WINAPI GetCurrentDirectoryW(UINT,LPWSTR)
{
    abort();
}

DWORD       WINAPI GetProcessVersion(DWORD dwProcessId)
{
    abort();
}

BOOL        WINAPI GetVersionExW(OSVERSIONINFOW* lpVersionInformation)
{
    abort();
}

HLOCAL      WINAPI LocalReAlloc(HLOCAL,SIZE_T,UINT)
{
    abort();
}

SIZE_T      WINAPI LocalSize(HLOCAL)
{
    abort();
}

LPVOID      WINAPI LocalLock(HLOCAL hMem)
{
    abort();
}

BOOL        WINAPI LocalUnlock(HLOCAL)
{
    abort();
}

HLOCAL      WINAPI LocalFree(HLOCAL)
{
    abort();
}

HLOCAL      WINAPI LocalAlloc(UINT,SIZE_T)
{
    abort();
}

LPVOID      WINAPI HeapReAlloc(HANDLE,DWORD,LPVOID,SIZE_T)
{
    abort();
}

BOOL        WINAPI GetModuleHandleExW(DWORD,LPCWSTR,HMODULE*)
{
    abort();
}

BOOL        WINAPI GetCPInfo(UINT,LPCPINFO)
{
    abort();
}

HMODULE     WINAPI LoadLibraryExW(LPCWSTR,HANDLE,DWORD)
{
    abort();
}

DWORD       WINAPI GetModuleFileNameW(HMODULE,LPWSTR,DWORD)
{
    abort();
}

UINT        WINAPI GetOEMCP(void)
{
    abort();
}

LSTATUS   WINAPI RegOpenKeyW(HKEY,LPCWSTR,PHKEY)
{
    abort();
}

LSTATUS   WINAPI RegGetValueW(HKEY,LPCWSTR,LPCWSTR,DWORD,LPDWORD,PVOID,LPDWORD)
{
    abort();
}

LSTATUS   WINAPI RegCloseKey(HKEY)
{
    abort();
}

BOOL        WINAPI IsValidLocale(LCID,DWORD)
{
    abort();
}

HANDLE      WINAPI FindFirstFileW(LPCWSTR,LPWIN32_FIND_DATAW)
{
    abort();
}

BOOL        WINAPI FindNextFileW(HANDLE,LPWIN32_FIND_DATAW)
{
    abort();
}

BOOL        WINAPI FindClose(HANDLE)
{
    abort();
}

UINT        WINAPI GetDriveTypeW(LPCWSTR)
{
    abort();
}

INT         WINAPI CompareStringW(LCID,DWORD,LPCWSTR,INT,LPCWSTR,INT)
{
    abort();
}

LANGID      WINAPI GetUserDefaultLangID(void)
{
    abort();
}

DWORD       WINAPI GetTickCount(void)
{
    abort();
}

ULONGLONG   WINAPI GetTickCount64(void)
{
    abort();
}

HRSRC       WINAPI FindResourceExW(HMODULE,LPCWSTR,LPCWSTR,WORD)
{
    abort();
}

UINT        WINAPI WinExec(LPCSTR,UINT)
{
    abort();
}

UINT        WINAPI GlobalGetAtomNameA(ATOM,LPSTR,INT)
{
    abort();
}

UINT        WINAPI GlobalGetAtomNameW(ATOM,LPWSTR,INT)
{
    abort();
}

BOOL        WINAPI QueryActCtxSettingsW(DWORD,HANDLE,const WCHAR*,const WCHAR*,WCHAR*,SIZE_T,SIZE_T*)
{
    abort();
}

void        WINAPI RegisterWaitForInputIdle(void*)
{
    abort();
}

UINT        WINAPI GetSystemDirectoryW(LPWSTR,UINT)
{
    abort();
}

BOOL        WINAPI Wow64DisableWow64FsRedirection(PVOID*)
{
    abort();
}

BOOL        WINAPI CreateProcessW(LPCWSTR,LPWSTR,LPSECURITY_ATTRIBUTES,LPSECURITY_ATTRIBUTES,BOOL,DWORD,LPVOID,LPCWSTR,LPSTARTUPINFOW,LPPROCESS_INFORMATION)
{
    abort();
}

BOOL        WINAPI Wow64RevertWow64FsRedirection(PVOID)
{
    abort();
}

DWORD       WINAPI GetModuleFileNameA(HMODULE,LPSTR,DWORD)
{
    abort();
}

DWORD WINAPI GetFileVersionInfoSizeW(LPCWSTR,LPDWORD)
{
    abort();
}

BOOL  WINAPI GetFileVersionInfoW(LPCWSTR,DWORD,DWORD,LPVOID)
{
    abort();
}

BOOL  WINAPI VerQueryValueW(LPCVOID,LPCWSTR,LPVOID*,PUINT)
{
    abort();
}

BOOL        WINAPI VirtualProtect(LPVOID,SIZE_T,DWORD,LPDWORD)
{
    abort();
}

LPVOID WINAPI CoTaskMemAlloc(SIZE_T size)
{
    abort();
}

void WINAPI CoTaskMemFree(LPVOID ptr)
{
    abort();
}

BOOL        WINAPI IsDebuggerPresent(void)
{
    abort();
}

VOID        WINAPI OutputDebugStringW(LPCWSTR)
{
    abort();
}

void *      WINAPI DecodePointer(void *)
{
    abort();
}

void        WINAPI RaiseException(DWORD,DWORD,DWORD,const ULONG_PTR *)
{
    abort();
}

LSTATUS   WINAPI RegOpenKeyExW(HKEY,LPCWSTR,DWORD,REGSAM,PHKEY)
{
    abort();
}

LONG WINAPI RegQueryValueExW(HKEY hKey, LPCWSTR lpValueName, LPDWORD lpReserved,
                             LPDWORD lpType, LPBYTE lpData, LPDWORD lpcbData)
{
    abort();
}

BOOL WINAPI IsBadCodePtr( FARPROC ptr )
{
    abort();
}

int __stdio_common_vswprintf_s(unsigned __int64 opts, wchar_t *str, size_t count, const wchar_t *format, va_list args)
{
    abort();
}

int __cdecl __stdio_common_vswprintf(unsigned __int64 opts, wchar_t *str, size_t count, const wchar_t *format, va_list args)
{
    abort();
}

int __cdecl __stdio_common_vswscanf(unsigned __int64 opts, const wchar_t *str, size_t count, const wchar_t *format, va_list args)
{
    abort();
}

PVOID WINAPI RtlAllocateHeap(PVOID HeapHandle, ULONG Flags, SIZE_T Size)
{
    abort();
}

BOOLEAN WINAPI RtlFreeHeap(PVOID HeapHandle, ULONG Flags, PVOID Address)
{
    abort();
}

ULONG WINAPI RtlNtStatusToDosError(NTSTATUS Status)
{
    abort();
}

ULONG WINAPI RtlGetLastWin32Error(void)
{
    abort();
}

VOID WINAPI RtlSetLastWin32Error(ULONG Win32Error)
{
    abort();
}

WCHAR WINAPI RtlDowncaseUnicodeChar(WCHAR SourceCharacter)
{
    abort();
}

const char *WINAPI ntdll_get_dos_file_name(void)
{
    abort();
}

const char *WINAPI ntdll_get_unix_file_name(void)
{
    abort();
}

const char *WINAPI ntdll_get_build_dir(void)
{
    abort();
}

const char *WINAPI ntdll_get_data_dir(void)
{
    abort();
}

HANDLE WINAPI CreateFileA(LPCSTR lpFileName, DWORD dwDesiredAccess, DWORD dwShareMode,
                          LPSECURITY_ATTRIBUTES lpSecurityAttributes, DWORD dwCreationDisposition,
                          DWORD dwFlagsAndAttributes, HANDLE hTemplateFile)
{
    abort();
}

BOOL WINAPI ReadFile(HANDLE hFile, LPVOID lpBuffer, DWORD nNumberOfBytesToRead,
                     LPDWORD lpNumberOfBytesRead, LPOVERLAPPED lpOverlapped)
{
    abort();
}

BOOL WINAPI WriteFile(HANDLE hFile, LPCVOID lpBuffer, DWORD nNumberOfBytesToWrite,
                      LPDWORD lpNumberOfBytesWritten, LPOVERLAPPED lpOverlapped)
{
    abort();
}

BOOL WINAPI GetFileSizeEx(HANDLE hFile, PLARGE_INTEGER lpFileSize)
{
    abort();
}

HANDLE WINAPI CreateFileMappingA(HANDLE hFile, LPSECURITY_ATTRIBUTES lpAttributes,
                                  DWORD flProtect, DWORD dwMaximumSizeHigh, DWORD dwMaximumSizeLow,
                                  LPCSTR lpName)
{
    abort();
}

BOOL WINAPI DeleteFileW(LPCWSTR lpFileName)
{
    abort();
}

UINT WINAPI GetTempFileNameW(LPCWSTR lpPathName, LPCWSTR lpPrefixString,
                              UINT uUnique, LPWSTR lpTempFileName)
{
    abort();
}

UINT WINAPI GetTempPathW(UINT nBufferLength, LPWSTR lpBuffer)
{
    abort();
}

DWORD WINAPI ExpandEnvironmentStringsW(LPCWSTR lpSrc, LPWSTR lpDst, DWORD nSize)
{
    abort();
}

DWORD WINAPI GetFileAttributesW(LPCWSTR lpFileName)
{
    abort();
}

BOOL WINAPI GetFileAttributesExW(LPCWSTR lpFileName, GET_FILEEX_INFO_LEVELS fInfoLevelId,
                                  LPVOID lpFileInformation)
{
    abort();
}

DWORD WINAPI GetFullPathNameW(LPCWSTR lpFileName, DWORD nBufferLength, LPWSTR lpBuffer,
                              LPWSTR *lpFilePart)
{
    abort();
}

BOOL WINAPI SetEndOfFile(HANDLE hFile)
{
    abort();
}

BOOL WINAPI LockFileEx(HANDLE hFile, DWORD dwFlags, DWORD dwReserved, DWORD nNumberOfBytesLow,
                        DWORD nNumberOfBytesHigh, LPOVERLAPPED lpOverlapped)
{
    abort();
}

BOOL WINAPI UnlockFileEx(HANDLE hFile, DWORD dwReserved, DWORD nNumberOfBytesLow,
                          DWORD nNumberOfBytesHigh, LPOVERLAPPED lpOverlapped)
{
    abort();
}

VOID WINAPI Sleep(DWORD dwMilliseconds)
{
    abort();
}

LCID WINAPI GetThreadLocale(void)
{
    abort();
}

LCID WINAPI GetSystemDefaultLCID(void)
{
    abort();
}

LSTATUS WINAPI RegCreateKeyExW(HKEY hKey, LPCWSTR lpSubKey, DWORD Reserved,
                                LPWSTR lpClass, DWORD dwOptions,
                                REGSAM samDesired, LPSECURITY_ATTRIBUTES lpSecurityAttributes,
                                PHKEY phkResult, LPDWORD lpdwDisposition)
{
    abort();
}

LSTATUS WINAPI RegOpenKeyExA(HKEY hKey, LPCSTR lpSubKey, DWORD ulOptions,
                              REGSAM samDesired, PHKEY phkResult)
{
    abort();
}

LSTATUS WINAPI RegQueryInfoKeyW(HKEY hKey, LPWSTR lpClass, LPDWORD lpcClass,
                                 LPDWORD lpReserved, LPDWORD lpcSubKeys,
                                 LPDWORD lpcbMaxSubKeyLen, LPDWORD lpcbMaxClassLen,
                                 LPDWORD lpcValues, LPDWORD lpcbMaxValueNameLen,
                                 LPDWORD lpcbMaxValueLen, LPDWORD lpcbSecurityDescriptor,
                                 PFILETIME lpLastWriteTime)
{
    abort();
}

VOID WINAPI GetSystemTime(LPSYSTEMTIME lpSystemTime)
{
    abort();
}

VOID WINAPI GetSystemTimeAsFileTime(LPFILETIME lpSystemTimeAsFileTime)
{
    abort();
}

DWORD WINAPI GetEnvironmentVariableW(LPCWSTR lpName, LPWSTR lpBuffer, DWORD nSize)
{
    abort();
}

BOOL WINAPI IsBadReadPtr(const VOID *lp, UINT_PTR ucb)
{
    abort();
}

INT WINAPI lstrcmpA(LPCSTR lpString1, LPCSTR lpString2)
{
    abort();
}

INT WINAPI lstrcmpW(LPCWSTR lpString1, LPCWSTR lpString2)
{
    abort();
}

INT WINAPI lstrcmpiA(LPCSTR lpString1, LPCSTR lpString2)
{
    abort();
}

INT WINAPI lstrcmpiW(LPCWSTR lpString1, LPCWSTR lpString2)
{
    abort();
}

BOOL WINAPI IsWow64Process(HANDLE hProcess, PBOOL Wow64Process)
{
    abort();
}

DWORD WINAPI GetFinalPathNameByHandleW(HANDLE hFile, LPWSTR lpszFilePath,
                                        DWORD cchFilePath, DWORD dwFlags)
{
    abort();
}

VOID WINAPI DebugBreak(void)
{
    abort();
}

INT WINAPI GetNumberFormatW(LCID Locale, DWORD dwFlags, LPCWSTR lpValue,
                             const NUMBERFMTW *lpFormat, LPWSTR lpNumberStr, INT cchNumber)
{
    abort();
}

INT WINAPI GetTimeFormatW(LCID Locale, DWORD dwFlags, const SYSTEMTIME *lpTime,
                           LPCWSTR lpFormat, LPWSTR lpTimeStr, INT cchTime)
{
    abort();
}

INT WINAPI GetCurrencyFormatW(LCID Locale, DWORD dwFlags, LPCWSTR lpValue,
                               const CURRENCYFMTW *lpFormat, LPWSTR lpCurrencyStr, INT cchCurrency)
{
    abort();
}

INT WINAPI CompareStringOrdinal(LPCWSTR lpString1, int cchCount1, LPCWSTR lpString2,
                                 int cchCount2, BOOL bCaseSensitive)
{
    abort();
}

BOOL WINAPI FindActCtxSectionStringW(ULONG Flags, CONST GUID *pControllingDllModule,
                                      ULONG ulSectionId, PCWSTR pStringToFind,
                                      ACTCTX_SECTION_KEYED_DATA *pActCtxSectionData)
{
    abort();
}

BOOL WINAPI InitOnceExecuteOnce(PINIT_ONCE InitOnce, PINIT_ONCE_FN InitFn,
                                 PVOID Parameter, PVOID *Context)
{
    abort();
}

BOOL WINAPI HeapValidate(HANDLE HeapHandle, DWORD Flags, LPCVOID HeapInformation)
{
    abort();
}

int _strnicmp(const char *s1, const char *s2, size_t max)
{
    abort();
}

locale_t _create_locale(unsigned int category, const char *locale)
{
    abort();
}

void _free_locale(locale_t loc)
{
    abort();
}

SIZE_T WINAPI HeapSize(HANDLE hHeap, DWORD dwFlags, LPCVOID lpMem)
{
    abort();
}

BOOL WINAPI DisableThreadLibraryCalls(HMODULE hModule)
{
    abort();
}

LCID WINAPI ConvertDefaultLocale(LCID plcid)
{
    abort();
}

UINT WINAPI GetACP(void)
{
    abort();
}

INT WINAPI GetProfileStringW(LPCWSTR lpAppName, LPCWSTR lpKeyName, LPCWSTR lpDefault,
                              LPWSTR lpReturnedString, UINT nSize)
{
    abort();
}

BOOL WINAPI GetStringTypeW(DWORD dwInfoType, LPCWSTR lpSrcStr, INT cchSrc, LPWORD lpCharTypes)
{
    abort();
}

BOOL WINAPI ClosePrinter(HANDLE hPrinter)
{
    abort();
}

BOOL WINAPI OpenPrinterW(LPWSTR lpPrinterName, HANDLE *phPrinter,
                          LPPRINTER_DEFAULTSW pDefault)
{
    abort();
}

BOOL WINAPI ReadPrinter(HANDLE hPrinter, LPVOID buf, DWORD n, LPDWORD read)
{
    abort();
}

BOOL WINAPI WritePrinter(HANDLE hPrinter, LPVOID pBuf, DWORD cbBuf, LPDWORD lpdwBytesWritten)
{
    abort();
}

DWORD WINAPI StartDocPrinterW(HANDLE hPrinter, DWORD Level, LPBYTE pDocInfo)
{
    abort();
}

BOOL WINAPI EndDocPrinter(HANDLE hPrinter)
{
    abort();
}

BOOL WINAPI StartPagePrinter(HANDLE hPrinter)
{
    abort();
}

BOOL WINAPI EndPagePrinter(HANDLE hPrinter)
{
    abort();
}

BOOL WINAPI AbortPrinter(HANDLE hPrinter)
{
    abort();
}

BOOL WINAPI ResetPrinterW(HANDLE hPrinter, LPPRINTER_DEFAULTSW pDefault)
{
    abort();
}

LONG WINAPI SeekPrinter(HANDLE hPrinter, LONG byteCount, DWORD method)
{
    abort();
}

LPWSTR WINAPI StartDocDlgW(HANDLE hPrinter, DOCINFOW *docInfo)
{
    abort();
}

BOOL WINAPI ActivateActCtx(HANDLE hActCtx, ULONG_PTR *lpCookie)
{
    abort();
}

BOOL WINAPI DeactivateActCtx(DWORD dwFlags, ULONG_PTR ulCookie)
{
    abort();
}

BOOL WINAPI FindActCtxSectionGuid(ULONG dwFlags, CONST GUID *pControllingDllModule,
                                    ULONG ulSectionId, CONST GUID *pGuidToFind,
                                    ACTCTX_SECTION_KEYED_DATA *pActCtxSectionData)
{
    abort();
}

VOID WINAPI ReleaseActCtx(HANDLE ulCookie)
{
    abort();
}

WINBASEAPI BOOL        WINAPI SetFilePointerEx(HANDLE,LARGE_INTEGER,LARGE_INTEGER*,DWORD)
{
    abort();
}

#include "rpc.h"

RPC_STATUS WINAPI UuidCreate(UUID *Uuid)
{
    abort();
}

void rpc_start_remoting(struct apartment *apt)
{
    abort();
}
