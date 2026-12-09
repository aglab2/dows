#include "windows.h"

#include "winternl.h"

#include <asm/prctl.h>
#include <sys/syscall.h>
#include <unistd.h>

static const WCHAR gImagePathNameW[255] = L"stub";

static RTL_USER_PROCESS_PARAMETERS gProcessParams = {
    .wShowWindow = 1,
    .ImagePathName = {
        .Length = 4,
        .MaximumLength = sizeof(gImagePathNameW),
        .Buffer = (PWCHAR)gImagePathNameW,
    },
};

static struct _PEB gPeb = {
    .ProcessParameters = &gProcessParams,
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
    }

    TebTls& operator=(const TebTls&) = delete; 
    TebTls(const TebTls&) = delete;

    operator bool() const { return !!teb; }
    void init(struct _TEB* t) { teb = t; }

private:
    struct _TEB* teb = NULL;
    int tid = 0;
};

static thread_local TebTls gTls;

extern "C" void dows_thread_init()
{
    if (gTls)
        return;

    gTls.init(&gTeb);
    gTeb.Tib.Self = &gTeb.Tib;
    gTeb.StaticUnicodeString.Buffer = gTeb.StaticUnicodeBuffer;
    syscall(SYS_arch_prctl, ARCH_SET_GS, &gTeb);

    dows_foreach_dll(DLL_THREAD_ATTACH);
}
#endif
