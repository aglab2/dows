#include "windows.h"

#include "ntstatus.h"
#include "rsrc.h"
#include "input.h"

#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <winternl.h>
#include <wchar.h>
#include <unistd.h>
#ifdef __APPLE__
#include <mach-o/dyld.h>
#endif

#include <algorithm>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <future>

typedef BOOL WINAPI (*DllMainFn)( HINSTANCE hinst, DWORD reason, LPVOID reserved );
typedef HRESULT WINAPI (*DllRegisterServerFn)( void );

struct deferred_dll
{
    HMODULE id;
    std::string path;
    std::string name;
    DllMainFn dllMain;
    DllRegisterServerFn dllRegisterServer;
    deferred_dll* next;
};

#ifdef __APPLE__
static const char dll_suffix[] = ".dylib";
#else
static const char dll_suffix[] = ".so";
#endif

static deferred_dll* g_deferred_dll = NULL;

static std::recursive_mutex g_mutex;

struct Dll
{
    HMODULE id;
    HMODULE virtual_id;
    std::string path;
    std::string name;
    DllMainFn dllMain;
    DllRegisterServerFn dllRegisterServer;
    bool active = false;
    int ref_count = 1;
    void* hndl = NULL;

    Dll(HMODULE i, HMODULE vi, std::string p, std::string n, DllMainFn fn, DllRegisterServerFn srvFn)
        : id(i), virtual_id(vi), path(std::move(p)), name(std::move(n)), dllMain(fn), dllRegisterServer(srvFn) {}

    ~Dll()
    {
        if (hndl) dlclose(hndl);
    }

    Dll(const Dll&) = delete;
    Dll& operator=(const Dll&) = delete;
};

using DllPtr = std::shared_ptr<Dll>;

static std::map<HMODULE, DllPtr> g_dlls;
static std::map<std::string, DllPtr> g_dlls_path;
static std::map<std::string, DllPtr> g_dlls_name;
static std::set<int> g_free_dll_ids;
static int g_next_dll_virtual_id = 0;

// Important to have it as a define because it must be placed very early on
#define HM_RESOLVE(hm) do{ \
    void *ret_addr = __builtin_return_address(0); \
    Dl_info info; \
    if (!dladdr(ret_addr, &info)) \
        abort(); \
    std::lock_guard<std::recursive_mutex> lck(g_mutex); \
    auto it = g_dlls_path.find(info.dli_fname); \
    if (it == g_dlls_path.end()) \
        abort(); \
    hm = it->second->id; \
} while(0)

using ResourcesPtr = std::shared_ptr<const Resources>;

static std::mutex g_rsrc_mutex;
static std::map<HMODULE, ResourcesPtr> g_rsrcs;

static void publish_resources(const DllPtr& dll)
{
    auto rsrc = std::make_shared<const Resources>(dows_load_resource(dll->path));
    std::lock_guard<std::mutex> lck(g_rsrc_mutex);
    if (dll->id)
        g_rsrcs[dll->id] = rsrc;
    g_rsrcs[dll->virtual_id] = rsrc;
}

static void unpublish_resources(const DllPtr& dll)
{
    std::lock_guard<std::mutex> lck(g_rsrc_mutex);
    g_rsrcs.erase(dll->id);
    g_rsrcs.erase(dll->virtual_id);
}

static ResourcesPtr get_module_resources(HMODULE hm)
{
    if (!hm)
    {
        abort();
    }

    std::lock_guard<std::mutex> lck(g_rsrc_mutex);
    auto it = g_rsrcs.find(hm);
    if (it == g_rsrcs.end())
        return nullptr;

    return it->second;
}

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

extern "C" HRESULT dows_register_rgs(const char *script, const wchar_t *module_name);

