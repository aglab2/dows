#define INITGUID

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

WINBASEAPI BOOL        WINAPI InitializeCriticalSectionAndSpinCount(CRITICAL_SECTION *,DWORD)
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

void WINAPI memmove_s(void *dst, size_t size, const void *src, size_t count)
{
    abort();
}

void WINAPI memcpy_s(void *dst, size_t size, const void *src, size_t count)
{
    abort();
}

void *WINAPI _recalloc(void *ptr, size_t count, size_t size)
{
    abort();
}

DWORD WINAPI WaitForSingleObject(HANDLE hHandle, DWORD dwMilliseconds)
{
    abort();
}

DWORD WINAPI WaitForMultipleObjects(DWORD nCount, const HANDLE *pHandles, BOOL bWaitAll, DWORD dwMilliseconds)
{
    abort();
}

DWORD WINAPI WaitForMultipleObjectsEx(DWORD nCount, const HANDLE *pHandles, BOOL bWaitAll, DWORD dwMilliseconds, BOOL fAlertable)
{
    abort();
}

DWORD WINAPI MsgWaitForMultipleObjectsEx(DWORD nCount, const HANDLE *pHandles, DWORD dwMilliseconds, DWORD wakeMask, DWORD flags)
{
    abort();
}

HANDLE WINAPI CreateThread(LPSECURITY_ATTRIBUTES lpThreadAttributes, SIZE_T dwStackSize, LPTHREAD_START_ROUTINE lpStartAddress, LPVOID lpParameter, DWORD dwCreationFlags, LPDWORD lpThreadId)
{
    abort();
}

BOOL WINAPI PostThreadMessageW(DWORD idThread, UINT Msg, WPARAM wParam, LPARAM lParam)
{
    abort();
}

HANDLE WINAPI CreateEventW(LPSECURITY_ATTRIBUTES lpEventAttributes, BOOL bManualReset, BOOL bInitialState, LPCWSTR lpName)
{
    abort();
}

BOOL WINAPI SetEvent(HANDLE hEvent)
{
    abort();
}

BOOL WINAPI ResetEvent(HANDLE hEvent)
{
    abort();
}

NTSTATUS WINAPI NtDeviceIoControlFile(HANDLE FileHandle, HANDLE Event, PIO_APC_ROUTINE ApcRoutine, PVOID ApcContext, PIO_STATUS_BLOCK IoStatusBlock, ULONG IoControlCode, PVOID InputBuffer, ULONG InputBufferLength, PVOID OutputBuffer, ULONG OutputBufferLength)
{
    abort();
}

NTSTATUS WINAPI NtCallbackReturn(PVOID RecoveryContext, ULONG RecoveryContextSize, NTSTATUS Status)
{
    abort();
}

NTSYSAPI NTSTATUS  WINAPI NtInitializeNlsFiles(void**,LCID*,LARGE_INTEGER*)
{
    abort();
}

NTSYSAPI NTSTATUS  WINAPI NtQueryDefaultLocale(BOOLEAN,LCID*)
{
    abort();
}

NTSYSAPI NTSTATUS  WINAPI NtDelayExecution(BOOLEAN,const LARGE_INTEGER*)
{
    abort();
}

NTSYSAPI ULONG     WINAPI NtGetTickCount(VOID)
{
    abort();
}

NTSYSAPI NTSTATUS  WINAPI NtMapViewOfSection(HANDLE,HANDLE,PVOID*,ULONG_PTR,SIZE_T,const LARGE_INTEGER*,SIZE_T*,SECTION_INHERIT,ULONG,ULONG)
{
    abort();
}

NTSTATUS WINAPI NtQuerySystemInformation(SYSTEM_INFORMATION_CLASS SystemInformationClass, PVOID SystemInformation, ULONG SystemInformationLength, PULONG ReturnLength)
{
    abort();
}

NTSYSAPI NTSTATUS  WINAPI NtOpenKey(PHANDLE,ACCESS_MASK,const OBJECT_ATTRIBUTES *)
{
    abort();
}

