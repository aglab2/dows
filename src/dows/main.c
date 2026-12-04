#define INITGUID
#define _GNU_SOURCE
#include <unistd.h>

#include <windows.h>
#include <winternl.h>
#include <winspool.h>
#include <wingdi.h>
#include <wchar.h>
#include <wctype.h>
#include <ntstatus.h>
#include <malloc.h>
#include <mmsystem.h>

#include "../server/thread.h"
#include "wine/server.h"
#include "unix_private.h"

struct _IStream; typedef struct _IStream IStream;
typedef IStream *LPSTREAM;

typedef wchar_t OLECHAR;
typedef OLECHAR *LPOLESTR;
typedef void *IBindCtx;

typedef struct tagOPENFILENAMEA OPENFILENAMEA;
typedef OPENFILENAMEA *LPOPENFILENAMEA;
typedef struct tagOPENFILENAMEW OPENFILENAMEW;
typedef OPENFILENAMEW *LPOPENFILENAMEW;

typedef struct AtlThunkData_t AtlThunkData_t;

#include <stdio.h>
#include <errno.h>
#include <stdlib.h>

BOOL        WINAPI GlobalUnlock(HGLOBAL hMem)
{
    return 0;
}

HGLOBAL     WINAPI GlobalFree(HGLOBAL hMem)
{
    free((void*) hMem);
}

LPVOID      WINAPI GlobalLock(HGLOBAL hMem)
{
    return (LPVOID) hMem;
}

SIZE_T      WINAPI GlobalSize(HGLOBAL hMem)
{
    abort();
}

HGLOBAL     WINAPI GlobalAlloc(UINT flag,SIZE_T dwBytes)
{
    void* buf = malloc(dwBytes);
    if (flag & GMEM_ZEROINIT)
    {
        memset(buf, 0, dwBytes);
    }

    return (HGLOBAL) buf;
}

HGLOBAL     WINAPI GlobalReAlloc(HGLOBAL hMem, SIZE_T dwBytes, UINT flag)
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
    return 0x80000000;
}

DWORD       WINAPI SearchPathW(LPCWSTR,LPCWSTR,LPCWSTR,DWORD,LPWSTR,LPWSTR*)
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

DWORD       WINAPI GetFileSize(HANDLE,LPDWORD)
{
    abort();
}

INT WINAPI MulDiv( INT nMultiplicand, INT nMultiplier, INT nDivisor)
{
    LONGLONG ret;

    if (!nDivisor) return -1;

    /* We want to deal with a positive divisor to simplify the logic. */
    if (nDivisor < 0)
    {
      nMultiplicand = - nMultiplicand;
      nDivisor = -nDivisor;
    }

    /* If the result is positive, we "add" to round. else, we subtract to round. */
    if ( ( (nMultiplicand <  0) && (nMultiplier <  0) ) ||
         ( (nMultiplicand >= 0) && (nMultiplier >= 0) ) )
      ret = (((LONGLONG)nMultiplicand * nMultiplier) + (nDivisor/2)) / nDivisor;
    else
      ret = (((LONGLONG)nMultiplicand * nMultiplier) - (nDivisor/2)) / nDivisor;

    if ((ret > 2147483647) || (ret < -2147483647)) return -1;
    return ret;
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
    return 0x000A0000;
}

BOOL        WINAPI GetVersionExW(OSVERSIONINFOW* lpVersionInformation)
{
    lpVersionInformation->dwBuildNumber = 19045;
    lpVersionInformation->dwMajorVersion = 10;
    lpVersionInformation->dwMinorVersion = 0;
    lpVersionInformation->dwPlatformId = VER_PLATFORM_WIN32_NT;
    *lpVersionInformation->szCSDVersion = 0;
    return true;
}

HLOCAL WINAPI LocalReAlloc(HLOCAL ptr, SIZE_T size, UINT flags)
{
    if (!(flags & LMEM_ZEROINIT))
        return realloc(ptr, size);

    const size_t usize = malloc_usable_size(ptr);
    char* newptr = (char*) realloc(ptr, size);
    if (newptr == ptr)
        return ptr;

    size_t newusize = malloc_usable_size(newptr);
    memset(newptr + usize, 0, newusize - usize);

    return newptr;
}

SIZE_T      WINAPI LocalSize(HLOCAL ptr)
{
    return malloc_usable_size(ptr);
}

LPVOID      WINAPI LocalLock(HLOCAL hMem)
{
    return hMem;
}

BOOL        WINAPI LocalUnlock(HLOCAL)
{
    return 0;
}

HLOCAL      WINAPI LocalFree(HLOCAL mem)
{
    free(mem);
}

HLOCAL      WINAPI LocalAlloc(UINT flags, SIZE_T sz)
{
    void* ptr = malloc(sz);
    if (flags & LMEM_ZEROINIT)
        memset(ptr, 0, malloc_usable_size(ptr));

    return ptr;
}

LPVOID      WINAPI HeapReAlloc(HANDLE, DWORD flags, LPVOID ptr, SIZE_T size)
{
    if (!(flags & LMEM_ZEROINIT))
        return realloc(ptr, size);

    const size_t usize = malloc_usable_size(ptr);
    char* newptr = (char*) realloc(ptr, size);
    if (newptr == ptr)
        return ptr;

    size_t newusize = malloc_usable_size(newptr);
    memset(newptr + usize, 0, newusize - usize);

    return newptr;
}

