#include "windows.h"

#include "winternl.h"

static const WCHAR gImagePathNameW[255] = L"stub";

static RTL_USER_PROCESS_PARAMETERS gProcessParams = {
    .wShowWindow = 1,
    .ImagePathName = {
        .Length = 4,
        .MaximumLength = sizeof(gImagePathNameW),
        .Buffer = (PWCHAR)gImagePathNameW,
    },
};

static struct _PEB gPeb = {
    .ProcessParameters = &gProcessParams,
    .SessionId = 1,
};

PEB *WINAPI RtlGetCurrentPeb(void)
{
    return &gPeb;
}

_Thread_local struct _TEB gTeb = {
    .Peb = &gPeb,
    .StaticUnicodeString = {
        .Length = sizeof(gTeb.StaticUnicodeBuffer),
        .MaximumLength = sizeof(gTeb.StaticUnicodeBuffer),
    },
};

struct _TEB * WINAPI NtCurrentTeb(void)
{
    return &gTeb;
}