NTSYSAPI NTSTATUS  WINAPI NtOpenKeyEx(PHANDLE,ACCESS_MASK,const OBJECT_ATTRIBUTES*,ULONG)
{
    abort();
}

NTSTATUS WINAPI NtQueryKey(HANDLE KeyHandle, KEY_INFORMATION_CLASS KeyInformationClass, PVOID KeyInformation, ULONG Length, PULONG ResultLength)
{
    abort();
}

NTSYSAPI NTSTATUS  WINAPI NtQueryFullAttributesFile(const OBJECT_ATTRIBUTES*,FILE_NETWORK_OPEN_INFORMATION*)
{
    abort();
}

NTSTATUS WINAPI NtQueryInformationAtom(ATOM Atom, ATOM_INFORMATION_CLASS AtomInformationClass, PVOID AtomInformation, ULONG AtomInformationLength, PULONG ReturnLength)
{
    abort();
}

NTSYSAPI NTSTATUS  WINAPI NtSetEvent(HANDLE,LONG*)
{
    abort();
}

NTSTATUS WINAPI NtEnumerateKey(HANDLE KeyHandle, ULONG Index, KEY_INFORMATION_CLASS KeyInformationClass, PVOID KeyInformation, ULONG Length, PULONG ResultLength)
{
    abort();
}

NTSYSAPI NTSTATUS  WINAPI NtQueryValueKey(HANDLE,const UNICODE_STRING *,KEY_VALUE_INFORMATION_CLASS,void *,DWORD,DWORD *)
{
    abort();
}

NTSTATUS WINAPI NtAllocateVirtualMemory(HANDLE ProcessHandle, PVOID *BaseAddress, ULONG_PTR ZeroBits, PSIZE_T RegionSize, ULONG AllocationType, ULONG Protect)
{
    abort();
}

NTSTATUS WINAPI NtFreeVirtualMemory(HANDLE ProcessHandle, PVOID *BaseAddress, PSIZE_T RegionSize, ULONG FreeType)
{
    abort();
}

NTSYSAPI NTSTATUS  WINAPI NtWaitForMultipleObjects(ULONG,const HANDLE*,WAIT_TYPE,BOOLEAN,const LARGE_INTEGER*)
{
    abort();
}

NTSYSAPI NTSTATUS  WINAPI NtWaitForSingleObject(HANDLE,BOOLEAN,const LARGE_INTEGER*)
{
    abort();
}

NTSTATUS WINAPI NtGetContextThread(HANDLE ThreadHandle, PCONTEXT ThreadContext)
{
    abort();
}

NTSTATUS WINAPI NtQueryInformationToken(HANDLE TokenHandle, TOKEN_INFORMATION_CLASS TokenInformationClass, PVOID TokenInformation, ULONG TokenInformationLength, PULONG ReturnLength)
{
    abort();
}

NTSTATUS WINAPI NtCompareObjects(HANDLE Object1, HANDLE Object2)
{
    abort();
}

NTSTATUS WINAPI NtUnmapViewOfSection(HANDLE ProcessHandle, PVOID BaseAddress)
{
    abort();
}

NTSTATUS WINAPI NtOpenFile(PHANDLE FileHandle, ACCESS_MASK DesiredAccess, OBJECT_ATTRIBUTES *ObjectAttributes, PIO_STATUS_BLOCK IoStatusBlock, ULONG ShareAccess, ULONG OpenOptions)
{
    abort();
}

NTSYSAPI NTSTATUS  WINAPI NtCreateKey(PHANDLE,ACCESS_MASK,const OBJECT_ATTRIBUTES*,ULONG,const UNICODE_STRING*,ULONG,PULONG)
{
    abort();
}

NTSYSAPI NTSTATUS  WINAPI NtSetValueKey(HANDLE,const UNICODE_STRING *,ULONG,ULONG,const void *,ULONG)
{
    abort();
}

NTSTATUS WINAPI NtDeleteKey(HANDLE KeyHandle)
{
    abort();
}

NTSYSAPI NTSTATUS  WINAPI NtDeleteValueKey(HANDLE,const UNICODE_STRING *)
{
    abort();
}

