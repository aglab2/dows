#include <windows.h>
#include <winternl.h>

#include "ntstatus.h"

#include <pthread.h>
#include <stdlib.h>

#include <future>

extern "C" struct thread* dows_server_get_thread();
extern "C" int dows_server_get_thread_id(struct thread*);

struct Context
{
    LPTHREAD_START_ROUTINE start;
    LPVOID param;
    std::promise<struct thread*> promise;
};

static void* thr_fn(void* _ctx)
{
    struct Context* ctx = (struct Context*) _ctx;
    LPTHREAD_START_ROUTINE start = ctx->start;
    LPVOID param = ctx->param;

    ctx->promise.set_value(dows_server_get_thread());

    return (void*) start(param);
}

/***********************************************************************
 *           CreateThread   (kernelbase.@)
 */
HANDLE WINAPI DECLSPEC_HOTPATCH CreateThread( SECURITY_ATTRIBUTES *sa, SIZE_T stack,
                                              LPTHREAD_START_ROUTINE start, LPVOID param,
                                              DWORD flags, LPDWORD _id )
{
    if (sa) abort();
    if (stack) abort();
    if (flags) abort();
    (void) _id;

    struct Context ctx;
    ctx.start = start;
    ctx.param = param;

    pthread_t thrx;
    pthread_create(&thrx, NULL, thr_fn, &ctx);

    struct thread* thr = ctx.promise.get_future().get();
    HANDLE hndl;

    CLIENT_ID id;
    id.UniqueThread = ULongToHandle(dows_server_get_thread_id(thr));
    NtOpenThread(&hndl, THREAD_ALL_ACCESS, NULL, &id);

    return hndl;
}
