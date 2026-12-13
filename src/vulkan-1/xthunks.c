#include <winternl.h>

typedef NTSTATUS (*unixlib_entry_t)(void *);
extern const unixlib_entry_t __wine_unix_call_funcs[];
#define UNIX_CALL(code,args) __wine_unix_call_funcs[unix_##code](args)

#include "vulkan_thunks.c"
#include "loader_thunks.c"