NTSYSAPI NTSTATUS  WINAPI NtOpenDirectoryObject(PHANDLE,ACCESS_MASK,const OBJECT_ATTRIBUTES*)
{
    abort();
}

NTSTATUS WINAPI NtEnumerateValueKey(HANDLE KeyHandle, ULONG Index, KEY_VALUE_INFORMATION_CLASS KeyValueInformationClass, PVOID KeyValueInformation, ULONG Length, PULONG ResultLength)
{
    abort();
}

NTSTATUS WINAPI NtQueryObject(HANDLE Handle, OBJECT_INFORMATION_CLASS ObjectInformationClass, PVOID ObjectInformation, ULONG ObjectInformationLength, PULONG ReturnLength)
{
    abort();
}

NTSTATUS WINAPI NtQueryPerformanceCounter(LARGE_INTEGER *PerformanceCounter, PLARGE_INTEGER PerformanceFrequency)
{
    abort();
}

NTSYSAPI NTSTATUS  WINAPI NtCreateMutant(HANDLE*,ACCESS_MASK,const OBJECT_ATTRIBUTES*,BOOLEAN)
{
    abort();
}

NTSTATUS WINAPI NtReleaseMutant(HANDLE MutantHandle, PLONG PreviousCount)
{
    abort();
}

NTSTATUS WINAPI NtYieldExecution(void)
{
    abort();
}

NTSTATUS WINAPI NtClose(HANDLE Handle)
{
    abort();
}

NTSTATUS WINAPI NtResumeThread(HANDLE ThreadHandle, PULONG SuspendCount)
{
    abort();
}

NTSTATUS WINAPI NtAllocateLocallyUniqueId(PLUID Luid)
{
    abort();
}

NTSTATUS WINAPI NtRaiseException(PEXCEPTION_RECORD ExceptionRecord, PCONTEXT ContextRecord, BOOL FirstChance)
{
    abort();
}

NTSYSAPI NTSTATUS  WINAPI NtQueryDirectoryFile(HANDLE,HANDLE,PIO_APC_ROUTINE,PVOID,PIO_STATUS_BLOCK,PVOID,ULONG,FILE_INFORMATION_CLASS,BOOLEAN,PUNICODE_STRING,BOOLEAN)
{
    abort();
}

NTSYSAPI NTSTATUS  WINAPI NtOpenSection(HANDLE*,ACCESS_MASK,const OBJECT_ATTRIBUTES*)
{
    abort();
}

NTSTATUS  WINAPI NtGetNlsSectionPtr(ULONG,ULONG,void*,void**,SIZE_T*)
{
    abort();
}

NTSYSAPI NTSTATUS  WINAPI NtCreateUserProcess(HANDLE*,HANDLE*,ACCESS_MASK,ACCESS_MASK,OBJECT_ATTRIBUTES*,OBJECT_ATTRIBUTES*,ULONG,ULONG,RTL_USER_PROCESS_PARAMETERS*,PS_CREATE_INFO*,PS_ATTRIBUTE_LIST*)
{
    abort();
}

NTSYSAPI NTSTATUS  WINAPI NtAddAtom(const WCHAR*,ULONG,RTL_ATOM*)
{
    abort();
}

NTSTATUS WINAPI NtDuplicateObject(HANDLE SourceProcessHandle, HANDLE SourceHandle, HANDLE TargetProcessHandle, PHANDLE TargetHandle, ACCESS_MASK DesiredAccess, ULONG HandleAttributes, ULONG Options)
{
    abort();
}

// ==================== Rtl Functions ====================
VOID WINAPI RtlInitUnicodeString(PUNICODE_STRING DestinationString, PCWSTR SourceString)
{
    abort();
}

VOID WINAPI RInitAnsiString(PANSI_STRING DestinationString, PCSZ SourceString)
{
    abort();
}

NTSYSAPI void      WINAPI RtlFreeUnicodeString(PUNICODE_STRING)
{
    abort();
}

BOOLEAN WINAPI RtlCreateUnicodeStringFromAsciiz(PUNICODE_STRING DestinationString, PCSZ SourceString)
{
    abort();
}

