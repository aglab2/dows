#define _GNU_SOURCE
#include "windows.h"

#include <dlfcn.h>
#include <stdlib.h>

extern int __wine_unix_lib_init(void);
static BOOL WINAPI DllMain( HINSTANCE hinst, DWORD reason, LPVOID reserved )
{
    if (reason == DLL_PROCESS_ATTACH) __wine_unix_lib_init();

    return TRUE;
}

extern int dows_dll_register(const char* name, void* dllMain);

static int _key = 0;

__attribute__((constructor))
static void _enter()
{
    Dl_info info;
    if (!dladdr((void *)_enter, &info))
        abort();

    _key = dows_dll_register(info.dli_fname, DllMain);
}
