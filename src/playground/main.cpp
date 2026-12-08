#include <windows.h>
#include <commctrl.h>

#include "dows.h"

extern "C"
{
#include "ddk/wdm.h"
}

#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>

#include <string>

typedef int (*WinMainFn)(HMODULE, int argc, char **argv);

static char *strmake( const char* fmt, ... ) __attribute__ ((__format__ (__printf__, 1, 2)));
static inline char *strmake( const char* fmt, ... )
{
    int n;
    size_t size = 100;
    va_list ap;

    for (;;)
    {
        char *p = (char*) malloc( size + 10 );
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

__attribute__((visibility("hidden"))) IMAGE_DOS_HEADER __ImageBase;
extern "C" void dows_init(HMODULE hm);

int main(int argc, const char* argv[]) {
    dows_init((HMODULE) &__ImageBase);

    /* Load the Wine HID bus driver, with all the inf data baked in */
    {
        static const GUID GUID_CLASS_SYSTEM =
            { 0x4d36e97d, 0xe325, 0x11ce, { 0x8b, 0xcf, 0x08, 0x00, 0x2b, 0xe1, 0x03, 0x18 } };

        struct dows_driver_info winebus_inf = {
            L"winebus",                 /* service_name */
            L"Wine HID bus driver",     /* description */
            L"Wine HID bus",            /* display_name */
            L"%12%\\winebus.sys",       /* service_binary */
            L"WinePlugPlay",            /* load_order_group */
            1,                          /* service_type: SERVICE_KERNEL_DRIVER */
            3,                          /* start_type: SERVICE_DEMAND_START */
            1,                          /* error_control: SERVICE_ERROR_NORMAL */
            0,                          /* tag */
            &GUID_CLASS_SYSTEM,         /* class_guid */
            L"root\\winebus",           /* hardware_id */
        };

        std::string driver_path = std::string(get_bindir(*argv)) + "/lib/libwinebus.so";
        NTSTATUS status = dows_load_driver(driver_path.c_str(), &winebus_inf);
        fprintf(stderr, "dows_load_driver(%s): 0x%08x\n", driver_path.c_str(), (unsigned) status);

        /* verify the device-enumeration data was recorded under Enum\<hardware_id>:
         * Service and ClassGUID are what the SetupDi and CM_Get APIs resolve from */
        HKEY enum_key;
        if (!RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"System\\CurrentControlSet\\Enum\\root\\winebus",
                           0, KEY_READ, &enum_key))
        {
            wchar_t buf[128];
            DWORD len;
            DWORD type = 0;

            if (!RegQueryValueExW(enum_key, L"Service", NULL, &type, (BYTE *)buf, &len))
                fprintf(stderr, "  Enum Service:   %ls\n", buf);
            len = sizeof(buf);
            if (!RegQueryValueExW(enum_key, L"ClassGUID", NULL, &type, (BYTE *)buf, &len))
                fprintf(stderr, "  Enum ClassGUID: %ls\n", buf);
            RegCloseKey(enum_key);
        }
        else fprintf(stderr, "  failed to re-open Enum\\root\\winebus key\n");

        /* prove DriverEntry ran by inspecting the instantiated DRIVER_OBJECT */
        if (PDRIVER_OBJECT driver = dows_get_driver_object(L"winebus"))
        {
            fprintf(stderr, "  DRIVER_OBJECT %p: DriverName=%ls\n", driver, driver->DriverName.Buffer);
            fprintf(stderr, "  IRP_MJ_PNP dispatch:          %p\n", driver->MajorFunction[IRP_MJ_PNP]);
            fprintf(stderr, "  IRP_MJ_INTERNAL_DEVICE_CONTROL: %p\n", driver->MajorFunction[IRP_MJ_INTERNAL_DEVICE_CONTROL]);
            fprintf(stderr, "  AddDevice:                    %p\n", driver->DriverExtension->AddDevice);
            fprintf(stderr, "  DriverUnload:                 %p\n", driver->DriverUnload);
        }

        /* exercise the PnP teardown path: SURPRISE_REMOVAL + REMOVE_DEVICE
         * down the stack, then DriverUnload and image unload */
        status = dows_unload_driver(L"winebus");
        fprintf(stderr, "dows_unload_driver(winebus): 0x%08x\n", (unsigned) status);
        fflush(stderr);
    }

    _Exit(0);

    // Load this library deferred, things explode if you dont
    HMODULE comctl32 = LoadLibraryA("comctl32.dll");
    if (!comctl32) {
        fputs("failed to load comctl32.dll (list-view controls unavailable)\n", stderr);
        return 1;
    }

    auto initCommonControlsEx = reinterpret_cast<BOOL(WINAPI*)(const INITCOMMONCONTROLSEX*)>(GetProcAddress(comctl32, "InitCommonControlsEx"));
    if (!initCommonControlsEx) {
        fputs("InitCommonControlsEx not found in comctl32.dll\n", stderr);
        return 1;
    }

    INITCOMMONCONTROLSEX controls = { sizeof(controls), ICC_LISTVIEW_CLASSES };
    if (!initCommonControlsEx(&controls)) {
        fputs("InitCommonControlsEx failed\n", stderr);
        return 1;
    }

    std::string path = get_bindir(*argv);
    printf("%s\n", path.c_str());

    HMODULE luna = LoadLibraryA((path + "/libplayground.so").c_str());
    if (!luna)  {
        fputs("failed to load playground\n", stderr);
        return 1;
    }

    auto winMain = reinterpret_cast<WinMainFn>(GetProcAddress(luna, "playground"));
    if (!winMain) {
        fputs("WinMain not found in playground\n", stderr);
        return 1;
    }

    winMain(luna, argc, (char**) argv);
    _Exit(0);
}
