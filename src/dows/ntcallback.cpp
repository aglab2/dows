#include <windows.h>

#include <winternl.h>

#include <stdlib.h>

#include <vector>
#include <stdint.h>

#define NtUserCallCount 256

typedef NTSTATUS (WINAPI *KERNEL_CALLBACK_PROC)(void *args, ULONG size);

thread_local std::vector<uint8_t> callback_result_buffer;
thread_local NTSTATUS callback_result_status;

extern "C" NTSTATUS WINAPI KeUserModeCallback(ULONG FunctionIndex, const void *args, ULONG len, void **ret_ptr, ULONG *ret_len)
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
        *ret_ptr = callback_result_buffer.data();
        *ret_len = callback_result_buffer.size();
    }
    return callback_result_status;
}

NTSTATUS WINAPI NtCallbackReturn(PVOID RecoveryContext, ULONG RecoveryContextSize, NTSTATUS Status)
{
    callback_result_buffer.assign((uint8_t*) RecoveryContext, (uint8_t*) RecoveryContext + RecoveryContextSize);
    callback_result_status = Status;
    return 0;
}
