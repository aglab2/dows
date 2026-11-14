#include "windows.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include <algorithm>
#include <map>
#include <memory>
#include <string>

typedef BOOL WINAPI (*DllMainFn)( HINSTANCE hinst, DWORD reason, LPVOID reserved );

struct deferred_dll
{
    int id;
    std::string path;
    std::string name;
    DllMainFn dllMain;
    deferred_dll* next;
};

static int g_next_dll_id = 0;
static deferred_dll* g_deferred_dll = NULL;

struct Dll
{
    int id;
    std::string path;
    std::string name;
    DllMainFn dllMain;
    bool active = false;

    Dll(int i, std::string p, std::string n, DllMainFn fn)
        : id(i), path(std::move(p)), name(std::move(n)), dllMain(fn) {}
};

using DllPtr = std::shared_ptr<Dll>;

static std::map<int, DllPtr> g_dlls;
static std::map<std::string, DllPtr> g_dlls_path;
static std::map<std::string, DllPtr> g_dlls_name;

/* Extract DLL name from path: "C:\\Windows\\system32\\kernel32.dll" -> "kernel32"
 * Also handles "libimm32.so" -> "imm32" by stripping the lib prefix */
static std::string get_dll_name(const std::string& path)
{
    size_t last_sep = path.find_last_of("/\\");
    std::string base = (last_sep != std::string::npos) ? path.substr(last_sep + 1) : path;

    size_t dot = base.find('.');
    if (dot != std::string::npos)
        base = base.substr(0, dot);

    /* Strip "lib" prefix from Unix shared libraries (e.g., libimm32.so -> imm32) */
    if (base.size() > 3 && base.substr(0, 3) == "lib")
        base = base.substr(3);

    /* Convert to lowercase for case-insensitive lookup */
    std::transform(base.begin(), base.end(), base.begin(), ::tolower);
    return base;
}

static void start_dll(const DllPtr& dll)
{
    if (!dll->active)
    {
        dll->dllMain((HINSTANCE) dll->id, DLL_PROCESS_ATTACH, NULL);
        dll->active = true;
    }
}

extern "C"
{

int dows_dll_register(const char* path, DllMainFn dllMain)
{
    int id = g_next_dll_id++;
    std::string name = get_dll_name(path);
    g_deferred_dll = new deferred_dll{ id, path, name, dllMain, g_deferred_dll };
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

        auto dll = std::make_shared<Dll>(v->id, v->path, v->name, v->dllMain);

        g_dlls     [v->id] = dll;
        g_dlls_path[v->path] = dll;
        g_dlls_name[v->name] = dll;

        delete v;
    }

    for (const auto& mod : g_dlls)
    {
        const auto& dll = mod.second;
        if (!dll->active)
        {
            dll->dllMain((HINSTANCE) dll->id, DLL_PROCESS_ATTACH, NULL);
            dll->active = true;
        }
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
    (void) hm;
    (void) type;
    (void) name;
    (void) lang;
    abort();
}

static std::string wide_to_string(const wchar_t* w, size_t len = (size_t)-1)
{
    if (!w)
        return "";
    if (len == (size_t)-1)
        len = wcslen(w);
    if (len == 0)
        return "";

    size_t mblen = wcstombs(NULL, w, 0);
    std::string s(mblen, '\0');
    wcstombs(&s[0], w, mblen + 1);
    return s;
}

static DllPtr find_dll_by_name(const std::string& name)
{
    auto it = g_dlls_name.find(name);
    if (it != g_dlls_name.end())
        return it->second;

    return nullptr;
}

static DllPtr find_dll_by_path(const std::string& path)
{
    auto it = g_dlls_path.find(path);
    if (it != g_dlls_path.end())
        return it->second;

    return nullptr;
}

HMODULE     WINAPI GetModuleHandleW(LPCWSTR lpModuleName)
{
    if (!lpModuleName)
        return NULL;

    std::string name = wide_to_string(lpModuleName);
    std::transform(name.begin(), name.end(), name.begin(), ::tolower);
    auto dll = find_dll_by_name(name);
    if (!dll)
        return NULL;

    return (HMODULE) dll->id;
}

HMODULE     WINAPI GetModuleHandleA(LPCSTR lpModuleName)
{
    if (!lpModuleName)
        return NULL;

    std::string name = lpModuleName;
    std::transform(name.begin(), name.end(), name.begin(), ::tolower);
    auto dll = find_dll_by_name(name);
    if (!dll)
        return NULL;

    return (HMODULE) dll->id;
}

HMODULE     WINAPI LoadLibraryW(LPCWSTR lpLibFileName)
{
    if (!lpLibFileName)
        return NULL;

    std::string path = wide_to_string(lpLibFileName);
    return LoadLibraryA(path.c_str());
}

HMODULE     WINAPI LoadLibraryA(LPCSTR lpLibFileName)
{
    if (!lpLibFileName)
        return NULL;

    std::string path = lpLibFileName;

    auto dll = find_dll_by_path(path);
    if (!dll)
    {
        std::string name = get_dll_name(path);
        dll = find_dll_by_name(name);
    }

    if (!dll)
    {
        abort();
    }

    if (!dll->active)
    {
        dll->dllMain((HINSTANCE) dll->id, DLL_PROCESS_ATTACH, NULL);
        dll->active = true;
    }

    return NULL;
}

HMODULE     WINAPI LoadLibraryExW(LPCWSTR lpLibFileName, HANDLE hFile, DWORD dwFlags)
{
    if (hFile)
        abort();

    (void) dwFlags;
    return LoadLibraryW(lpLibFileName);
}

WINBASEAPI BOOL       WINAPI FreeLibrary(HMODULE hModule)
{
    if (!hModule)
        return FALSE;

    int id = reinterpret_cast<int>(hModule);
    auto it = g_dlls.find(id);
    if (it == g_dlls.end())
        return FALSE;

    auto dll = it->second;
    dll->dllMain(NULL, DLL_PROCESS_DETACH, NULL);

    g_dlls.erase(it);
    g_dlls_name.erase(dll->name);
    g_dlls_path.erase(dll->path);

    return TRUE;
}

FARPROC     WINAPI GetProcAddress(HMODULE hModule, LPCSTR lpProcName)
{
    abort();
#if 0
    if (!hModule || !lpProcName)
        return NULL;

    int id = reinterpret_cast<int>(hModule);
    auto it = g_dlls.find(id);
    if (it == g_dlls.end())
        return NULL;

    (void) it;
    (void) lpProcName;
    return NULL;
#endif
}

}
