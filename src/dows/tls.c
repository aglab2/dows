#include "windows.h"

#include "winternl.h"

static RTL_USER_PROCESS_PARAMETERS gProcessParams = {
    .wShowWindow = 1,
};

static struct _PEB gPeb = {
    .ProcessParameters = &gProcessParams
};

PEB *WINAPI RtlGetCurrentPeb(void)
{
    return &gPeb;
}

_Thread_local struct _TEB gTeb = {
    .Peb = &gPeb,
};

struct _TEB * WINAPI NtCurrentTeb(void)
{
    return &gTeb;
}