BOOL        WINAPI GetModuleHandleExW(DWORD,LPCWSTR,HMODULE*)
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



DWORD       WINAPI GetTickCount(void)
{
    abort();
}

ULONGLONG   WINAPI GetTickCount64(void)
{
    abort();
}

UINT        WINAPI WinExec(LPCSTR,UINT)
{
    abort();
}

BOOL        WINAPI QueryActCtxSettingsW(DWORD,HANDLE,const WCHAR*,const WCHAR*,WCHAR*,SIZE_T,SIZE_T*)
{
    abort();
}

void        WINAPI RegisterWaitForInputIdle(void*)
{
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
    return 0;
}

BOOL  WINAPI GetFileVersionInfoW(LPCWSTR,DWORD,DWORD,LPVOID)
{
    abort();
}

BOOL  WINAPI VerQueryValueW(LPCVOID,LPCWSTR,LPVOID*,PUINT)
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

DWORD WINAPI GetFileAttributesW(LPCWSTR lpFileName)
{
    abort();
}

BOOL WINAPI GetFileAttributesExW(LPCWSTR lpFileName, GET_FILEEX_INFO_LEVELS fInfoLevelId,
                                  LPVOID lpFileInformation)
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
    sleep(dwMilliseconds / 1000);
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
    char buf[4096];
    char *env_val;
    size_t r;

    if (!lpName) return 0;

    r = wcstombs(buf, lpName, sizeof(buf));
    if (r == (size_t)-1) return 0;
    buf[r] = '\0';

    env_val = getenv(buf);
    if (!env_val) return 0;

    if (!lpBuffer || nSize == 0) {
        /* Return required buffer size in characters (including null terminator) */
        return (DWORD)(mbstowcs(NULL, env_val, 0) + 1);
    }

    r = mbstowcs(lpBuffer, env_val, nSize);
    if (r == (size_t)-1) return 0;
    lpBuffer[r] = '\0';
    return (DWORD)r;
}

BOOL WINAPI IsBadReadPtr(const VOID *lp, UINT_PTR ucb)
{
    abort();
}

BOOL WINAPI IsWow64Process(HANDLE hProcess, PBOOL Wow64Process)
{
    abort();
}

VOID WINAPI DebugBreak(void)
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

SIZE_T WINAPI HeapSize(HANDLE hHeap, DWORD dwFlags, LPCVOID lpMem)
{
    abort();
}

INT WINAPI GetProfileStringW(LPCWSTR lpAppName, LPCWSTR lpKeyName, LPCWSTR lpDefault,
                              LPWSTR lpReturnedString, UINT nSize)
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
    if (count != 0 && size > (size_t)-1 / count) return NULL;
    return realloc(ptr, count * size);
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

NTSYSAPI NTSTATUS  WINAPI NtDelayExecution(BOOLEAN,const LARGE_INTEGER*)
{
    abort();
}

#define TICKS_PER_SEC 10000000
static timeout_t monotonic_counter(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_BOOTTIME, &ts);
    return (timeout_t)ts.tv_sec * TICKS_PER_SEC + ts.tv_nsec / 100;
}

NTSYSAPI ULONG     WINAPI NtGetTickCount(VOID)
{
    return monotonic_counter();
}

NTSYSAPI NTSTATUS  WINAPI NtSetEvent(HANDLE,LONG*)
{
    abort();
}

NTSTATUS WINAPI NtGetContextThread(HANDLE ThreadHandle, PCONTEXT ThreadContext)
{
    abort();
}