NTSYSAPI NTSTATUS  WINAPI RtlAnsiStringToUnicodeString(PUNICODE_STRING,PCANSI_STRING,BOOLEAN)
{
    abort();
}

NTSYSAPI NTSTATUS  WINAPI RtlUnicodeToMultiByteN(LPSTR,DWORD,LPDWORD,LPCWSTR,DWORD)
{
    abort();
}

NTSYSAPI NTSTATUS  WINAPI RtlUnicodeToMultiByteSize(PULONG,PCWSTR,ULONG)
{
    abort();
}

NTSYSAPI NTSTATUS  WINAPI RtlMultiByteToUnicodeN(LPWSTR,DWORD,LPDWORD,LPCSTR,DWORD)
{
    abort();
}

NTSYSAPI NTSTATUS  WINAPI RtlMultiByteToUnicodeSize(DWORD*,LPCSTR,ULONG)
{
    abort();
}

NTSYSAPI NTSTATUS  WINAPI RtlUnicodeToUTF8N(LPSTR,DWORD,LPDWORD,LPCWSTR,DWORD)
{
    abort();
}

NTSYSAPI NTSTATUS  WINAPI RtlUTF8ToUnicodeN(WCHAR*,DWORD,DWORD*,const char*,DWORD)
{
    abort();
}

NTSYSAPI PVOID     WINAPI RtlImageDirectoryEntryToData(HMODULE,BOOL,WORD,ULONG *)
{
    abort();
}

NTSYSAPI PIMAGE_NT_HEADERS WINAPI RtlImageNtHeader(HMODULE)
{
    abort();
}

NTSYSAPI PVOID     WINAPI RtlImageRvaToVa(const IMAGE_NT_HEADERS *,HMODULE,DWORD,IMAGE_SECTION_HEADER **)
{
    abort();
}

NTSYSAPI WCHAR     WINAPI RtlUpcaseUnicodeChar(WCHAR)
{
    abort();
}

NTSYSAPI NTSTATUS  WINAPI RtlUnicodeToCustomCPN(CPTABLEINFO*,char*,DWORD,DWORD*,const WCHAR*,DWORD)
{
    abort();
}

NTSYSAPI NTSTATUS  WINAPI RtlCustomCPToUnicodeN(CPTABLEINFO*,WCHAR*,DWORD,DWORD*,const char*,DWORD)
{
    abort();
}

NTSYSAPI void      WINAPI RtlInitCodePageTable(USHORT*,CPTABLEINFO*)
{
    abort();
}

NTSYSAPI NTSTATUS  WINAPI RtlFindActivationContextSectionString(ULONG,const GUID*,ULONG,const UNICODE_STRING*,PVOID)
{
    abort();
}

NTSYSAPI NTSTATUS  WINAPI RtlInitializeNtUserPfn(const void*,ULONG,const void*,ULONG,const void*,ULONG)
{
    abort();
}

NTSYSAPI NTSTATUS  WINAPI RtlRetrieveNtUserPfn(const void**,const void**,const void**)
{
    abort();
}

PPEB WINAPI RtlGetCurrentPeb(void)
{
    abort();
}

NTSYSAPI BOOLEAN   WINAPI RtlDosPathNameToNtPathName_U(PCWSTR,PUNICODE_STRING,PWSTR*,CURDIR*)
{
    abort();
}

void WINAPI RtlInitAnsiString(PANSI_STRING target, PCSZ source)
{
    abort();
}

WINUSERAPI LPSTR       WINAPI CharUpperA(LPSTR)
{
    abort();
}

LPWSTR WINAPI CharUpperW(LPWSTR)
{
    abort();
}

LPSTR WINAPI CharLowerA(LPSTR)
{
    abort();
}

LPWSTR WINAPI CharLowerW(LPWSTR)
{
    abort();
}

DWORD WINAPI CharUpperBuffW(LPWSTR,DWORD)
{
    abort();
}

DWORD WINAPI CharLowerBuffW(LPWSTR,DWORD)
{
    abort();
}

BOOL WINAPI EnumWindowStationsW(WINSTAENUMPROCW,LPARAM)
{
    abort();
}

