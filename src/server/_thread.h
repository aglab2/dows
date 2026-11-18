#pragma once

#include <windows.h>
#include <winternl.h>

#ifdef __cplusplus
extern "C" {
#endif

struct thread* dows_server_get_thread();

#ifdef __cplusplus
}
#endif