NTSTATUS WINAPI NtQueryInformationToken( HANDLE token, TOKEN_INFORMATION_CLASS class,
                                         void *info, ULONG length, ULONG *retlen )
{
    static const ULONG info_len [] =
    {
        0,
        0,    /* TokenUser */
        0,    /* TokenGroups */
        0,    /* TokenPrivileges */
        0,    /* TokenOwner */
        0,    /* TokenPrimaryGroup */
        0,    /* TokenDefaultDacl */
        sizeof(TOKEN_SOURCE), /* TokenSource */
        sizeof(TOKEN_TYPE),  /* TokenType */
        sizeof(SECURITY_IMPERSONATION_LEVEL), /* TokenImpersonationLevel */
        sizeof(TOKEN_STATISTICS), /* TokenStatistics */
        0,    /* TokenRestrictedSids */
        sizeof(DWORD), /* TokenSessionId */
        0,    /* TokenGroupsAndPrivileges */
        0,    /* TokenSessionReference */
        0,    /* TokenSandBoxInert */
        0,    /* TokenAuditPolicy */
        0,    /* TokenOrigin */
        sizeof(TOKEN_ELEVATION_TYPE), /* TokenElevationType */
        sizeof(TOKEN_LINKED_TOKEN), /* TokenLinkedToken */
        sizeof(TOKEN_ELEVATION), /* TokenElevation */
        0,    /* TokenHasRestrictions */
        0,    /* TokenAccessInformation */
        0,    /* TokenVirtualizationAllowed */
        sizeof(DWORD), /* TokenVirtualizationEnabled */
        sizeof(TOKEN_MANDATORY_LABEL) + sizeof(SID), /* TokenIntegrityLevel [sizeof(SID) includes one SubAuthority] */
        sizeof(DWORD), /* TokenUIAccess */
        0,    /* TokenMandatoryPolicy */
        0,    /* TokenLogonSid */
        sizeof(DWORD), /* TokenIsAppContainer */
        0,    /* TokenCapabilities */
        sizeof(TOKEN_APPCONTAINER_INFORMATION) + sizeof(SID), /* TokenAppContainerSid */
        0,    /* TokenAppContainerNumber */
        0,    /* TokenUserClaimAttributes*/
        0,    /* TokenDeviceClaimAttributes */
        0,    /* TokenRestrictedUserClaimAttributes */
        0,    /* TokenRestrictedDeviceClaimAttributes */
        0,    /* TokenDeviceGroups */
        0,    /* TokenRestrictedDeviceGroups */
        0,    /* TokenSecurityAttributes */
        0,    /* TokenIsRestricted */
        0     /* TokenProcessTrustLevel */
    };

    ULONG len = 0;
    unsigned int status = STATUS_SUCCESS;

    // TRACE( "(%p,%s,%p,%d,%p)\n", token, debugstr_TokenInformationClass(class), info, length, retlen );

    if (class < MaxTokenInfoClass) len = info_len[class];
    if (retlen) *retlen = len;
    if (length < len) return STATUS_BUFFER_TOO_SMALL;

    switch (class)
    {
    case TokenUser:
        SERVER_START_REQ( get_token_sid )
        {
            TOKEN_USER *tuser = info;
            PSID sid = tuser + 1;
            DWORD sid_len = length < sizeof(TOKEN_USER) ? 0 : length - sizeof(TOKEN_USER);

            req->handle = wine_server_obj_handle( token );
            req->which_sid = class;
            wine_server_set_reply( req, sid, sid_len );
            status = wine_server_call( req );
            if (retlen) *retlen = reply->sid_len + sizeof(TOKEN_USER);
            if (status == STATUS_SUCCESS)
            {
                tuser->User.Sid = sid;
                tuser->User.Attributes = 0;
            }
        }
        SERVER_END_REQ;
        break;
    
    default:
        abort();
    }
    return status;
}

NTSTATUS WINAPI NtCompareObjects(HANDLE Object1, HANDLE Object2)
{
    abort();
}

NTSTATUS WINAPI NtUnmapViewOfSection(HANDLE ProcessHandle, PVOID BaseAddress)
{
    abort();
}