BOOL WINAPI EnumDesktopsW(HWINSTA,DESKTOPENUMPROCW,LPARAM)
{
    abort();
}

HWINSTA WINAPI OpenWindowStationW(LPCWSTR,BOOL,ACCESS_MASK)
{
    abort();
}

BOOL WINAPI open_winstation_desktop(void)
{
    abort();
}

struct _TEB * WINAPI NtCurrentTeb(void)
{
    abort();
}

HANDLE WINAPI PsGetCurrentThreadId(void)
{
    abort();
}

HANDLE WINAPI PsGetCurrentProcessId(void)
{
    abort();
}

BOOL WINAPI I_ScRegisterDeviceNotification(HANDLE hRecipient, void *NotifyFilter, DWORD Flags)
{
    abort();
}

BOOL WINAPI I_ScUnregisterDeviceNotification(HANDLE hRecipient, HANDLE hRegistrationHandle)
{
    abort();
}

BOOL WINAPI WDML_NotifyThreadDetach(void)
{
    abort();
}

// ==================== Wine internal ====================
void __wine_exception_handler(void)
{
    abort();
}

void __wine_exception_handler_all(void)
{
    abort();
}

void __wine_exception_handler_page_fault(void)
{
    abort();
}

int __wine_setjmpex(void)
{
    abort();
}

VOID WINAPI KeUserModeCallback(ULONG FunctionIndex, PVOID Argument, ULONG ArgumentLength, PULONG ReturnLength, PVOID ReturnValue)
{
    abort();
}

NTSTATUS WINAPI wine_server_call(struct rpc_request *req)
{
    abort();
}

NTSTATUS WINAPI wine_server_handle_to_fd(int handle, int *fd)
{
    abort();
}

NTSTATUS WINAPI wine_server_send_fd(int handle, int fd)
{
    abort();
}

// ==================== OLE32 ====================
HRESULT WINAPI OLE32_DllRegisterServer(void)
{
    abort();
}

HRESULT WINAPI OLE32_DllUnregisterServer(void)
{
    abort();
}

HRESULT WINAPI OLE32_DllGetClassObject(REFCLSID rclsid, REFIID riid, LPVOID *ppv)
{
    abort();
}

HRESULT WINAPI RegSetValueW(HKEY hKey, LPCWSTR lpSubKey, DWORD dwType, LPCWSTR lpData, DWORD cbData)
{
    abort();
}

HRESULT WINAPI RegSetValueExW(HKEY hKey, LPCWSTR lpValueName, DWORD Reserved, DWORD dwType, const BYTE *lpData, DWORD cbData)
{
    abort();
}

LSTATUS WINAPI RegQueryValueW(HKEY,LPCWSTR,LPWSTR,LPLONG)
{
    abort();
}

LSTATUS WINAPI RegQueryValueA(HKEY,LPCSTR,LPSTR,LPLONG)
{
    abort();
}

HRESULT WINAPI RegEnumKeyW(HKEY hKey, DWORD dwIndex, LPWSTR lpName, DWORD cchName)
{
    abort();
}

HRESULT WINAPI RegEnumKeyExW(HKEY hKey, DWORD dwIndex, LPWSTR lpName, LPDWORD lpcchName, LPDWORD lpReserved, LPWSTR lpClass, LPDWORD lpcchClass, PFILETIME lpftLastWriteTime)
{
    abort();
}

HRESULT WINAPI RegDeleteKeyW(HKEY hKey, LPCWSTR lpSubKey)
{
    abort();
}

HRESULT WINAPI RegEnumValueW(HKEY hKey, DWORD dwIndex, LPWSTR lpValueName, LPDWORD lpcchValueName, LPDWORD lpReserved, LPDWORD lpType, LPBYTE lpData, LPDWORD lpcbData)
{
    abort();
}

HRESULT WINAPI PathCchFindExtension(PWSTR pszPath, ULONG cchPath, PWSTR *ppszEnd, PWSTR *ppszExtension)
{
    abort();
}

// ==================== OLEAUT32 ====================
HRESULT WINAPI OLEAUTPS_DllGetClassObject(REFCLSID rclsid, REFIID riid, LPVOID *ppv)
{
    abort();
}

