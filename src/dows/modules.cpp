#include "windows.h"

#include "rsrc.h"

#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include <algorithm>
#include <map>
#include <memory>
#include <mutex>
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

static std::recursive_mutex g_mutex;

struct Dll
{
    int id;
    std::string path;
    std::string name;
    DllMainFn dllMain;
    bool active = false;
    Resources rsrc;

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

static std::string get_dll_dir(const std::string& path)
{
    size_t last_sep = path.find_last_of("/\\");
    return (last_sep != std::string::npos) ? path.substr(0, last_sep) : path;
}

static void start_dll(const DllPtr& dll)
{
    if (!dll->active)
    {
        dll->rsrc = dows_load_resource(dll->path);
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

static void drain_dlls()
{
    std::vector<DllPtr> dlls_to_init;

    while (g_deferred_dll)
    {
        deferred_dll* v = g_deferred_dll;
        g_deferred_dll = v->next;

        auto dll = std::make_shared<Dll>(v->id, v->path, v->name, v->dllMain);

        g_dlls     [v->id] = dll;
        g_dlls_path[v->path] = dll;
        g_dlls_name[v->name] = dll;

        delete v;
        dlls_to_init.push_back(std::move(dll));
    }

    for (const auto& dll : dlls_to_init)
    {
        start_dll(dll);
    }
}

extern void init_files();
extern void dows_server_init();
extern void manage_desktop( WCHAR *arg );

static char *strmake( const char* fmt, ... ) __attribute__ ((__format__ (__printf__, 1, 2)));
static inline char *strmake( const char* fmt, ... )
{
    int n;
    size_t size = 100;
    va_list ap;

    for (;;)
    {
        char *p = (char*) malloc( size );
        va_start( ap, fmt );
	n = vsnprintf( p, size, fmt, ap );
	va_end( ap );
        if (n == -1) size *= 2;
        else if ((size_t)n >= size) size = n + 1;
        else return p;
        free( p );
    }
}

static inline char *get_dirname( const char *file )
{
    const char *end = strrchr( file, '/' );
    if (!end) return strdup( "." );
    if (end == file) end++;
    return strmake( "%.*s", (int)(end - file), file );
}

static inline char *get_bindir( const char *argv0 )
{
#ifndef _WIN32
    char *dir = NULL;

#if defined(__linux__) || defined(__FreeBSD_kernel__) || defined(__NetBSD__) \
        || defined(__CYGWIN__) || defined(__MSYS__)
    dir = realpath( "/proc/self/exe", NULL );
#elif defined (__FreeBSD__) || defined(__DragonFly__)
    static int pathname[] = { CTL_KERN, KERN_PROC, KERN_PROC_PATHNAME, -1 };
    size_t path_size = PATH_MAX;
    char *path = xmalloc( path_size );
    if (!sysctl( pathname, ARRAY_SIZE(pathname), path, &path_size, NULL, 0 ))
        dir = realpath( path, NULL );
    free( path );
#elif defined(__APPLE__)
    uint32_t path_size = PATH_MAX;
    char *path = xmalloc( path_size );
    if (!_NSGetExecutablePath( path, &path_size ))
        dir = realpath( path, NULL );
    free( path );
#endif
    if (!dir && !(dir = realpath( argv0, NULL ))) return NULL;
    return get_dirname( dir );
#else
    char path[MAX_PATH], *p;
    GetModuleFileNameA( NULL, path, ARRAYSIZE(path) );
    for (p = path; *p; p++) if (*p == '\\') *p = '/';
    return get_dirname( path );
#endif
}

extern "C" const char *config_dir;

void dows_init()
{
    config_dir = get_bindir(NULL);

    dows_server_init();
    init_files();
    drain_dlls();

    manage_desktop( L"" );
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
    std::lock_guard<std::recursive_mutex> lck(g_mutex);
    auto it = g_dlls_name.find(name);
    if (it != g_dlls_name.end())
        return it->second;

    return nullptr;
}

static DllPtr find_dll_by_path(const std::string& path)
{
    std::lock_guard<std::recursive_mutex> lck(g_mutex);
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
        size_t sz = strlen(lpLibFileName);
        if (0 != strncmp(lpLibFileName, "wine", 4))
        {
            abort();
        }

        const char* loc = strchr(lpLibFileName, '.');
        if (0 != strcmp(loc, ".drv"))
        {
            abort();
        }

        std::string path = get_dll_dir(g_dlls_name["user32"]->path) + "/lib" + std::string{ lpLibFileName, loc } + ".so";

        std::lock_guard<std::recursive_mutex> lck(g_mutex);
        void* hndl = dlopen(path.c_str(), RTLD_LAZY);
        if (!hndl)
        {
            return NULL;
        }

        drain_dlls();
        dll = find_dll_by_path(path);
        if (!dll)
            abort();
    }

    start_dll(dll);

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
    std::lock_guard<std::recursive_mutex> lck(g_mutex);
    if (!hModule)
        return FALSE;

    int id = reinterpret_cast<int>(hModule);
    auto it = g_dlls.find(id);
    if (it == g_dlls.end())
        return FALSE;

    auto dll = it->second;
    dll->dllMain((HINSTANCE) dll->id, DLL_PROCESS_DETACH, NULL);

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

struct ResourceHandle
{
    const ResourceData* data;
    DWORD               lang;
};

/* Check if a value is a numeric resource identifier (made via MAKEINTRESOURCE) */
static bool is_numeric_identifier(LPCWSTR ptr)
{
    return ((ULONG_PTR)ptr & 0xFFFF) == (ULONG_PTR)ptr;
}

static bool is_numeric_identifier(LPCSTR ptr)
{
    return ((ULONG_PTR)ptr & 0xFFFF) == (ULONG_PTR)ptr;
}

/* Convert type parameter to ResIdent */
static ResIdent make_type_ident(HMODULE hm, LPCWSTR type)
{
    (void)hm;
    if (is_numeric_identifier(type))
        return (DWORD)(ULONG_PTR)type;
    return std::string(wide_to_string(type));
}

static ResIdent make_type_ident(HMODULE hm, LPCSTR type)
{
    (void)hm;
    if (is_numeric_identifier(type))
        return (DWORD)(ULONG_PTR)type;
    return std::string(type);
}

/* Convert name parameter to ResIdent */
static ResIdent make_name_ident(LPCWSTR name)
{
    if (is_numeric_identifier(name))
        return (DWORD)(ULONG_PTR)name;
    return std::string(wide_to_string(name));
}

static ResIdent make_name_ident(LPCSTR name)
{
    if (is_numeric_identifier(name))
        return (DWORD)(ULONG_PTR)name;
    return std::string(name);
}

static ResourceHandle* create_resource_handle(const ResourceData* data, DWORD lang)
{
    if (!data)
        abort();

    auto* handle = new ResourceHandle();
    handle->data = data;
    handle->lang = lang;
    return handle;
}

HRSRC       WINAPI FindResourceW(HMODULE hm, LPCWSTR type, LPCWSTR name)
{
    std::lock_guard<std::recursive_mutex> lck(g_mutex);
    if (!hm || (!type && !name))
        return NULL;

    int id = reinterpret_cast<int>(hm);
    auto it = g_dlls.find(id);
    if (it == g_dlls.end())
        return NULL;

    const Resources& rsrc = it->second->rsrc;
    ResIdent type_ident = make_type_ident(hm, type);
    ResIdent name_ident = make_name_ident(name);

    const ResourceData* data = rsrc.find(type_ident, name_ident, 0 /*lang*/);

    auto* handle = create_resource_handle(data, 0);
    return (HRSRC)handle;
}

HRSRC       WINAPI FindResourceA(HMODULE hm, LPCSTR type, LPCSTR name)
{
    std::lock_guard<std::recursive_mutex> lck(g_mutex);
    if (!hm || (!type && !name))
        return NULL;

    int id = reinterpret_cast<int>(hm);
    auto it = g_dlls.find(id);
    if (it == g_dlls.end())
        return NULL;

    const Resources& rsrc = it->second->rsrc;
    ResIdent type_ident = make_type_ident(hm, type);
    ResIdent name_ident = make_name_ident(name);

    const ResourceData* data = rsrc.find(type_ident, name_ident, 0 /*lang*/);

    auto* handle = create_resource_handle(data, 0);
    return (HRSRC)handle;
}

HRSRC       WINAPI FindResourceExW(HMODULE hm, LPCWSTR type, LPCWSTR name, WORD lang)
{
    std::lock_guard<std::recursive_mutex> lck(g_mutex);
    if (!hm || (!type && !name))
        return NULL;

    int id = reinterpret_cast<int>(hm);
    auto it = g_dlls.find(id);
    if (it == g_dlls.end())
        return NULL;

    const Resources& rsrc = it->second->rsrc;
    ResIdent type_ident = make_type_ident(hm, type);
    ResIdent name_ident = make_name_ident(name);
    DWORD lang_dword = lang;

    const ResourceData* data = rsrc.find(type_ident, name_ident, lang_dword);

    auto* handle = create_resource_handle(data, lang_dword);
    return (HRSRC)handle;
}

HRSRC       WINAPI FindResourceExA(HMODULE hm, LPCSTR type, LPCSTR name, WORD lang)
{
    std::lock_guard<std::recursive_mutex> lck(g_mutex);
    if (!hm || (!type && !name))
        return NULL;

    int id = reinterpret_cast<int>(hm);
    auto it = g_dlls.find(id);
    if (it == g_dlls.end())
        return NULL;

    const Resources& rsrc = it->second->rsrc;
    ResIdent type_ident = make_type_ident(hm, type);
    ResIdent name_ident = make_name_ident(name);
    DWORD lang_dword = lang;

    const ResourceData* data = rsrc.find(type_ident, name_ident, lang_dword);

    auto* handle = create_resource_handle(data, lang_dword);
    return (HRSRC)handle;
}

HGLOBAL     WINAPI LoadResource(HMODULE hm, HRSRC rs)
{
    std::lock_guard<std::recursive_mutex> lck(g_mutex);
    if (!hm || !rs)
        return NULL;

    int id = reinterpret_cast<int>(hm);
    auto it = g_dlls.find(id);
    if (it == g_dlls.end())
        return NULL;

    ResourceHandle* handle = reinterpret_cast<ResourceHandle*>(rs);
    if (!handle || !handle->data)
        return NULL;

    /* Return pointer to existing resource data - no copy needed */
    return (HGLOBAL)handle->data->data.data();
}

LPVOID      WINAPI LockResource(HGLOBAL hg)
{
    return hg;
}

DWORD       WINAPI SizeofResource(HMODULE hm, HRSRC rs)
{
    if (!hm || !rs)
        return 0;

    int id = reinterpret_cast<int>(hm);
    auto it = g_dlls.find(id);
    if (it == g_dlls.end())
        return 0;

    ResourceHandle* handle = reinterpret_cast<ResourceHandle*>(rs);
    if (!handle || !handle->data)
        return 0;

    return handle->data->data.size();
}

BOOL        WINAPI FreeResource(HGLOBAL hg)
{
    (void)hg;
    return TRUE;
}

}
