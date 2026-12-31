#include <windows.h>
#include <commctrl.h>
#include <dows.h>

#include <objbase.h>
#include <wincodec.h>

#include "dinput.h"
#include "xinput.h"
#include "wine/exception.h"
#include "GitHubUpdater.h"
#include <thread>

#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>
#ifdef __APPLE__
#include <limits.h>
#include <mach-o/dyld.h>
#endif
#include <wctype.h>

#include <clocale>
#include <string>
#include <utility>
#include <vector>

#ifdef __APPLE__
#define DLL_SUFFIX ".dylib"
#else
#define DLL_SUFFIX ".so"
#endif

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
    char *path = (char *) malloc( path_size );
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

/* Convert a narrow (UTF-8) string to the native wide (UTF-32) string */
static std::wstring widen( const char *str )
{
    static bool locale_set = false;
    if (!locale_set) { locale_set = true; std::setlocale( LC_ALL, "" ); }

    size_t len = mbstowcs( NULL, str, 0 );
    if (len == (size_t) -1) return std::wstring();
    std::wstring out( len, L'\0' );
    mbstowcs( out.data(), str, len + 1 );
    return out;
}

static std::wstring lower( const std::wstring &str )
{
    std::wstring out( str.size(), L'\0' );
    for (size_t i = 0; i < str.size(); i++) out[i] = towlower( str[i] );
    return out;
}

static bool icontains( const WCHAR *haystack, const std::wstring &needle )
{
    if (needle.empty()) return false;
    std::wstring hay = lower( haystack );
    return hay.find( lower( needle ) ) != std::wstring::npos;
}

