#include "windows.h"
#include <winternl.h>
#include "ntstatus.h"
#include "ntuser.h"

static BOOL user_procs_init_done;
static struct ntuser_client_procs_table user_procs;

#if 0
static const struct ntuser_client_procs_table user_funcs =
{
#define USER_FUNC(name,proc) .A[proc] = { Ntdll##name##_A }, .W[proc] = { Ntdll##name##_W },
    ALL_NTUSER_CLIENT_PROCS
#undef USER_FUNC
};
#endif

NTSTATUS WINAPI RtlInitializeNtUserPfn(const void *client_procsA, ULONG procsA_size,
                                        const void *client_procsW, ULONG procsW_size,
                                        const void *client_workers, ULONG workers_size)
{
    if (user_procs_init_done) return STATUS_INVALID_PARAMETER;
    memcpy( user_procs.A, client_procsA, procsA_size );
    memcpy( user_procs.W, client_procsW, procsW_size );
    memcpy( user_procs.workers, client_workers, workers_size );
    user_procs_init_done = TRUE;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlRetrieveNtUserPfn(const void **client_procsA,
                                      const void **client_procsW,
                                      const void **client_workers)
{
    if (!user_procs_init_done) return STATUS_INVALID_PARAMETER;
    *client_procsA  = user_procs.A;
    *client_procsW  = user_procs.W;
    *client_workers = user_procs.workers;
    return STATUS_SUCCESS;
}
