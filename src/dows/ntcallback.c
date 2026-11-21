#include <windows.h>

#include <winternl.h>
#include <ntuser.h>

#include <stdlib.h>

typedef NTSTATUS (WINAPI *KERNEL_CALLBACK_PROC)(void *args, ULONG size);

static void *callback_result_data;
static ULONG callback_result_len;
static NTSTATUS callback_result_status;

NTSTATUS WINAPI KeUserModeCallback(ULONG FunctionIndex, const void *args, ULONG len, void **ret_ptr, ULONG *ret_len)
{
    KERNEL_CALLBACK_PROC func;

    if (FunctionIndex >= NtUserCallCount) {
        abort();
    }

    func = NtCurrentTeb()->Peb->KernelCallbackTable[FunctionIndex];
    if (!func) {
        abort();
    }

    callback_result_data = NULL;
    callback_result_len = 0;
    callback_result_status = STATUS_PENDING;

    NTSTATUS status = func((void *)args, len);

    if (callback_result_status == STATUS_PENDING) {
        abort();
    } else {
        callback_result_status = status;
    }

    if (callback_result_data && ret_ptr) {
        memcpy(*ret_ptr, callback_result_data, callback_result_len);
        *ret_len = callback_result_len;
    }
    return callback_result_status;
}

NTSTATUS WINAPI NtCallbackReturn(PVOID RecoveryContext, ULONG RecoveryContextSize, NTSTATUS Status)
{
    callback_result_data = RecoveryContext;
    callback_result_len = RecoveryContextSize;
    callback_result_status = Status;
    return 0;
}
