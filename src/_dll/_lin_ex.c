#define _GNU_SOURCE
#include "windows.h"

#include <dlfcn.h>
#include <stdlib.h>

extern BOOL WINAPI DllMain( HINSTANCE hinst, DWORD reason, LPVOID reserved );

extern HRESULT WINAPI DllRegisterServer( void );

extern void dows_dll_register_ex(const char* name, void* dllMain, HMODULE hm, void* dllRegisterServer);
extern void dows_dll_unregister(HMODULE hm);

__attribute__((visibility("hidden"))) IMAGE_DOS_HEADER __ImageBase;

__attribute__((constructor))
static void _enter()
{
    Dl_info info;
    if (!dladdr((void *)_enter, &info))
        abort();

    dows_dll_register_ex(info.dli_fname, DllMain, (HMODULE) &__ImageBase, DllRegisterServer);
}

__attribute__((destructor))
static void _exit()
{
    dows_dll_unregister((HMODULE) &__ImageBase);
}
