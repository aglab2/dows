#include "windows.h"

#include "winternl.h"

#ifdef __linux__
#include <asm/prctl.h>
#include <sys/syscall.h>
#endif
#include <stdlib.h>
#include <unistd.h>
#include <wchar.h>

static WCHAR gImagePathNameW[255] = L"";

static RTL_USER_PROCESS_PARAMETERS gProcessParams = {
    .wShowWindow = 1,
    .ImagePathName = {
        .Length = 0,
        .MaximumLength = sizeof(gImagePathNameW),
        .Buffer = (PWCHAR)gImagePathNameW,
    },
};

extern "C" void dows_set_image_name(const char* name)
{
    const size_t capacity = sizeof(gImagePathNameW) / sizeof(WCHAR) - 1;
    size_t len = mbstowcs(gImagePathNameW, name, capacity);
    if (len == (size_t)-1)
        len = 0;

    gImagePathNameW[len] = L'\0';
    gProcessParams.ImagePathName.Length = (USHORT)(len * sizeof(WCHAR));
}

static struct _PEB gPeb = {
    .ProcessParameters = &gProcessParams,
    .OSPlatformId = 2,
    .SessionId = 1,
};

PEB *WINAPI RtlGetCurrentPeb(void)
{
    return &gPeb;
}

thread_local struct _TEB gTeb = {
    .Peb = &gPeb,
    .StaticUnicodeString = {
        .Length = sizeof(gTeb.StaticUnicodeBuffer),
        .MaximumLength = sizeof(gTeb.StaticUnicodeBuffer),
    },
};

#if 0
struct _TEB * WINAPI NtCurrentTeb(void)
{
    return &gTeb;
}
#else
extern void dows_foreach_dll(int what);
extern "C" int* dows_server_get_wait_fds();
struct TebTls
{
public:
    TebTls() = default;
    TebTls(struct _TEB* t) : teb(t) {}
    ~TebTls()
    {
        if (teb)
            dows_foreach_dll(DLL_THREAD_DETACH);

        // this will HUP the other end of the pipe causing inner thread to be automatically destroyed
        close(*dows_server_get_wait_fds());
        close(dows_server_get_wait_fds()[2]);

#ifdef __APPLE__
        // TODO: HACK to cause a crash on TEB access during thread exit. Obviously wrong, but works for now.
        *dows_teb_slot() = NULL;
#endif
    }

    TebTls& operator=(const TebTls&) = delete; 
    TebTls(const TebTls&) = delete;

    operator bool() const { return !!teb; }
    void init(struct _TEB* t) { teb = t; }

private:
    struct _TEB* teb = NULL;
};

static thread_local TebTls gTls;

static int gPid;
extern "C" void dows_pid_register(int pid)
{
    gPid = pid;
}

extern "C" void dows_server_thread_init_with_tid(int tid)
{
    gTls.init(&gTeb);
    gTeb.Tib.Self = &gTeb.Tib;
    gTeb.ClientId.UniqueProcess = (HANDLE) gPid;
    gTeb.ClientId.UniqueThread = (HANDLE) tid;
    gTeb.StaticUnicodeString.Buffer = gTeb.StaticUnicodeBuffer;
#ifdef __linux__
    syscall(SYS_arch_prctl, ARCH_SET_GS, &gTeb);
#elif defined(__APPLE__)
    *dows_teb_slot() = &gTeb;
#else
#error "Need to support TEB on this platform"
#endif

    dows_foreach_dll(DLL_THREAD_ATTACH);
}

extern "C" struct thread* dows_server_get_thread();
extern "C" int dows_server_get_thread_id(struct thread* thread);
extern "C" void dows_thread_init()
{
    if (gTls)
        return;

    struct thread* thr = dows_server_get_thread();
    int tid = dows_server_get_thread_id(thr);
    dows_server_thread_init_with_tid(tid);
}

#endif