NTSTATUS WINAPI NtQueryPerformanceCounter(LARGE_INTEGER *counter, LARGE_INTEGER *frequency)
{
    counter->QuadPart = monotonic_counter();
    if (frequency) frequency->QuadPart = TICKSPERSEC;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtYieldExecution(void)
{
    return 0;
    // abort();
}

NTSTATUS WINAPI NtResumeThread(HANDLE ThreadHandle, PULONG SuspendCount)
{
    abort();
}

NTSTATUS WINAPI NtAllocateLocallyUniqueId(PLUID luid)
{
    unsigned int status;

    if (!luid) return STATUS_ACCESS_VIOLATION;

    SERVER_START_REQ( allocate_locally_unique_id )
    {
        status = wine_server_call( req );
        if (!status)
        {
            luid->LowPart = reply->luid.low_part;
            luid->HighPart = reply->luid.high_part;
        }
    }
    SERVER_END_REQ;
    return status;
}

NTSTATUS WINAPI NtRaiseException(PEXCEPTION_RECORD ExceptionRecord, PCONTEXT ContextRecord, BOOL FirstChance)
{
    abort();
}

NTSYSAPI NTSTATUS  WINAPI NtCreateUserProcess(HANDLE*,HANDLE*,ACCESS_MASK,ACCESS_MASK,OBJECT_ATTRIBUTES*,OBJECT_ATTRIBUTES*,ULONG,ULONG,RTL_USER_PROCESS_PARAMETERS*,PS_CREATE_INFO*,PS_ATTRIBUTE_LIST*)
{
    printf("%s\n", __func__);
    return -1;
}

NTSTATUS WINAPI NtDuplicateObject(HANDLE SourceProcessHandle, HANDLE SourceHandle, HANDLE TargetProcessHandle, PHANDLE TargetHandle, ACCESS_MASK DesiredAccess, ULONG HandleAttributes, ULONG Options)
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

extern struct thread* dows_server_get_thread();
HANDLE WINAPI PsGetCurrentThreadId(void)
{
    struct thread* thr = dows_server_get_thread();
    return (HANDLE) thr->id;
}

static int gPid;
void dows_pid_register(int pid)
{
    gPid = pid;
}

HANDLE WINAPI PsGetCurrentProcessId(void)
{
    return (HANDLE) gPid;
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
extern DWORD __cdecl __wine_exception_handler( EXCEPTION_RECORD *record,
                                               EXCEPTION_REGISTRATION_RECORD *frame,
                                               CONTEXT *context,
                                               EXCEPTION_REGISTRATION_RECORD **pdispatcher )
{
    abort();
}

extern DWORD __cdecl __wine_exception_handler_all( EXCEPTION_RECORD *record,
                                                   EXCEPTION_REGISTRATION_RECORD *frame,
                                                   CONTEXT *context,
                                                   EXCEPTION_REGISTRATION_RECORD **pdispatcher )
{
    abort();
}

extern DWORD __cdecl __wine_exception_handler_page_fault( EXCEPTION_RECORD *record,
                                                          EXCEPTION_REGISTRATION_RECORD *frame,
                                                          CONTEXT *context,
                                                          EXCEPTION_REGISTRATION_RECORD **pdispatcher )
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

NTSTATUS WINAPI LdrLoadDll(LPCWSTR, DWORD *, const UNICODE_STRING*, HMODULE*)
{
    abort();
}

static const struct {
    const WCHAR* name;
    const WCHAR* value;
    BOOL is_dword;
    DWORD dword_value;
} manifest_options[] = {
    { L"dpiAwareness",   L"permonitorv2,permonitor", FALSE, 2 },
    { L"dpiAware",       L"true",                   FALSE, 0 },
    { L"activeCodePage", L"UTF-8",                  FALSE, 0 },
};

NTSTATUS WINAPI LdrQueryImageFileExecutionOptions(const UNICODE_STRING *key, LPCWSTR value, ULONG type,
                                                   void *data, ULONG in_size, ULONG *out_size)
{
    DWORD i;
    for (i = 0; i < ARRAY_SIZE(manifest_options); i++)
    {
        if (!wcscasecmp(manifest_options[i].name, value))
        {
            if (type == REG_DWORD)
            {
                DWORD required = sizeof(DWORD);
                
                if (out_size) *out_size = required;
                
                if (in_size >= required)
                {
                    *(DWORD *)data = manifest_options[i].dword_value;
                    return STATUS_SUCCESS;
                }
                return STATUS_BUFFER_OVERFLOW;
            }
            else
            {
                DWORD value_len = (DWORD)(wcslen(manifest_options[i].value) * sizeof(WCHAR));
                DWORD required = value_len + sizeof(WCHAR);
                
                if (out_size) *out_size = required;
                
                if (in_size >= required)
                {
                    memcpy(data, manifest_options[i].value, required);
                    return STATUS_SUCCESS;
                }
                return STATUS_BUFFER_OVERFLOW;
            }
        }
    }
    
    return STATUS_NOT_FOUND;
}

NTSYSAPI NTSTATUS  WINAPI NtQuerySystemTime(PLARGE_INTEGER time)
{
    {
        struct timeval now;

        gettimeofday( &now, 0 );
        time->QuadPart = ticks_from_time_t( now.tv_sec ) + now.tv_usec * 10;
    }
    return STATUS_SUCCESS;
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

// ==================== NTAPI symbols ====================
PIMAGE_NT_HEADERS WINAPI RtlImageNtHeader(HMODULE Base)
{
    abort();
}

PVOID WINAPI RtlImageDirectoryEntryToData(HMODULE Base, BOOL MappedAsImage, WORD DirectoryEntry, ULONG *Size)
{
    abort();
}

NTSTATUS WINAPI RtlFindActivationContextSectionString(ULONG, const GUID*, ULONG, const UNICODE_STRING*, PVOID)
{
    return STATUS_SXS_KEY_NOT_FOUND;
}

PVOID WINAPI RtlImageRvaToVa(const IMAGE_NT_HEADERS*, HMODULE, DWORD, IMAGE_SECTION_HEADER**)
{
    abort();
}

BOOL WINAPI DisableThreadLibraryCalls(HMODULE hModule)
{
    return 1;
}

RPCRTAPI HRESULT RPC_ENTRY NdrDllCanUnloadNow( void *pPSFactoryBuffer )
{
    abort();
}

typedef struct ProxyFivoidleInfo ProxyFivoidleInfo;
typedef struct CStdPSFactoryBuffer CStdPSFactoryBuffer;
RPCRTAPI HRESULT RPC_ENTRY NdrDllGetClassObject( REFCLSID rclsid, REFIID riid, void **ppv, const ProxyFivoidleInfo **pProxyFileList, const CLSID *pclsid, CStdPSFactoryBuffer *pPSFactoryBuffer )
{
    abort();
}

void * __RPC_USER MIDL_user_allocate(SIZE_T size)
{
    return malloc(size);
}

void __RPC_USER MIDL_user_free(void *p)
{
    free(p);
}

HRESULT __cdecl __wine_register_resources(void)
{
    abort();
}

HRESULT __cdecl __wine_unregister_resources(void)
{
    abort();
}

NTSYSAPI NTSTATUS  WINAPI NtCreateSemaphore(PHANDLE,ACCESS_MASK,const OBJECT_ATTRIBUTES*,LONG,LONG)
{
    abort();
}

NTSTATUS WINAPI NtReleaseSemaphore( HANDLE handle, ULONG count, ULONG *previous )
{
    abort();
}
NTSYSAPI BOOLEAN   WINAPI RtlDllShutdownInProgress(void)
{
    // TODO: Stub
    return FALSE;
}

void DECLSPEC_NORETURN WINAPI RtlRaiseStatus( NTSTATUS status )
{
    abort();
}

NTSTATUS WINAPI NtReleaseKeyedEvent( HANDLE handle, const void *key,
                                     BOOLEAN alertable, const LARGE_INTEGER *timeout )
{
    abort();
}

NTSYSAPI NTSTATUS  WINAPI NtWaitForKeyedEvent(HANDLE,const void*,BOOLEAN,const LARGE_INTEGER*)
{
    abort();
}

WINSHELLAPI HINSTANCE WINAPI ShellExecuteW(HWND,LPCWSTR,LPCWSTR,LPCWSTR,LPCWSTR,INT)
{
    abort();
}

WINBASEAPI HRESULT     WINAPI SetThreadDescription(HANDLE,PCWSTR)
{
    abort();
}

BOOL WINAPI InitializeSecurityDescriptor( PSECURITY_DESCRIPTOR descr, DWORD revision )
{
    abort();
}

WINBASEAPI VOID DECLSPEC_NORETURN WINAPI ExitProcess(DWORD)
{
    abort();
}

NTSYSAPI NTSTATUS  WINAPI NtSetInformationProcess(HANDLE handle, PROCESSINFOCLASS class, PVOID ptr, ULONG data)
{
    if (class == ProcessWineGrantAdminToken)
        return 0;

    abort();
}

BOOL WINAPI GetTokenInformation( HANDLE token, TOKEN_INFORMATION_CLASS class,
                                 LPVOID info, DWORD len, LPDWORD retlen )
{
    abort();
}

BOOL WINAPI OpenThreadToken( HANDLE thread, DWORD access, BOOL self, HANDLE *handle )
{
    abort();
}

NTSTATUS WINAPI NtQuerySecurityObject( HANDLE handle, SECURITY_INFORMATION info,
                                       PSECURITY_DESCRIPTOR descr, ULONG length, ULONG *retlen )
{
    abort();
}

NTSTATUS WINAPI NtSetSecurityObject( HANDLE handle, SECURITY_INFORMATION info, PSECURITY_DESCRIPTOR descr )
{
    abort();
}

NTSTATUS WINAPI RtlConvertSidToUnicodeString(
       PUNICODE_STRING String,
       PSID pSid,
       BOOLEAN AllocateString)
{
    WCHAR buffer[2 + 10 + 10 + 10 * SID_MAX_SUB_AUTHORITIES];
    WCHAR *p = buffer;
    const SID *sid = pSid;
    DWORD i, len;

    *p++ = 'S';
    p += swprintf( p, ARRAY_SIZE(buffer) - (p - buffer), L"-%u", sid->Revision );
    p += swprintf( p, ARRAY_SIZE(buffer) - (p - buffer), L"-%u",
                   MAKELONG( MAKEWORD( sid->IdentifierAuthority.Value[5],
                                       sid->IdentifierAuthority.Value[4] ),
                             MAKEWORD( sid->IdentifierAuthority.Value[3],
                                       sid->IdentifierAuthority.Value[2] )));
    for (i = 0; i < sid->SubAuthorityCount; i++)
        p += swprintf( p, ARRAY_SIZE(buffer) - (p - buffer), L"-%u", sid->SubAuthority[i] );

    len = (p + 1 - buffer) * sizeof(WCHAR);

    String->Length = len - sizeof(WCHAR);
    if (AllocateString)
    {
        String->MaximumLength = len;
        if (!(String->Buffer = RtlAllocateHeap( GetProcessHeap(), 0, len )))
            return STATUS_NO_MEMORY;
    }
    else if (len > String->MaximumLength) return STATUS_BUFFER_OVERFLOW;

    memcpy( String->Buffer, buffer, len );
    return STATUS_SUCCESS;
}

NTSYSAPI NTSTATUS  WINAPI RtlDosPathNameToNtPathName_U_WithStatus(PCWSTR,PUNICODE_STRING,PWSTR*,CURDIR*)
{
    abort();
}

NTSTATUS WINAPI NtCreateEvent( HANDLE *handle, ACCESS_MASK access, const OBJECT_ATTRIBUTES *attr,
                               EVENT_TYPE type, BOOLEAN state )
{
    abort();
}

BOOL WINAPI RevertToSelf(void)
{
    abort();
}

BOOL WINAPI ImpersonateSelf( SECURITY_IMPERSONATION_LEVEL level )
{
    abort();
}

WINBASEAPI BOOL        WINAPI GetComputerNameW(LPWSTR,LPDWORD)
{
    abort();
}


/******************************************************************************
 *  RtlFormatCurrentUserKeyPath		[NTDLL.@]
 *
 */
NTSTATUS WINAPI RtlFormatCurrentUserKeyPath( IN OUT PUNICODE_STRING KeyPath)
{
    static const WCHAR pathW[] = {'\\','R','e','g','i','s','t','r','y','\\','U','s','e','r','\\'};
    char buffer[sizeof(TOKEN_USER) + sizeof(SID) + sizeof(DWORD)*SID_MAX_SUB_AUTHORITIES];
    DWORD len = sizeof(buffer);
    NTSTATUS status;

    status = NtQueryInformationToken(GetCurrentThreadEffectiveToken(), TokenUser, buffer, len, &len);
    if (status == STATUS_SUCCESS)
    {
        KeyPath->MaximumLength = 0;
        status = RtlConvertSidToUnicodeString(KeyPath, ((TOKEN_USER *)buffer)->User.Sid, FALSE);
        if (status == STATUS_BUFFER_OVERFLOW)
        {
            PWCHAR buf = RtlAllocateHeap(GetProcessHeap(), 0,
                                         sizeof(pathW) + KeyPath->Length + sizeof(WCHAR));
            if (buf)
            {
                memcpy(buf, pathW, sizeof(pathW));
                KeyPath->MaximumLength = KeyPath->Length + sizeof(WCHAR);
                KeyPath->Buffer = (PWCHAR)((LPBYTE)buf + sizeof(pathW));
                status = RtlConvertSidToUnicodeString(KeyPath,
                                                      ((TOKEN_USER *)buffer)->User.Sid, FALSE);
                KeyPath->Buffer = buf;
                KeyPath->Length += sizeof(pathW);
                KeyPath->MaximumLength += sizeof(pathW);
            }
            else
                status = STATUS_NO_MEMORY;
        }
    }
    return status;
}

NTSTATUS WINAPI RtlOpenCurrentUser(
	IN ACCESS_MASK DesiredAccess, /* [in] */
	OUT PHANDLE KeyHandle)	      /* [out] handle of HKEY_CURRENT_USER */
{
	OBJECT_ATTRIBUTES ObjectAttributes;
	UNICODE_STRING ObjectName;
	NTSTATUS ret;

	// TRACE("(0x%08lx, %p)\n",DesiredAccess, KeyHandle);

    if ((ret = RtlFormatCurrentUserKeyPath(&ObjectName))) return ret;
	InitializeObjectAttributes(&ObjectAttributes,&ObjectName,OBJ_CASE_INSENSITIVE,0, NULL);
	ret = NtCreateKey(KeyHandle, DesiredAccess, &ObjectAttributes, 0, NULL, 0, NULL);
	RtlFreeUnicodeString(&ObjectName);
	return ret;
}

extern ssize_t virtual_locked_read( int fd, void *addr, size_t size )
{
    abort();
}

NTSTATUS tape_DeviceIoControl( HANDLE device, HANDLE event, PIO_APC_ROUTINE apc, void *apc_user,
                               IO_STATUS_BLOCK *io, UINT code,
                               void *in_buffer, UINT in_size, void *out_buffer, UINT out_size )
{
    abort();
}

unsigned int server_wait_for_object( HANDLE handle, BOOL alertable, const LARGE_INTEGER *timeout )
{
    abort();
}

NTSTATUS WINAPI NtQueueApcThread( HANDLE handle, PNTAPCFUNC func, ULONG_PTR arg1,
                                  ULONG_PTR arg2, ULONG_PTR arg3 )
{
    abort();
}

NTSTATUS sock_ioctl( HANDLE handle, HANDLE event, PIO_APC_ROUTINE apc, void *apc_user, IO_STATUS_BLOCK *io,
                     UINT code, void *in_buffer, UINT in_size, void *out_buffer, UINT out_size )
{
    abort();
}

NTSTATUS WINAPI NtResetEvent( HANDLE handle, LONG *prev_state )
{
    abort();
}

NTSTATUS cdrom_DeviceIoControl( HANDLE device, HANDLE event, PIO_APC_ROUTINE apc, void *apc_user,
                                IO_STATUS_BLOCK *io, UINT code, void *in_buffer,
                                UINT in_size, void *out_buffer, UINT out_size )
{
    abort();
}

NTSTATUS WINAPI __wine_unix_spawnvp( char * const argv[], int wait )
{
    abort();
}

BOOL virtual_check_buffer_for_read( const void *ptr, SIZE_T size )
{
    abort();
}

unsigned int virtual_locked_server_call( void *req_ptr )
{
    abort();
}

wchar_t *wcsupr( wchar_t *str )
{
    for (wchar_t *p = str; *p; p++) *p = towupper(*p);
    return str;
}

NTSTATUS serial_DeviceIoControl( HANDLE device, HANDLE event, PIO_APC_ROUTINE apc, void *apc_user,
                                 IO_STATUS_BLOCK *io, UINT code, void *in_buffer,
                                 UINT in_size, void *out_buffer, UINT out_size )
{
    abort();
}

NTSTATUS serial_FlushBuffersFile( int fd )
{
    abort();
}

ssize_t virtual_locked_pread( int fd, void *addr, size_t size, off_t offset )
{
    abort();
}

NTSTATUS sock_write( HANDLE handle, int fd, HANDLE event, PIO_APC_ROUTINE apc,
                     void *apc_user, IO_STATUS_BLOCK *io, const void *buffer, ULONG length )
{
    abort();
}

NTSTATUS sock_read( HANDLE handle, int fd, HANDLE event, PIO_APC_ROUTINE apc,
                    void *apc_user, IO_STATUS_BLOCK *io, void *buffer, ULONG length )
{
    abort();
}

BOOL virtual_check_buffer_for_write( void *ptr, SIZE_T size )
{
    abort();
}

NTSTATUS WINAPI NtOpenThread( HANDLE *handle, ACCESS_MASK access,
                              const OBJECT_ATTRIBUTES *attr, const CLIENT_ID *id )
{
    unsigned int ret;

    *handle = 0;

    SERVER_START_REQ( open_thread )
    {
        req->tid        = HandleToULong(id->UniqueThread);
        req->access     = access;
        req->attributes = attr ? attr->Attributes : 0;
        ret = wine_server_call( req );
        *handle = wine_server_ptr_handle( reply->handle );
    }
    SERVER_END_REQ;
    return ret;
}

void WINAPI DragAcceptFiles(HWND hwnd, BOOL accept)
{
    printf("%s\n", __func__);
}

UINT WINAPI DragQueryFileW(HDROP drop, UINT index, LPWSTR filename, UINT length)
{
    abort();
}

void WINAPI DragFinish(HDROP drop)
{
    abort();
}

BOOL WINAPI CreateDirectoryW(LPCWSTR name, LPSECURITY_ATTRIBUTES attributes)
{
    abort();
}

BOOL WINAPI HeapDestroy(HANDLE heap)
{
    abort();
}

HRESULT WINAPI SHCreateItemFromParsingName(PCWSTR path, IBindCtx *bind_ctx, REFIID iid, void **object)
{
    abort();
}

HINSTANCE WINAPI ShellExecuteA(HWND hwnd, LPCSTR operation, LPCSTR file, LPCSTR parameters,
                               LPCSTR directory, INT show_command)
{
    abort();
}

BOOL WINAPI GetOpenFileNameA(LPOPENFILENAMEA open_filename)
{
    abort();
}

BOOL WINAPI GetSaveFileNameA(LPOPENFILENAMEA save_filename)
{
    abort();
}

BOOL WINAPI GetSaveFileNameW(LPOPENFILENAMEW save_filename)
{
    abort();
}

BOOL WINAPI MoveFileExW( const WCHAR *source, const WCHAR *dest, DWORD flag )
{
    abort();
}

BOOL WINAPI RemoveDirectoryW(LPCWSTR str)
{
    abort();
}

WINBASEAPI BOOL        WINAPI GetFileTime(HANDLE,LPFILETIME,LPFILETIME,LPFILETIME)
{
    abort();
}

WINBASEAPI BOOL        WINAPI SetFileTime(HANDLE,const FILETIME*,const FILETIME*,const FILETIME*)
{
    abort();
}

WINBASEAPI BOOL        WINAPI SetFileAttributesW(LPCWSTR,DWORD)
{
    abort();
}

WINBASEAPI BOOL        WINAPI DeviceIoControl(HANDLE,DWORD,LPVOID,DWORD,LPVOID,DWORD,LPDWORD,LPOVERLAPPED)
{
    abort();
}

WINBASEAPI BOOL        WINAPI SystemTimeToFileTime(const SYSTEMTIME*,LPFILETIME)
{
    abort();
}

UINT WINAPI DECLSPEC_HOTPATCH GetErrorMode(void)
{
    UINT mode;

    NtQueryInformationProcess( GetCurrentProcess(), ProcessDefaultHardErrorMode,
                               &mode, sizeof(mode), NULL );
    return mode;
}

UINT WINAPI DECLSPEC_HOTPATCH SetErrorMode( UINT mode )
{
    UINT old = GetErrorMode();

    NtSetInformationProcess( GetCurrentProcess(), ProcessDefaultHardErrorMode,
                             &mode, sizeof(mode) );
    return old;
}

DEFINE_GUID(CLSID_FileOpenDialog, 0xdc1c5a9c, 0xe88a, 0x4dde,
            0xa5, 0xa1, 0x60, 0xf8, 0x2a, 0x20, 0xae, 0xf7);

int WINAPI StrCmpW(LPCWSTR left, LPCWSTR right)
{
    return wcscmp(left ?: L"", right ?: L"");
}

int WINAPI StrCmpIW(LPCWSTR left, LPCWSTR right)
{
    return wcscasecmp(left ?: L"", right ?: L"");
}

int WINAPI StrCmpNIW(LPCWSTR left, LPCWSTR right, int count)
{
    if (count <= 0) return 0;
    return wcsncasecmp(left ?: L"", right ?: L"", count);
}

INT WINAPI CompareStringA(LCID locale, DWORD flags, LPCSTR str1, int len1, LPCSTR str2, int len2)
{
    int cmp;

    if (!str1) str1 = "";
    if (!str2) str2 = "";
    if (len1 < 0) len1 = strlen(str1);
    if (len2 < 0) len2 = strlen(str2);

    cmp = strncmp(str1, str2, min(len1, len2));
    if (!cmp && len1 != len2) cmp = (len1 < len2) ? -1 : 1;
    if (cmp < 0) return CSTR_LESS_THAN;
    if (cmp > 0) return CSTR_GREATER_THAN;
    return CSTR_EQUAL;
}

LPWSTR WINAPI CharNextW(LPCWSTR str)
{
    return (LPWSTR)(str + (!str[0] ? 0 : 1));
}

BOOL WINAPI TerminateThread(HANDLE thread, DWORD exit_code)
{
    abort();
}

void DECLSPEC_NORETURN WINAPI ExitThread(DWORD exit_code)
{
    abort();
}

BOOL WINAPI SetCurrentDirectoryA(LPCSTR path)
{
    abort();
}

HANDLE WINAPI CreateIoCompletionPort(HANDLE file, HANDLE existing,
                                     ULONG_PTR completion_key, DWORD threads)
{
    abort();
}

BOOL WINAPI GetQueuedCompletionStatus(HANDLE port, LPDWORD transferred,
                                      PULONG_PTR key, LPOVERLAPPED *overlap,
                                      DWORD timeout)
{
    abort();
}

BOOL WINAPI CancelIo(HANDLE file)
{
    abort();
}

DWORD WINAPI QueueUserAPC(PAPCFUNC function, HANDLE thread, ULONG_PTR data)
{
    abort();
}

BOOL WINAPI CreateDirectoryA(LPCSTR path, LPSECURITY_ATTRIBUTES attrs)
{
    abort();
}

BOOL WINAPI RemoveDirectoryA(LPCSTR path)
{
    abort();
}

HANDLE WINAPI FindFirstFileA(LPCSTR pattern, LPWIN32_FIND_DATAA data)
{
    abort();
}

BOOL WINAPI FindNextFileA(HANDLE handle, LPWIN32_FIND_DATAA data)
{
    abort();
}

HANDLE WINAPI FindFirstChangeNotificationA(LPCSTR path, BOOL watch_subtree,
                                           DWORD filter)
{
    abort();
}

BOOL WINAPI FindNextChangeNotification(HANDLE handle)
{
    abort();
}

BOOL WINAPI FindCloseChangeNotification(HANDLE handle)
{
    abort();
}

UINT WINAPI DragQueryFileA(HDROP drop, UINT index, LPSTR buffer, UINT length)
{
    abort();
}

HWND WINAPI CreateStatusWindowW(LONG style, LPCWSTR text, HWND parent, UINT id)
{
    abort();
}

BOOL WINAPI FileTimeToSystemTime(const FILETIME *file_time, LPSYSTEMTIME system_time)
{
    abort();
}

BOOL WINAPI SystemTimeToTzSpecificLocalTime(const TIME_ZONE_INFORMATION *timezone,
                                            const SYSTEMTIME *universal,
                                            LPSYSTEMTIME local)
{
    abort();
}

BOOL WINAPI GetVolumePathNameW(LPCWSTR path, LPWSTR volume, DWORD length)
{
    abort();
}

BOOL WINAPI GetVolumeInformationW(LPCWSTR root, LPWSTR name, DWORD name_size,
                                  LPDWORD serial, LPDWORD name_length,
                                  LPDWORD flags, LPWSTR fs_name,
                                  DWORD fs_name_size)
{
    abort();
}

BOOL WINAPI GetExitCodeThread(HANDLE thread, LPDWORD exit_code)
{
    abort();
}

HRESULT WINAPI SetWindowTheme(HWND window, LPCWSTR sub_app, LPCWSTR sub_id)
{
    abort();
}

HRESULT WINAPI SHGetFolderPathA(HWND owner, int folder, HANDLE token,
                                DWORD flags, LPSTR path)
{
    abort();
}

BOOL WINAPI PathAppendA(LPSTR path, LPCSTR more)
{
    if (!path || !more) return FALSE;
    size_t len = strlen(path);
    if (len && path[len - 1] != '\\' && path[len - 1] != '/')
        strcat(path, "/");
    strcat(path, more);
    return TRUE;
}

void WINAPI OutputDebugStringA(LPCSTR output)
{
    if (output) fputs(output, stderr);
}

WINBASEAPI INT WINAPI CompareFileTime(const FILETIME* f1,const FILETIME* f2)
{
    abort();
}

WINBASEAPI VOID        WINAPI GetLocalTime(LPSYSTEMTIME a)
{
    abort();
}

WINBASEAPI BOOL        WINAPI IsBadStringPtrA(LPCSTR str, UINT_PTR ptr)
{
    return false;
}

WINBASEAPI BOOL WINAPI IsBadStringPtrW(LPCWSTR str, UINT_PTR ptr)
{
    return false;
}

WINBASEAPI BOOL WINAPI IsBadWritePtr(LPVOID ptr, UINT_PTR size)
{
    return false;
}

HRESULT WINAPI LresultFromObject(REFIID riid, WPARAM wParam, void* punk)
{
    abort();
}

INT WINAPI GetDateFormatW(LCID locale, DWORD flags, const SYSTEMTIME *date,
                          LPCWSTR format, LPWSTR output, int output_len)
{
    if (!output || output_len <= 0) return 0;
    output[0] = 0;
    return 0;
}

HMMIO WINAPI mmioOpenW(LPWSTR filename, LPMMIOINFO info, DWORD open_flags)
{
    abort();
}

MMRESULT WINAPI mmioClose(HMMIO hmmio, UINT flags)
{
    abort();
}

LONG WINAPI mmioSeek(HMMIO hmmio, LONG offset, int origin)
{
    abort();
}

LONG WINAPI mmioRead(HMMIO hmmio, HPSTR buffer, LONG bytes)
{
    abort();
}

MMRESULT WINAPI mmioDescend(HMMIO hmmio, LPMMCKINFO mmckinfo, const MMCKINFO *mmckinfo_parent, UINT flags)
{
    abort();
}

MMRESULT WINAPI mmioAscend(HMMIO hmmio, LPMMCKINFO mmckinfo, UINT flags)
{
    abort();
}

BOOL WINAPI TransparentBlt(HDC hdc_dst, int x_dst, int y_dst, int width_dst, int height_dst,
                           HDC hdc_src, int x_src, int y_src, int width_src, int height_src,
                           UINT color_key)
{
    abort();
}

BOOL WINAPI AlphaBlend(HDC hdc_dst, int x_dst, int y_dst, int width_dst, int height_dst,
                       HDC hdc_src, int x_src, int y_src, int width_src, int height_src,
                       BLENDFUNCTION blend)
{
    abort();
}

BOOL WINAPI GradientFill(HDC hdc, PTRIVERTEX vertices, ULONG vertex_count,
                         PVOID mesh, ULONG mesh_count, ULONG mode)
{
    abort();
}

int CDECL wcsncpy_s( wchar_t *dst, size_t elem, const wchar_t *src, size_t count )
{
    abort();
}

int CDECL wcscpy_s( wchar_t *dst, size_t len, const wchar_t *src )
{
    abort();
}

BOOL WINAPI DECLSPEC_HOTPATCH QueryPerformanceFrequency( LARGE_INTEGER *frequency )
{
    frequency->QuadPart = TICKSPERSEC;
    return TRUE;
}