/* Open a device, acquire it and log input events until the device is gone */
static void poll_device( IDirectInput8W *dinput, const DIDEVICEINSTANCEW &target )
{
    IDirectInputDevice8W *device = NULL;
    HRESULT hr = IDirectInput8_CreateDevice( dinput, target.guidInstance, &device, NULL );
    printf("CreateDevice('%ls'): hr=0x%08lx\n", target.tszInstanceName, (unsigned long) hr);
    if (FAILED(hr)) return;

    /* enumerate the device objects and build a data format that covers all of them,
     * keeping an offset -> name map so events can be logged readably */
    typedef std::pair<std::vector<DIOBJECTDATAFORMAT>,
                      std::vector<std::pair<DWORD, std::wstring>>> object_list;
    object_list state;

    auto enum_objects_callback = [](const DIDEVICEOBJECTINSTANCEW *instance, void *ref) -> BOOL
    {
        object_list *state = (object_list *) ref;
        if (instance->dwType & DIDFT_NODATA) return DIENUM_CONTINUE;
        DIOBJECTDATAFORMAT odf = {};
        odf.dwOfs = state->first.size() * sizeof(LONG);
        odf.dwType = instance->dwType;
        state->first.push_back( odf );
        state->second.push_back( { odf.dwOfs, instance->tszName } );
        return DIENUM_CONTINUE;
    };

    hr = IDirectInputDevice8_EnumObjects( device, enum_objects_callback, &state, DIDFT_ALL );
    printf("EnumObjects: hr=0x%08lx, %zu object(s)\n", (unsigned long) hr, state.first.size());
    for (const auto &odf : state.first)
    {
        const std::wstring *name = nullptr;
        for (const auto &entry : state.second)
            if (entry.first == odf.dwOfs) name = &entry.second;
        printf("  object ofs=%lu type=%#lx name=%ls\n",
               (unsigned long) odf.dwOfs, (unsigned long) odf.dwType, name ? name->c_str() : L"?");
    }
    if (!state.first.empty())
    {
        DIDATAFORMAT format = {};
        format.dwSize = sizeof(format);
        format.dwObjSize = sizeof(DIOBJECTDATAFORMAT);
        format.dwFlags = DIDF_ABSAXIS;
        format.dwDataSize = state.first.size() * sizeof(LONG);
        format.dwNumObjs = state.first.size();
        format.rgodf = state.first.data();
        hr = IDirectInputDevice8_SetDataFormat( device, &format );
        printf("SetDataFormat: hr=0x%08lx\n", (unsigned long) hr);
    }

    /* enable the buffered event queue (must be done before acquiring) */
    DIPROPDWORD buffer_prop = {};
    buffer_prop.diph.dwSize = sizeof(buffer_prop);
    buffer_prop.diph.dwHeaderSize = sizeof(buffer_prop.diph);
    buffer_prop.diph.dwHow = DIPH_DEVICE;
    buffer_prop.diph.dwObj = 0;
    buffer_prop.dwData = 128;
    hr = IDirectInputDevice8_SetProperty( device, DIPROP_BUFFERSIZE, &buffer_prop.diph );
    printf("SetProperty(BUFFERSIZE): hr=0x%08lx\n", (unsigned long) hr);

    hr = IDirectInputDevice8_SetCooperativeLevel( device, NULL, DISCL_NONEXCLUSIVE | DISCL_BACKGROUND );
    printf("SetCooperativeLevel: hr=0x%08lx\n", (unsigned long) hr);
    if (FAILED(hr)) { IDirectInputDevice8_Release( device ); return; }

    hr = IDirectInputDevice8_Acquire( device );
    printf("Acquire: hr=0x%08lx\n", (unsigned long) hr);
    if (FAILED(hr) && hr != DIERR_INPUTLOST) { IDirectInputDevice8_Release( device ); return; }

    printf("polling inputs (Ctrl-C to stop)\n");
    fflush(stdout);

    std::vector<DIDEVICEOBJECTDATA> events( 128 );
    while (1)
    {
        DWORD count = events.size();
        hr = IDirectInputDevice8_GetDeviceData( device, sizeof(DIDEVICEOBJECTDATA), events.data(),
                                                &count, 0 );
        if (hr == DIERR_INPUTLOST)
        {
            printf("input lost, trying to reacquire\n");
            Sleep(1000);
            fflush(stdout);
            if (FAILED(hr = IDirectInputDevice8_Acquire( device ))) break;
            continue;
        }
        if (FAILED(hr))
        {
            printf("GetDeviceData failed: hr=0x%08lx\n", (unsigned long) hr);
            break;
        }

        for (DWORD i = 0; i < count; i++)
        {
            const DIDEVICEOBJECTDATA &event = events[i];
            const std::wstring *name = nullptr;
            for (const auto &entry : state.second)
                if (entry.first == event.dwOfs) name = &entry.second;
            printf("input: ofs=%lu value=%ld (0x%08x) time=%lu seq=%lu name=%ls\n",
                   (unsigned long) event.dwOfs, (long) event.dwData,
                   (unsigned) event.dwData, (unsigned long) event.dwTimeStamp,
                   (unsigned long) event.dwSequence, name ? name->c_str() : L"?");
        }
        if (count)
        {
            printf("\n");
            fflush(stdout);
        }
        Sleep( 1000 );
    }

    IDirectInputDevice8_Unacquire( device );
    IDirectInputDevice8_Release( device );
}

/* Poll the xinput gamepad slots and log connections/disconnections and state
 * changes. The xinput library runs its own enumeration/update thread (started
 * lazily on the first XInput*() call), so all we do here is poll the slots
 * and report what changed. */