HRESULT WINAPI OLEAUTPS_DllRegisterServer(void)
{
    abort();
}

HRESULT WINAPI OLEAUTPS_DllUnregisterServer(void)
{
    abort();
}

HRESULT WINAPI OLEAUTPS_DllMain(HINSTANCE hInst, ULONG ulReason, LPVOID lpvReserved)
{
    abort();
}

HRESULT WINAPI CreatePropertySheetPageW(void *ppsp)
{
    abort();
}

HRESULT WINAPI PropertySheetW(void **ppsps, HWND hwndParent, LPCWSTR caption)
{
    abort();
}

HRESULT WINAPI CreateStubFromTypeInfo(void *ptinfo, REFIID riid, LPVOID *ppv)
{
    abort();
}

HRESULT WINAPI CreateProxyFromTypeInfo(void *pUnk, void *ptinfo, REFIID riid, DWORD dwDestContext, void *pvDestContext, DWORD mshlflags, void **ppUnk)
{
    abort();
}

HRESULT WINAPI CreateURLMoniker(void *pbc, void *pmkURL, void **ppmk)
{
    abort();
}

HRESULT WINAPI WICConvertBitmapSource(REFGUID srcFormat, void *pISrc, void **ppIBitmapConverted)
{
    abort();
}

HRESULT WINAPI WICCreateImagingFactory_Proxy(void **ppFactory)
{
    abort();
}

HRESULT WINAPI CoInternetParseUrl(void *pzString, DWORD ParseAction, DWORD dwFlags, PWSTR pzResult, DWORD cchResult, DWORD *pcchResult, DWORD dwReserved)
{
    abort();
}

HRESULT WINAPI LZOpenFileW(LPCWSTR lpFileName, LPOFSTRUCT lpOFStruct, UINT uStyle)
{
    abort();
}

LONG WINAPI LZRead(HFILE hf, LPSTR lpBuffer, LONG lBytesToRead)
{
    abort();
}

LONG WINAPI LZSeek(LONG lOffset, int iOrigin)
{
    abort();
}

LONG WINAPI LZClose(HFILE hf)
{
    abort();
}

HRESULT WINAPI RegDeleteKeyExW(HKEY hKey, LPCWSTR lpSubKey, REGSAM samDesired, DWORD dwReserved)
{
    abort();
}

HRESULT WINAPI RegEnumKeyExA(HKEY hKey, DWORD dwIndex, LPSTR lpName, LPDWORD lpcchName, LPDWORD lpReserved, LPSTR lpClass, LPDWORD lpcchClass, PFILETIME lpftLastWriteTime)
{
    abort();
}

HRESULT WINAPI RegQueryValueExA(HKEY hKey, LPCSTR lpValueName, LPDWORD lpReserved, LPDWORD lpType, LPBYTE lpData, LPDWORD lpcbData)
{
    abort();
}

// ==================== IDL / NDR ====================
HRESULT WINAPI CStdStubBuffer_Release(void *pStub)
{
    abort();
}

HRESULT WINAPI CStdStubBuffer2_Release(void *pStub)
{
    abort();
}

HRESULT WINAPI ICatInformation_EnumClassesOfCategories_Stub(void)
{
    abort();
}

HRESULT WINAPI ICatInformation_EnumClassesOfCategories_Proxy(void)
{
    abort();
}

HRESULT WINAPI ICatInformation_IsClassOfCategories_Stub(void)
{
    abort();
}

HRESULT WINAPI ICatInformation_IsClassOfCategories_Proxy(void)
{
    abort();
}

HRESULT WINAPI IEnumSTATPROPSETSTG_Next_Stub(void)
{
    abort();
}

HRESULT WINAPI IEnumSTATPROPSETSTG_Next_Proxy(void)
{
    abort();
}

HRESULT WINAPI IEnumSTATPROPSTG_Next_Stub(void)
{
    abort();
}

HRESULT WINAPI IEnumSTATPROPSTG_Next_Proxy(void)
{
    abort();
}

HRESULT WINAPI NdrClientCall2(PVOID PfnClientCall, const void *FormatString, ...)
{
    abort();
}

