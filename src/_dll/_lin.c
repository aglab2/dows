#define _GNU_SOURCE
#include "windows.h"

#include <dlfcn.h>
#include <stdlib.h>

extern BOOL WINAPI DllMain( HINSTANCE hinst, DWORD reason, LPVOID reserved );

extern int dows_dll_register(const char* name, void* dllMain);
extern void dows_dll_unregister(int);

static int _key = 0;

__attribute__((constructor))
static void _enter()
{
    Dl_info info;
    if (!dladdr((void *)_enter, &info))
        abort();

    _key = dows_dll_register(info.dli_fname, DllMain);
}

__attribute__((destructor))
static void _leave()
{
    if (_key)
        dows_dll_unregister(_key);
}