static void poll_xinput()
{
    XINPUT_STATE prev[XUSER_MAX_COUNT] = {};
    bool connected[XUSER_MAX_COUNT] = {};

    static const struct { WORD mask; const char *name; } button_names[] = {
        { XINPUT_GAMEPAD_DPAD_UP,    "DPadUp"    },
        { XINPUT_GAMEPAD_DPAD_DOWN,  "DPadDown"  },
        { XINPUT_GAMEPAD_DPAD_LEFT,  "DPadLeft"  },
        { XINPUT_GAMEPAD_DPAD_RIGHT, "DPadRight" },
        { XINPUT_GAMEPAD_START,      "Start"     },
        { XINPUT_GAMEPAD_BACK,       "Back"      },
        { XINPUT_GAMEPAD_LEFT_THUMB, "LThumb"    },
        { XINPUT_GAMEPAD_RIGHT_THUMB,"RThumb"    },
        { XINPUT_GAMEPAD_LEFT_SHOULDER,   "LB"   },
        { XINPUT_GAMEPAD_RIGHT_SHOULDER,  "RB"   },
        { XINPUT_GAMEPAD_A,          "A"         },
        { XINPUT_GAMEPAD_B,          "B"         },
        { XINPUT_GAMEPAD_X,          "X"         },
        { XINPUT_GAMEPAD_Y,          "Y"         },
    };

    for (int loops = 0; loops < 1000; loops++)
    {
        for (DWORD i = 0; i < XUSER_MAX_COUNT; i++)
        {
            if (connected[i])
            {
                XINPUT_STATE state;

                if (XInputGetStateEx( i, &state ) != ERROR_SUCCESS)
                {
                    printf("xinput %lu: disconnected\n", (unsigned long) i);
                    connected[i] = false;
                    continue;
                }
                if (!memcmp( &state, &prev[i], sizeof(state) )) continue;

                {
                    WORD released = (WORD)(prev[i].Gamepad.wButtons & ~state.Gamepad.wButtons);
                    WORD pressed = (WORD)(state.Gamepad.wButtons & ~prev[i].Gamepad.wButtons);

                    for (const auto &button : button_names)
                    {
                        if (pressed & button.mask) printf("xinput %lu: %s pressed\n", (unsigned long) i, button.name);
                        if (released & button.mask) printf("xinput %lu: %s released\n", (unsigned long) i, button.name);
                    }
                }

                if (state.Gamepad.bLeftTrigger != prev[i].Gamepad.bLeftTrigger ||
                    state.Gamepad.bRightTrigger != prev[i].Gamepad.bRightTrigger ||
                    state.Gamepad.sThumbLX != prev[i].Gamepad.sThumbLX ||
                    state.Gamepad.sThumbLY != prev[i].Gamepad.sThumbLY ||
                    state.Gamepad.sThumbRX != prev[i].Gamepad.sThumbRX ||
                    state.Gamepad.sThumbRY != prev[i].Gamepad.sThumbRY)
                {
                    printf("xinput %lu: LT=%u RT=%u LX=%d LY=%d RX=%d RY=%d\n",
                           (unsigned long) i,
                           state.Gamepad.bLeftTrigger, state.Gamepad.bRightTrigger,
                           state.Gamepad.sThumbLX, state.Gamepad.sThumbLY,
                           state.Gamepad.sThumbRX, state.Gamepad.sThumbRY);
                }

                prev[i] = state;
                continue;
            }

            {
                XINPUT_CAPABILITIES caps;

                if (XInputGetCapabilities( i, 0, &caps ) != ERROR_SUCCESS) continue;

                printf("xinput %lu: connected, buttons=%04x triggers=%u/%u vib=%u/%u\n",
                       (unsigned long) i,
                       caps.Gamepad.wButtons, caps.Gamepad.bLeftTrigger, caps.Gamepad.bRightTrigger,
                       caps.Vibration.wLeftMotorSpeed, caps.Vibration.wRightMotorSpeed);

                connected[i] = true;
                memset( &prev[i], 0, sizeof(prev[i]) );
                /* prime the previous state so only real changes are logged */
                XInputGetStateEx( i, &prev[i] );
            }
        }

        Sleep( 10 );
    }
}

