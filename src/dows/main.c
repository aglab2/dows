#include <windows.h>
#include "objidl.h"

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

HRESULT     WINAPI CreateStreamOnHGlobal (HGLOBAL hGlobal, BOOL fDeleteOnRelease, LPSTREAM* ppstm)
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

void        WINAPI DeleteCriticalSection(CRITICAL_SECTION *lpCrit)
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

HRESULT WINAPI StringFromCLSID(REFCLSID id, LPOLESTR*)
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
