#include <windows.h>
#include <winternl.h>

#include "ntstatus.h"

#include <pthread.h>
#include <stdlib.h>

#include <future>

extern "C" NTSTATUS create_server_thread( HANDLE *handle, int* request_pipe, DWORD* ptid,
                                          ACCESS_MASK access, OBJECT_ATTRIBUTES *attr,
                                          ULONG flags, BOOL is_system );
extern "C" void dows_server_donate_thread(DWORD tid, int* pipe);

struct Context
{
    LPTHREAD_START_ROUTINE start;
    LPVOID param;
    int pipe[2];
    DWORD tid;
    std::promise<void> promise;
};

static void* thr_fn(void* _ctx)
{
    struct Context* ctx = (struct Context*) _ctx;
    LPTHREAD_START_ROUTINE start = ctx->start;
    LPVOID param = ctx->param;

    dows_server_donate_thread(ctx->tid, ctx->pipe);

    ctx->promise.set_value();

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
    OBJECT_ATTRIBUTES attr;

    InitializeObjectAttributes( &attr, NULL, 0, NULL, sa ? sa->lpSecurityDescriptor : NULL );
    if (sa && sa->bInheritHandle) attr.Attributes |= OBJ_INHERIT;

    HANDLE hndl; int pipe[2]; DWORD tid;
    create_server_thread(&hndl, pipe, &tid, THREAD_ALL_ACCESS, &attr, 0 /*THREAD_CREATE_FLAGS_CREATE_SUSPENDED*/, FALSE);

    struct Context ctx;
    ctx.start = start;
    ctx.param = param;
    ctx.pipe[0] = pipe[0];
    ctx.pipe[1] = pipe[1];
    ctx.tid = tid;

    pthread_t thrx;
    pthread_create(&thrx, NULL, thr_fn, &ctx);
    pthread_detach(thrx);

    ctx.promise.get_future().get();
    return hndl;
}