HRESULT WINAPI ndr_stubless_client_call(const void *FormatString, ...)
{
    abort();
}

HRESULT WINAPI create_proxy(void)
{
    abort();
}

HRESULT WINAPI create_stub(void)
{
    abort();
}

HRESULT WINAPI plugplay_rpc_handle_rundown(void)
{
    abort();
}

HRESULT WINAPI UuidFromStringW(RPC_WSTR StringUuid, UUID *Uuid)
{
    abort();
}

BOOL WINAPI RegOpenKeyA(HKEY hKey, LPCSTR lpSubKey, PHKEY phkResult)
{
    abort();
}

NTSTATUS WINAPI LdrLoadDll(LPCWSTR, DWORD *, const UNICODE_STRING*, HMODULE*)
{
    abort();
}

NTSTATUS WINAPI LdrGetDllFullName(HMODULE BaseAddress, PUNICODE_STRING FullPath)
{
    abort();
}

NTSTATUS WINAPI LdrQueryImageFileExecutionOptions(const UNICODE_STRING*,LPCWSTR,ULONG,void*,ULONG,ULONG*)
{
    abort();
}

NTSYSAPI NTSTATUS  WINAPI NtQuerySystemTime(PLARGE_INTEGER)
{
    abort();
}

const GUID GUID_NULL = { 0x00000000, 0x0000, 0x0000, { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 } };

const void *__ImageBase;

HRESULT CALLBACK IServiceProvider_QueryService_Proxy(
    void* This,
    REFGUID guidService,
    REFIID riid,
    void** ppvObject)
{
    abort();
}

HRESULT __RPC_STUB IServiceProvider_QueryService_Stub(
    void* This,
    REFGUID guidService,
    REFIID riid,
    void** ppvObject)
{
    abort();
}

DEFINE_OLEGUID(IID_StdOle, 0x00020430,0,0);
DEFINE_GUID(CLSID_StdComponentCategoriesMgr, 0x0002e005, 0x00, 0x00, 0xc0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46);

// ==================== COM/ROT symbols ====================
struct _IUnknown; typedef struct _IUnknown IUnknown;
struct _IEnumRunning; typedef struct _IEnumRunning IEnumRunning;

typedef HANDLE SC_HANDLE;
typedef HANDLE SERVICE_STATUS_HANDLE;
typedef DWORD SC_STATUS_TYPE;

HRESULT WINAPI IrotRegister(IUnknown *pUnk, LPDWORD pdwRegister)
{
    abort();
}

HRESULT WINAPI IrotRevoke(DWORD dwRegister)
{
    abort();
}

HRESULT WINAPI IrotGetObject(LPCWSTR pszDisplayName, IUnknown **ppUnk)
{
    abort();
}

DWORD WINAPI IrotIsRunning(LPCWSTR pszDisplayName)
{
    abort();
}

HRESULT WINAPI IrotGetTimeOfLastChange(LPCWSTR pszDisplayName, FILETIME *pft)
{
    abort();
}

HRESULT WINAPI IrotNoteChangeTime(DWORD dwRegister, FILETIME *pft)
{
    abort();
}

HRESULT WINAPI IrotEnumRunning(IEnumRunning **ppEnum)
{
    abort();
}

// ==================== RPC symbols ====================
RPC_STATUS WINAPI I_RpcExceptionFilter(ULONG FaultCode)
{
    abort();
}

RPC_STATUS WINAPI I_RpcGetBuffer(RPC_MESSAGE *Message)
{
    abort();
}

RPC_STATUS WINAPI I_RpcSendReceive(RPC_MESSAGE *Message)
{
    abort();
}

RPC_STATUS WINAPI I_RpcFreeBuffer(RPC_MESSAGE *Message)
{
    abort();
}

RPC_STATUS WINAPI RpcStringBindingComposeW(RPC_WSTR ObjUuid, RPC_WSTR Protseq, RPC_WSTR NetworkAddr, RPC_WSTR Endpoint, RPC_WSTR Options, RPC_WSTR *StringBinding)
{
    abort();
}

