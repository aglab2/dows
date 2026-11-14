#include "windows.h"

#include <stdio.h>
#include <stdlib.h>

#include <map>
#include <memory>
#include <vector>
#include <string>

typedef BOOL WINAPI (*DllMainFn)( HINSTANCE hinst, DWORD reason, LPVOID reserved );

struct deferred_dll
{
    int id;
    std::string path;
    DllMainFn dllMain;
    deferred_dll* next = NULL;
};

static int g_next_dll_id = 0;
static deferred_dll* g_deferred_dll = NULL;

struct Dll
{
    std::string path;
    DllMainFn dllMain;
};

using DllPtr = std::shared_ptr<Dll>;

static std::map<int, DllPtr> g_dlls;
static std::map<std::string, DllPtr> g_dlls_path;
static std::map<std::string, DllPtr> g_dlls_name;

extern "C"
{

int dows_dll_register(const char* path, DllMainFn dllMain)
{
    int id = g_next_dll_id++;
    g_deferred_dll = new deferred_dll{ id, path, dllMain };
    return id;
}

extern void registry_init();

void dows_init()
{
    registry_init();
    while (g_deferred_dll)
    {
        deferred_dll* v = g_deferred_dll;
        g_deferred_dll = v->next;

        auto dll = std::make_shared<Dll>(v->dllMain);

        g_dlls[v->id] = dll;
        g_dlls_path[v->path] = dll;
        g_dlls_name[v->name] = dll;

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

WINBASEAPI BOOL        WINAPI FreeLibrary(HMODULE id)
{
    auto it = g_dlls.find((int) id);
    if (it == g_dlls.end())
        abort();

    auto dll = it->second;
    dll->dllMain(NULL, DLL_PROCESS_DETACH, NULL);

    g_dlls.erase(it);
    g_dlls_name.erase(dll->name);
    g_dlls_path.erase(dll->path);
}

FARPROC     WINAPI GetProcAddress(HMODULE hModule, LPCSTR lpProcName)
{
    abort();
}

}
