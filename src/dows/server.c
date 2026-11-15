#include <windows.h>
#include <winternl.h>

#include <stdlib.h>

#include "wine/server.h"

unsigned int CDECL wine_server_call( void* req_ptr )
{
    struct __server_request_info *req = req_ptr;

    switch (req->u.req.request_header.req)
    {
    case REQ_get_process_winstation:
    {
        return -1;
    }
    default:
    {
        abort();
    }
    }
}

NTSTATUS CDECL wine_server_handle_to_fd( HANDLE handle, unsigned int access, int *unix_fd, unsigned int *options )
{
    abort();
}

void CDECL wine_server_send_fd( int fd )
{
    abort();
}
