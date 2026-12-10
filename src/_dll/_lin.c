#define _GNU_SOURCE
#include "windows.h"

#include <dlfcn.h>
#include <stdlib.h>

extern BOOL WINAPI DllMain( HINSTANCE hinst, DWORD reason, LPVOID reserved );

extern void dows_dll_register(const char* name, void* dllMain, HMODULE hm);
extern void dows_dll_unregister(HMODULE hm);

__attribute__((visibility("hidden"))) IMAGE_DOS_HEADER __ImageBase;

__attribute__((constructor))
static void _enter()
{
    Dl_info info;
    if (!dladdr((void *)_enter, &info))
        abort();

    dows_dll_register(info.dli_fname, DllMain, (HMODULE) &__ImageBase);
}

__attribute__((constructor))
static void _exit()
{
    dows_dll_unregister((HMODULE) &__ImageBase);
}
