#pragma once

#include <windows.h>
#include <winternl.h>

#ifdef __cplusplus
extern "C" {
#endif

int dows_server_process_create();
struct thread* dows_server_get_thread();

#ifdef __cplusplus
}
#endif