RPC_STATUS WINAPI RpcBindingFromStringBindingW(RPC_WSTR StringBinding, RPC_BINDING_HANDLE *BindingHandle)
{
    abort();
}

RPC_STATUS WINAPI RpcBindingFree(RPC_BINDING_HANDLE *BindingHandle)
{
    abort();
}

RPC_STATUS WINAPI RpcBindingSetObject(RPC_BINDING_HANDLE Binding, UUID *ObjectUuid)
{
    abort();
}

RPC_STATUS WINAPI RpcBindingInqObject(RPC_BINDING_HANDLE Binding, UUID *ObjectUuid)
{
    abort();
}

RPC_STATUS WINAPI RpcServerUseProtseqEpW(RPC_WSTR ProtocolSeq, unsigned MaxCalls, RPC_WSTR Endpoint, void *SecurityDescriptor)
{
    abort();
}

RPC_STATUS WINAPI RpcServerRegisterIfEx(RPC_IF_HANDLE IfSpec, UUID* MgrTypeUuid, RPC_MGR_EPV* MgrEpv, unsigned int Flags, unsigned int MaxCalls, RPC_IF_CALLBACK_FN* IfCallbackFn)
{
    abort();
}

RPC_STATUS WINAPI RpcServerUnregisterIf(RPC_IF_HANDLE IfSpec, UUID *MgrTypeUuid, unsigned int WaitForCallsToComplete)
{
    abort();
}

RPC_STATUS WINAPI RpcStringFreeW(RPC_WSTR *String)
{
    abort();
}

// ==================== Service/Thread symbols ====================
HANDLE WINAPI OpenSCManagerW(LPCWSTR lpMachineName, LPCWSTR lpDatabaseName, DWORD dwDesiredAccess)
{
    abort();
}

BOOL WINAPI CloseServiceHandle(SC_HANDLE hSCObject)
{
    abort();
}

SERVICE_STATUS_HANDLE WINAPI OpenServiceW(SC_HANDLE hSCManager, LPCWSTR lpServiceName, DWORD dwDesiredAccess)
{
    abort();
}

BOOL WINAPI StartServiceW(SERVICE_STATUS_HANDLE hService, DWORD dwNumServiceArgs, LPCWSTR *lpServiceArgVectors)
{
    abort();
}

BOOL WINAPI QueryServiceStatusEx(SERVICE_STATUS_HANDLE hService, SC_STATUS_TYPE InfoLevel, LPBYTE lpBuffer, DWORD cbBufferSize, LPDWORD lpcbNeeded)
{
    abort();
}

BOOL WINAPI QueueUserWorkItem(LPTHREAD_START_ROUTINE,PVOID,ULONG)
{
    abort();
}

HANDLE WINAPI CreateMutexW(LPSECURITY_ATTRIBUTES lpMutexAttributes, BOOL bInitialOwner, LPCWSTR lpName)
{
    abort();
}

BOOL WINAPI ReleaseMutex(HANDLE hMutex)
{
    abort();
}

// ==================== IRPCS symbols ====================
HRESULT WINAPI irpcss_get_class_object(REFCLSID rclsid, REFIID riid, LPVOID *ppv)
{
    abort();
}

HRESULT WINAPI irpcss_get_thread_seq_id(void)
{
    abort();
}

HRESULT WINAPI irpcss_server_register(void)
{
    abort();
}

HRESULT WINAPI irpcss_server_revoke(void)
{
    abort();
}

// ==================== IMM32 symbols ====================
HMODULE WINAPI GetModuleHandleA(LPCSTR lpModuleName)
{
    abort();
}

int WINAPI LCMapStringW(LCID Locale, DWORD dwMapFlags, LPCWSTR lpSrc, int cchSrc, LPWSTR lpDst, int cchDst)
{
    abort();
}

DWORD WINAPI GlobalFlags(HGLOBAL hMem)
{
    abort();
}

WINBASEAPI UINT        WINAPI GetSystemWow64DirectoryW(LPWSTR,UINT)
{
    abort();
}

RPCRTAPI RPC_STATUS RPC_ENTRY UuidCreateNil( UUID* Uuid )
{
    abort();
}
