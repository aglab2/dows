#include <windows.h>

#include <winternl.h>
#include <ntuser.h>

#include <stdlib.h>

typedef NTSTATUS (WINAPI *KERNEL_CALLBACK_PROC)(void *args, ULONG size);

_Thread_local char callback_result_buffer[1024];
_Thread_local ULONG callback_result_len;
_Thread_local NTSTATUS callback_result_status;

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

    callback_result_status = STATUS_PENDING;

    NTSTATUS status = func((void *)args, len);

    if (callback_result_status == STATUS_PENDING) {
        callback_result_status = status;
    }

    if (ret_ptr) {
        *ret_ptr = callback_result_buffer;
        *ret_len = callback_result_len;
    }
    return callback_result_status;
}

NTSTATUS WINAPI NtCallbackReturn(PVOID RecoveryContext, ULONG RecoveryContextSize, NTSTATUS Status)
{
    if (RecoveryContextSize > sizeof(callback_result_buffer))
        abort();

    memcpy(callback_result_buffer, RecoveryContext, RecoveryContextSize);
    callback_result_len = RecoveryContextSize;
    callback_result_status = Status;
    return 0;
}