static HRESULT register_dll_resources(const DllPtr& dll)
{
    std::string path = get_dll_dir(dll->path) + "/" + dll->name + ".rgs";
    std::ifstream fp(path, std::ios::binary);
    if (!fp.is_open())
        return S_OK;

    std::string script((std::istreambuf_iterator<char>(fp)), std::istreambuf_iterator<char>());
    // TODO: this technically fails for non ASCII symbols but really this will never happen
    std::wstring module = std::wstring(dll->name.begin(), dll->name.end()) + L".dll";
    return dows_register_rgs(script.c_str(), module.c_str());
}

static bool start_dll(const DllPtr& dll)
{
    if (!dll->active)
    {
        publish_resources(dll);
        if (dll->dllMain && !dll->dllMain((HINSTANCE) dll->id, DLL_PROCESS_ATTACH, NULL))
            return false;

        if (dll->dllRegisterServer && FAILED(dll->dllRegisterServer()))
            abort();

        dll->active = true;
    }
    return true;
}

extern "C"
{

HRESULT __cdecl __wine_register_resources(void)
{
    HMODULE hm;
    HM_RESOLVE(hm);
    return register_dll_resources(g_dlls.at(hm));
}

void dows_dll_register_ex(const char* path, DllMainFn dllMain, HMODULE hm, DllRegisterServerFn dllRegisterServer)
{
    std::string name = get_dll_name(path);
    g_deferred_dll = new deferred_dll{ hm, path, name, dllMain, dllRegisterServer, g_deferred_dll };
}

void dows_dll_register(const char* path, DllMainFn dllMain, HMODULE hm)
{
    dows_dll_register_ex(path, dllMain, hm, nullptr);
}

void dows_dll_unregister(HMODULE hModule)
{
    std::lock_guard<std::recursive_mutex> lck(g_mutex);
    auto it = g_dlls.find(hModule);
    if (it == g_dlls.end())
        return;

    auto dll = it->second;

    unpublish_resources(dll);
    g_dlls.erase(it);
    g_dlls_name.erase(dll->name);
    g_dlls_path.erase(dll->path);

    if (dll->virtual_id != dll->id)
    {
        g_dlls.erase(dll->virtual_id);
        g_free_dll_ids.insert((int) dll->virtual_id);
    }
}

static std::vector<DllPtr> drain_dlls()
{
    std::vector<DllPtr> dlls_to_init;

    while (g_deferred_dll)
    {
        deferred_dll* v = g_deferred_dll;
        g_deferred_dll = v->next;

        std::shared_ptr<Dll> dll;
        {
            auto it = g_dlls_path.find(v->path); 
            if (it != g_dlls_path.end())
            {
                dll = it->second;
            }
        }

        if (!dll)
        {
            dll = std::make_shared<Dll>(v->id, v->id, v->path, v->name, v->dllMain, v->dllRegisterServer);
            g_dlls     [v->id] = dll;
            g_dlls_path[v->path] = dll;
            g_dlls_name[v->name] = dll;
        }
        else
        {
            // continuation from LoadLibrary
            if (dll->id)
                abort();
            
            dll->id = v->id;
            dll->dllMain = v->dllMain;
            dll->dllRegisterServer = v->dllRegisterServer;

            g_dlls[v->id] = dll;
        }

        delete v;
        dlls_to_init.push_back(std::move(dll));
    }

    return dlls_to_init;
}

static void must_start_dlls(std::vector<DllPtr> dlls_to_init)
{
    for (const auto& dll : dlls_to_init)
    {
        if (!start_dll(dll))
            abort();
    }
}

static void must_start_dlls_except(std::vector<DllPtr> dlls_to_init, const DllPtr& aDll)
{
    for (const auto& dll : dlls_to_init)
    {
        if (aDll == dll)
            continue;

        if (!start_dll(dll))
            abort();
    }
}

static void must_start_dll(const DllPtr& dll)
{
    if (!start_dll(dll))
        abort();
}

typedef void (*wakeup_fn)(void*);

extern void init_files();
extern void dows_server_init();
extern void manage_desktop( WCHAR *arg, wakeup_fn, void* );
extern void dows_pid_register(int);
extern int dows_server_process_create();

static std::thread g_explorer_thread;

extern void dows_dirs_init();
extern void install_fonts();

#ifdef __APPLE__
static std::string get_exe_path() {
    char buf[4096], real[PATH_MAX];
    uint32_t len = sizeof(buf);
    if (_NSGetExecutablePath(buf, &len) || !realpath(buf, real)) {
        abort();
    }

    return real;
}
#else
static std::string get_exe_path() {
    char buf[4096];
    ssize_t len = readlink("/proc/self/exe", buf, sizeof(buf) - 1);
    if (len == -1) {
        abort();
    }

    buf[len] = '\0';
    return buf;
}
#endif

extern void dows_thread_init();
extern void virtual_init();
extern void dows_sound_init();
extern "C" void dows_set_image_name(const char* name);
extern "C" void signal_init_process( TEB *teb );
void dows_init(HMODULE hm)
{
    std::string exe = get_exe_path();
    size_t dir_end = exe.find_last_of('/');
    std::string name = (dir_end != std::string::npos) ? exe.substr(dir_end + 1) : exe;
    dows_set_image_name(name.c_str());

    dows_server_init();
    dows_pid_register(dows_server_process_create());
    dows_thread_init();
    signal_init_process(NtCurrentTeb());

    dows_dirs_init();
    install_fonts();
    init_files();

    virtual_init();

    auto dlls = drain_dlls();

    must_start_dll(g_dlls_name["win32u"]);
    must_start_dll(g_dlls_name["gdi32"]);
    must_start_dll(g_dlls_name["user32"]);

    must_start_dlls(std::move(dlls));

    // Main executable is technically reinterpreted as dll as well
    {
        auto dll = std::make_shared<Dll>(hm, hm, std::move(exe), std::move(name), nullptr, nullptr);

        g_dlls     [dll->id]   = dll;
        g_dlls_path[dll->path] = dll;
        g_dlls_name[dll->name] = dll;

        publish_resources(dll);
        dll->active = true;
    }

    std::promise<void> promise;
    g_explorer_thread = std::thread([&]() {
        dows_thread_init();
        manage_desktop( L"", [](void* ctx){
            reinterpret_cast<std::promise<void>*>(ctx)->set_value();
        }, &promise );
    });
    g_explorer_thread.detach();
    promise.get_future().wait();

    dows_sound_init();
    dows::input::start();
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

static HMODULE refdll(const DllPtr& dll)
{
    std::lock_guard<std::recursive_mutex> lck(g_mutex);
    dll->ref_count++;
    if (!dll->hndl)
    {
        // Needed purely for dlsym to function properly
        dll->hndl = dlopen(dll->path.c_str(), RTLD_LAZY);
    }

    return dll->id;
}

HMODULE     WINAPI GetModuleHandleW(LPCWSTR lpModuleName)
{
    std::lock_guard<std::recursive_mutex> lck(g_mutex);
    if (!lpModuleName)
    {
        HMODULE hm;
        HM_RESOLVE(hm);
        return hm;
    }

    std::string name = get_dll_name(wide_to_string(lpModuleName));
    auto dll = find_dll_by_name(name);
    if (!dll)
        return NULL;

    return refdll(dll);
}

HMODULE     WINAPI GetModuleHandleA(LPCSTR lpModuleName)
{
    std::lock_guard<std::recursive_mutex> lck(g_mutex);
    if (!lpModuleName)
    {
        HMODULE hm;
        HM_RESOLVE(hm);
        return hm;
    }

    std::string name = get_dll_name(lpModuleName);
    auto dll = find_dll_by_name(name);
    if (!dll)
        return NULL;

    return refdll(dll);
}

BOOL WINAPI GetModuleHandleExW(DWORD flags, LPCWSTR str, HMODULE* phm)
{
    std::lock_guard<std::recursive_mutex> lck(g_mutex);

    if (flags & GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS)
    {
        Dl_info info;
        if (!dladdr(str, &info))
            abort();

        auto it = g_dlls_path.find(info.dli_fname);
        if (it == g_dlls_path.end())
            abort();

        it->second->ref_count++;
        *phm = it->second->id;
        return TRUE;
    }

    if (flags)
    {
        abort();
    }

    std::string path = wide_to_string(str);
    std::string name = get_dll_name(path);

    auto dll = find_dll_by_path(path);
    if (*str != L'/' && !dll)
    {
        dll = find_dll_by_name(name);
    }

    if (dll)
    {
        *phm = refdll(dll);
        return TRUE;
    }
    else
    {
        abort();
        return FALSE;
    }
}

BOOL WINAPI GetModuleHandleExA(DWORD flags, LPCSTR str, HMODULE* phm)
{
    std::lock_guard<std::recursive_mutex> lck(g_mutex);

    if (flags & GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS)
    {
        Dl_info info;
        if (!dladdr(str, &info))
            abort();

        auto it = g_dlls_path.find(info.dli_fname);
        if (it == g_dlls_path.end())
            abort();

        it->second->ref_count++;
        *phm = it->second->id;
        return TRUE;
    }

    if (flags)
    {
        abort();
    }

    std::string path = str;
    std::string name = get_dll_name(path);

    auto dll = find_dll_by_path(path);
    if (*str != '/' && !dll)
    {
        dll = find_dll_by_name(name);
    }

    if (dll)
    {
        *phm = refdll(dll);
        return TRUE;
    }
    else
    {
        abort();
        return FALSE;
    }
}

HMODULE     WINAPI LoadLibraryW(LPCWSTR lpLibFileName)
{
    if (!lpLibFileName)
        abort();

    std::string path = wide_to_string(lpLibFileName);
    return LoadLibraryA(path.c_str());
}

HMODULE     WINAPI LoadLibraryA(LPCSTR lpLibFileName)
{
    if (!lpLibFileName)
        abort();

    std::string path = lpLibFileName;
#ifdef __APPLE__
    char real[PATH_MAX];
    if (*lpLibFileName == '/' && realpath(lpLibFileName, real))
        path = real;
#endif
    std::string name = get_dll_name(path);

    auto dll = find_dll_by_path(path);
    if (*lpLibFileName != '/' && !dll)
    {
        dll = find_dll_by_name(name);
    }

    if (dll)
    {
        (void) refdll(dll);
        must_start_dll(dll);
    }
    else
    {
        // Fun fact - during 'dlopen' library can already start self-inferring like asking GetModuleHandle
        // We need to have something to return for queries before __ImageBase is even available.
        std::string unixPath;
        void* hndl;
        if (0 == strncmp(lpLibFileName, "wine", 4))
        {
            const char* loc = strchr(lpLibFileName, '.');
            if (0 != strcmp(loc, ".drv"))
            {
                abort();
            }

            unixPath = get_dll_dir(g_dlls_name["user32"]->path) + "/lib" + std::string{ lpLibFileName, loc } + dll_suffix;
        }
        else if (*lpLibFileName != '\\' && *lpLibFileName != '/')
        {
            const char* loc = strchr(lpLibFileName, '.');
            if (0 != strcmp(loc, ".dll"))
            {
                abort();
            }

            unixPath = get_dll_dir(g_dlls_name["user32"]->path) + "/lib" + std::string{ lpLibFileName, loc } + dll_suffix;
        }
        else if (*lpLibFileName == '\\' || *lpLibFileName == '/')
        {
            unixPath = path;
        }
        else
        {
            abort();
        }

        {
            std::lock_guard<std::recursive_mutex> lck(g_mutex);

            int id;
            if (g_free_dll_ids.empty())
            {
                id = ++g_next_dll_virtual_id;
            }
            else
            {
                auto it = g_free_dll_ids.begin();
                id = *it;
                g_free_dll_ids.erase(it);
            }

            dll = std::make_shared<Dll>(nullptr, (HMODULE) id, unixPath, name, [](HINSTANCE hinst, DWORD reason, LPVOID reserved) -> BOOL { return true; }, nullptr);
            g_dlls[dll->virtual_id] = dll;
            g_dlls_path[unixPath] = dll;
            g_dlls_name[name] = dll;
            hndl = dlopen(unixPath.c_str(), RTLD_LAZY);
            if (!hndl)
            {
                printf("%s -> %s\n", lpLibFileName, dlerror());

                g_dlls.erase(dll->id);
                g_dlls.erase(dll->virtual_id);
                g_dlls_path.erase(unixPath);
                g_dlls_name.erase(name);

                return NULL;
            }
        }

        must_start_dlls_except(drain_dlls(), dll);

        if (!start_dll(dll))
        {
            unpublish_resources(dll);
            g_dlls.erase(dll->id);
            g_dlls.erase(dll->virtual_id);
            g_dlls_path.erase(unixPath);
            g_dlls_name.erase(name);

            return NULL;
        }

        dll->hndl = hndl;
        // Some libraries do not include __ImageBase because they do not need to use it for UI. Just use virtual_id then.
        if (!dll->id)
            dll->id = dll->virtual_id;
    }

    return (HMODULE) dll->id;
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

    auto it = g_dlls.find(hModule);
    if (it == g_dlls.end())
        return FALSE;

    auto dll = it->second;

    if (--dll->ref_count > 0)
        return TRUE;

    if (dll->dllMain)
        dll->dllMain((HINSTANCE) dll->id, DLL_PROCESS_DETACH, NULL);

    unpublish_resources(dll);
    g_dlls.erase(it);
    g_dlls_name.erase(dll->name);
    g_dlls_path.erase(dll->path);

    if (dll->virtual_id != dll->id)
    {
        g_dlls.erase(dll->virtual_id);
        g_free_dll_ids.insert((int) dll->virtual_id);
    }

    return TRUE;
}

FARPROC     WINAPI GetProcAddress(HMODULE hModule, LPCSTR lpProcName)
{
    if (!hModule || !lpProcName)
        abort();

    auto it = g_dlls.find(hModule);
    if (it == g_dlls.end())
        return NULL;

    void* fn = dlsym(it->second->hndl, lpProcName);
    return (FARPROC) fn;
}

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

HRSRC       WINAPI FindResourceW(HMODULE hm, LPCWSTR name, LPCWSTR type)
{
    if (!hm) HM_RESOLVE(hm);

    const ResourcesPtr rsrc = get_module_resources(hm);
    if (!rsrc)
        return NULL;

    ResIdent type_ident = make_type_ident(hm, type);
    ResIdent name_ident = make_name_ident(name);

    const ResourceData* data = rsrc->find(type_ident, name_ident, 0 /*lang*/);
    if (!data)
        data = rsrc->find(name_ident, type_ident, 0 /*lang*/);

    return (HRSRC)data;
}

HRSRC       WINAPI FindResourceA(HMODULE hm, LPCSTR name, LPCSTR type)
{
    if (!hm) HM_RESOLVE(hm);

    const ResourcesPtr rsrc = get_module_resources(hm);
    if (!rsrc)
        return NULL;

    ResIdent type_ident = make_type_ident(hm, type);
    ResIdent name_ident = make_name_ident(name);

    const ResourceData* data = rsrc->find(type_ident, name_ident, 0 /*lang*/);

    return (HRSRC)data;
}

HRSRC       WINAPI FindResourceExW(HMODULE hm, LPCWSTR name, LPCWSTR type, WORD lang)
{
    if (!hm) HM_RESOLVE(hm);

    if (!name && !type)
        return NULL;

    const ResourcesPtr rsrc = get_module_resources(hm);
    if (!rsrc)
        return NULL;

    ResIdent type_ident = make_type_ident(hm, type);
    ResIdent name_ident = make_name_ident(name);
    DWORD lang_dword = lang;

    const ResourceData* data = rsrc->find(type_ident, name_ident, lang_dword);
    if (!data)
        data = rsrc->find(name_ident, type_ident, lang_dword);

    return (HRSRC)data;
}

HRSRC       WINAPI FindResourceExA(HMODULE hm, LPCSTR name, LPCSTR type, WORD lang)
{
    if (!hm) HM_RESOLVE(hm);

    if (!name && !type)
        return NULL;

    const ResourcesPtr rsrc = get_module_resources(hm);
    if (!rsrc)
        return NULL;

    ResIdent type_ident = make_type_ident(hm, type);
    ResIdent name_ident = make_name_ident(name);
    DWORD lang_dword = lang;

    const ResourceData* data = rsrc->find(type_ident, name_ident, lang_dword);

    return (HRSRC)data;
}

HGLOBAL     WINAPI LoadResource(HMODULE hm, HRSRC rs)
{
    if (!hm) HM_RESOLVE(hm);

    if (!rs)
        return NULL;

    if (!get_module_resources(hm))
        return NULL;

    ResourceData* handle = reinterpret_cast<ResourceData*>(rs);
    if (!handle)
        return NULL;

    /* Return pointer to existing resource data - no copy needed */
    return (HGLOBAL)handle->data();
}

LPVOID      WINAPI LockResource(HGLOBAL hg)
{
    return hg;
}

DWORD       WINAPI SizeofResource(HMODULE hm, HRSRC rs)
{
    (void) hm;

    if (!rs)
        return 0;

    ResourceData* handle = reinterpret_cast<ResourceData*>(rs);
    if (!handle || !handle)
        return 0;

    return handle->size();
}

BOOL        WINAPI FreeResource(HGLOBAL hg)
{
    (void)hg;
    return TRUE;
}

#ifndef min
#define min(a,b)   (((a) < (b)) ? (a) : (b))
#endif

/**************************************************************************
 *	RtlCopyUnicodeString   (NTDLL.@)
 *
 * Copies from one UNICODE_STRING to another.
 *
 * RETURNS
 *     nothing
 */
void WINAPI RtlCopyUnicodeString( UNICODE_STRING *dst, const UNICODE_STRING *src )
{
    if (src)
    {
        unsigned int len = min( src->Length, dst->MaximumLength );
        memcpy( dst->Buffer, src->Buffer, len );
        dst->Length = len;
        /* append terminating '\0' if enough space */
        if (len < dst->MaximumLength) dst->Buffer[len / sizeof(WCHAR)] = 0;
    }
    else dst->Length = 0;
}

NTSTATUS WINAPI LdrGetDllFullName(HMODULE module, PUNICODE_STRING name)
{
    std::lock_guard<std::recursive_mutex> lck(g_mutex);
    NTSTATUS status;

    if (!module) abort();

    auto it = g_dlls.find(module);
    if (it == g_dlls.end())
        return -1;

    auto dll = it->second;

    size_t wcslen = mbstowcs(NULL, dll->path.c_str(), 0);
    std::wstring s(wcslen + 1, L'\0');
    mbstowcs(&s[0], dll->path.c_str(), wcslen + 1);

    UNICODE_STRING dllstr{
        .Length = s.size() * sizeof(WCHAR),
        .MaximumLength = s.capacity() * sizeof(WCHAR),
        .Buffer = (PWSTR) s.data(),
    };

    {
        RtlCopyUnicodeString( name, &dllstr );
        if (name->MaximumLength < dllstr.Length + sizeof(WCHAR)) status = STATUS_BUFFER_TOO_SMALL;
        else status = STATUS_SUCCESS;
    }

    return status;
}

DWORD       WINAPI GetModuleFileNameW(HMODULE hm, LPWSTR str, DWORD sz)
{
    if (!hm) HM_RESOLVE(hm);

    std::lock_guard<std::recursive_mutex> lck(g_mutex);

    auto it = g_dlls.find(hm);
    if (it == g_dlls.end())
        abort();

    auto dll = it->second;
    return mbstowcs((wchar_t*) str, dll->path.c_str(), sz);
}

DWORD       WINAPI GetModuleFileNameA(HMODULE hm, LPSTR str, DWORD sz)
{
    if (!hm) HM_RESOLVE(hm);

    std::lock_guard<std::recursive_mutex> lck(g_mutex);

    auto it = g_dlls.find(hm);
    if (it == g_dlls.end())
        abort();

    auto dll = it->second;
    size_t szx = min(sz, 1 + dll->path.size());
    memcpy(str, dll->path.c_str(), szx);

    return szx;
}

}

void dows_foreach_dll(int what)
{
    std::lock_guard<std::recursive_mutex> lck(g_mutex);
    for (const auto& [path, dll] : g_dlls_path)
    {
        if (dll->dllMain)
            dll->dllMain((HINSTANCE) dll->id, what, NULL);
    }
}

template<class C>
static BOOL enum_resource_languages(HMODULE hm, const C* type, const C* name,
                                    BOOL (CALLBACK *proc)(HMODULE, const C*, const C*, WORD, LONG_PTR),
                                    LONG_PTR param)
{
    std::vector<DWORD> langs;
    {
        const ResourcesPtr rsrc = get_module_resources(hm);
        if (!rsrc) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
        const ResIdent type_ident = make_type_ident(hm, type);
        const ResIdent name_ident = make_name_ident(name);
        auto it = rsrc->resources.find(ResourceKey{type_ident, name_ident});
        if (it == rsrc->resources.end())
            it = rsrc->resources.find(ResourceKey{name_ident, type_ident});
        if (it == rsrc->resources.end()) { SetLastError(ERROR_RESOURCE_TYPE_NOT_FOUND); return FALSE; }
        for (auto& kv : it->second) langs.push_back(kv.first);
    }
    for (DWORD lang : langs)
        if (!proc(hm, type, name, (WORD)lang, param))
            break;
    return TRUE;
}

BOOL WINAPI EnumResourceLanguagesA(HMODULE hm, LPCSTR type, LPCSTR name, ENUMRESLANGPROCA proc, LONG_PTR param)
{
    if (!hm) HM_RESOLVE(hm);
    return enum_resource_languages<char>(hm, type, name, proc, param);
}

BOOL WINAPI EnumResourceLanguagesW(HMODULE hm, LPCWSTR type, LPCWSTR name, ENUMRESLANGPROCW proc, LONG_PTR param)
{
    if (!hm) HM_RESOLVE(hm);
    return enum_resource_languages<WCHAR>(hm, type, name, proc, param);
}

BOOL WINAPI EnumResourceNamesW(HMODULE hm, LPCWSTR type, ENUMRESNAMEPROCW proc, LONG_PTR param)
{
    if (!hm) HM_RESOLVE(hm);

    const ResourcesPtr rsrc = get_module_resources(hm);
    if (!rsrc)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }

    const ResIdent type_ident = make_type_ident(hm, type);
    bool found = false;
    for (const auto& [key, langs] : rsrc->resources)
    {
        if (!(key.type == type_ident))
            continue;

        found = true;
        std::wstring name;
        LPWSTR ptr = NULL;
        if (const DWORD* id = std::get_if<DWORD>(&key.name))
        {
            ptr = MAKEINTRESOURCEW(*id);
        }
        else
        {
            const auto& str = std::get<std::string>(key.name);
            name.resize(str.size());
            size_t len = mbstowcs(name.data(), str.c_str(), name.size());
            name.resize(len == (size_t)-1 ? 0 : len);
            ptr = name.data();
        }

        if (!proc(hm, type, ptr, param))
            return TRUE;
    }

    if (!found) SetLastError(ERROR_RESOURCE_TYPE_NOT_FOUND);
    return found;
}

HMODULE WINAPI LoadLibraryExA(LPCSTR name, HANDLE file, DWORD flags)
{
    if (file) abort();
    (void)flags;
    return LoadLibraryA(name);
}
