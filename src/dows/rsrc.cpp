#include "windows.h"

#include <stdio.h>
#include <stdlib.h>

#include <map>
#include <string>

typedef BOOL WINAPI (*DllMainFn)( HINSTANCE hinst, DWORD reason, LPVOID reserved );

struct deferred_dll
{
    int id;
    std::string name;
    DllMainFn dllMain;
    deferred_dll* next = NULL;
};

static int g_next_dll_id = 0;
static deferred_dll* g_deferred_dll = NULL;

struct Dll
{
    DllMainFn dllMain;
};
static std::map<int, Dll> g_dlls;

extern "C"
{

int dows_dll_register(const char* name, DllMainFn dllMain)
{
    g_deferred_dll = new deferred_dll{ g_next_dll_id++, name, dllMain };
    return 1;
}

void dows_dll_unregister(int id)
{
    auto it = g_dlls.find(id);
    if (it == g_dlls.end())
        abort();

    it->second.dllMain(NULL, DLL_PROCESS_DETACH, NULL);
    g_dlls.erase(it);
}

extern void registry_init();

void dows_init()
{
    registry_init();
    while (g_deferred_dll)
    {
        deferred_dll* v = g_deferred_dll;
        g_deferred_dll = v->next;

        g_dlls[v->id] = Dll{ v->dllMain };
        v->dllMain(NULL, DLL_PROCESS_ATTACH, NULL);

        delete v;
    }
}

HRSRC       WINAPI FindResourceW(HMODULE hm, LPCWSTR type, LPCWSTR name)
{
    abort();
}

HRSRC       WINAPI FindResourceA(HMODULE,LPCSTR,LPCSTR)
{
    abort();
}

HGLOBAL     WINAPI LoadResource(HMODULE hm, HRSRC rs)
{
    abort();
}

LPVOID      WINAPI LockResource(HGLOBAL rs)
{
    abort();
}

DWORD       WINAPI SizeofResource(HMODULE hm, HRSRC rs)
{
    abort();
}

BOOL        WINAPI FreeResource(HGLOBAL hm)
{
    abort();
}

HRSRC       WINAPI FindResourceExW(HMODULE hm, LPCWSTR type, LPCWSTR name, WORD lang)
{
    (void) lang;
}

}