static void poll_dinput(int argc, const char** argv)
{
    /* check SDL device discovery: enumerate game controllers via DirectInput.
        * The chain under test is bus_sdl.c (SDL3) -> winebus child devices ->
        * winehid -> dinput joystick enumeration. */
    {
        Sleep(2000);  /* let the SDL bus thread create its child devices */

        int count = 0;
        IDirectInput8W *dinput = NULL;
        HRESULT hr = DirectInput8Create( (HMODULE) &__ImageBase, DIRECTINPUT_VERSION,
                                            IID_IDirectInput8W, (void **)&dinput, NULL );
        printf("DirectInput8Create: hr=0x%08lx\n", (unsigned long) hr);
        if (SUCCEEDED(hr))
        {
            std::vector<DIDEVICEINSTANCEW> instances;

            auto enum_callback = [](const DIDEVICEINSTANCEW *instance, void *ref) -> BOOL
            {
                std::vector<DIDEVICEINSTANCEW> *instances = (std::vector<DIDEVICEINSTANCEW> *) ref;
                printf("dinput device %zu: instance='%ls' product='%ls' type=%#lx\n",
                        instances->size(), instance->tszInstanceName, instance->tszProductName,
                        (unsigned long) instance->dwDevType);
                instances->push_back( *instance );
                return DIENUM_CONTINUE;
            };

            hr = IDirectInput8_EnumDevices( dinput, DI8DEVCLASS_GAMECTRL, enum_callback, &instances,
                                            DIEDFL_ATTACHEDONLY );
            printf("EnumDevices(GAMECTRL): hr=0x%08lx, %zu controller(s) found\n",
                    (unsigned long) hr, instances.size());
            fflush(stdout);

            /* open the requested device (argv[1]: case-insensitive substring of the
                * instance or product name) and log its inputs; fall back to the
                * first device if no name is given */
            const DIDEVICEINSTANCEW *target = instances.empty() ? nullptr : &instances.front();
            if (argc > 1 && target)
            {
                std::wstring want = widen( "GameCube" );
                if (want.empty())
                    printf("warning: could not convert '%s' to wide string\n", "GameCube");
                else
                {
                    for (size_t i = 0; i < instances.size(); i++)
                    {
                        if (icontains( instances[i].tszInstanceName, want ) ||
                            icontains( instances[i].tszProductName, want ))
                        {
                            target = &instances[i];
                            break;
                        }
                    }
                    if (!icontains( target->tszInstanceName, want ) &&
                        !icontains( target->tszProductName, want ))
                        printf("warning: no device matched '%s'\n", "GameCube");
                }
            }
            if (target)
            {
                GUID guid = target->guidInstance;
                LPWSTR guid_str = (LPWSTR) malloc( 64 * sizeof(WCHAR) );
                StringFromGUID2( guid, guid_str, 64 );
                printf("opening device '%ls' (%ls)\n", target->tszInstanceName, guid_str);
                free( guid_str );
                poll_device( dinput, *target );
            }

            IDirectInput8_Release( dinput );
        }
    }

    _Exit(0);
}

static volatile int* test = (volatile int*) 0x1234;

static int test_wic(void)
{
    HMODULE wic = LoadLibraryA("windowscodecs.dll");
    if (!wic) {
        fputs("failed to load windowscodecs.dll\n", stderr);
        return 1;
    }

    /* Classes are registered when the dll is loaded, no DllRegisterServer here. */
    HRESULT hr;

    hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    printf("CoInitializeEx: 0x%08lx\n", (unsigned long) hr);
    if (FAILED(hr))
        return 1;

    IWICImagingFactory* factory = nullptr;
    hr = CoCreateInstance(
        CLSID_WICImagingFactory,
        nullptr,
        CLSCTX_INPROC_SERVER,
        IID_IWICImagingFactory,
        reinterpret_cast<LPVOID*>(&factory)
    );
    printf("CoCreateInstance(CLSID_WICImagingFactory): 0x%08lx, factory=%p\n", (unsigned long) hr, (void*) factory);
    if (FAILED(hr))
        return 1;

    IWICBitmap* bitmap = nullptr;
    hr = factory->CreateBitmap(4, 4, GUID_WICPixelFormat32bppBGRA, WICBitmapCacheOnDemand, &bitmap);
    printf("CreateBitmap: 0x%08lx\n", (unsigned long) hr);
    if (SUCCEEDED(hr))
        bitmap->Release();

    factory->Release();
    CoUninitialize();
    return SUCCEEDED(hr) ? 0 : 1;
}

static int app_main(int argc, char** argv) {
    // test_wic();

    // CheckUpdatesGitHub();
    // Sleep(10000);

    // return 0;

    // __TRY
    // {
    //     // *test = 1234;
    // }
    // __EXCEPT_ALL
    // {
    //     printf("!\n");
    // }
    // __ENDTRY

    // poll_xinput();
    // poll_dinput(argc, argv);
    // return 0;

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

    HMODULE luna = LoadLibraryA((path + "/libplayground" DLL_SUFFIX).c_str());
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
    return 0;
}

int main(int argc, char** argv) {
    return dows_run_main((HMODULE) &__ImageBase, app_main, argc, argv);
}
