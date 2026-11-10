#include "windows.h"

#include "winternl.h"

struct _PEB gPeb;

_Thread_local struct _TEB gTeb = {
    .Peb = &gPeb,
};

struct _TEB * WINAPI NtCurrentTeb(void)
{
    return &gTeb;
}
