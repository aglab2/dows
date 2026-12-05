#include <windows.h>
#include <winternl.h>

#include "wine/server.h"
#include "ntstatus.h"
#include "unix_private.h"

#include <fcntl.h>
#include <unistd.h>

/***********************************************************************
 *           server_pipe
 *
 * Create a pipe for communicating with the server.
 */
static int server_pipe( int fd[2] )
{
    int ret;
#ifdef HAVE_PIPE2
    static BOOL have_pipe2 = TRUE;

    if (have_pipe2)
    {
        if (!(ret = pipe2( fd, O_CLOEXEC ))) return ret;
        if (errno == ENOSYS || errno == EINVAL) have_pipe2 = FALSE;  /* don't try again */
    }
#endif
    if (!(ret = pipe( fd )))
    {
        fcntl( fd[0], F_SETFD, FD_CLOEXEC );
        fcntl( fd[1], F_SETFD, FD_CLOEXEC );
    }
    return ret;
}

/***********************************************************************
 *           create_server_thread
 */
NTSTATUS create_server_thread( HANDLE *handle, int* request_pipe, DWORD* ptid,
                               ACCESS_MASK access, OBJECT_ATTRIBUTES *attr,
                               ULONG flags, BOOL is_system )
{
    data_size_t len;
    struct object_attributes *objattr = NULL;
    // struct thread_data *data;
    DWORD tid = 0;
    NTSTATUS status;

    if ((status = alloc_object_attributes( attr, &objattr, &len ))) return status;

    if (server_pipe( request_pipe ) == -1)
    {
        free( objattr );
        return STATUS_TOO_MANY_OPENED_FILES;
    }
    wine_server_send_fd( request_pipe[0] );

    SERVER_START_REQ( new_thread )
    {
        req->process    = wine_server_obj_handle( NtCurrentProcess() );
        req->access     = access;
        req->flags      = flags;
        req->is_system  = !!is_system;
        req->request_fd = request_pipe[0];
        wine_server_add_data( req, objattr, len );
        if (!(status = wine_server_call( req )))
        {
            *handle = wine_server_ptr_handle( reply->handle );
            tid = reply->tid;
        }
        // close( request_pipe[0] );
    }
    SERVER_END_REQ;

    *ptid = tid;

    free( objattr );
    if (status)
    {
        // close( request_pipe[1] );
        return status;
    }

#if 0
    if (!(data = virtual_alloc_thread_data()))
    {
        NtClose( *handle );
        close( request_pipe[1] );
        return STATUS_NO_MEMORY;
    }

    data->request_fd = request_pipe[1];
    data->tid        = tid;
    data->start      = start;
    data->param      = param;

    *data_ret = data;
#endif

    return STATUS_SUCCESS;
}
