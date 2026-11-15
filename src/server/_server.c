#include <windows.h>
#include <winternl.h>

#include <stdlib.h>

#include <pthread.h>

#include "process.h"
#include "wine/server.h"
#include "request_handlers.h"

static struct process g_process = (struct process){};

struct thread *current = NULL;  /* thread handling the current request */
unsigned int global_error = 0;  /* global error code for when no thread is current */
timeout_t server_start_time = 0;  /* server startup time */
char *server_dir = NULL;   /* server directory */
int server_dir_fd = -1;    /* file descriptor for the server dir */
int config_dir_fd = -1;    /* file descriptor for the config dir */

_Thread_local struct thread* g_thread = NULL;
static pthread_mutex_t g_mutex = PTHREAD_MUTEX_INITIALIZER;

unsigned int CDECL wine_server_call( void* req_ptr )
{
    pthread_mutex_lock(&g_mutex);

    if (!g_thread)
    {
        g_thread = create_thread( -1, &g_process, NULL );
    }

    current = g_thread;

    struct __server_request_info *reqv = req_ptr;
    enum request req = reqv->u.req.request_header.req;
    req_handlers[req]( &reqv->u.req, &reqv->u.reply );

    pthread_mutex_unlock(&g_mutex);

    return 0;
}

NTSTATUS CDECL wine_server_handle_to_fd( HANDLE handle, unsigned int access, int *unix_fd, unsigned int *options )
{
    abort();
}

void CDECL wine_server_send_fd( int fd )
{
    abort();
}

void free_map_addr( client_ptr_t base, mem_size_t size )
{
    abort();
}

void enum_processes( int (*cb)(struct process*, void*), void *user )
{
    abort();
}

const struct sid world_sid = { SID_REVISION, 1, SECURITY_WORLD_SID_AUTHORITY, { SECURITY_WORLD_RID } };
const struct sid local_system_sid = { SID_REVISION, 1, SECURITY_NT_AUTHORITY, { SECURITY_LOCAL_SYSTEM_RID } };

void write_reply( struct thread *thread )
{
    abort();
}

const void *get_req_data_after_objattr( const struct object_attributes *attr, data_size_t *len )
{
    abort();
}

void fatal_protocol_error( struct thread *thread, const char *err, ...)
{
    abort();
}

#define TICKS_PER_SEC 10000000
timeout_t monotonic_counter(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_BOOTTIME, &ts);
    return (timeout_t)ts.tv_sec * TICKS_PER_SEC + ts.tv_nsec / 100;
}

const struct object_attributes *get_req_object_attributes( const struct security_descriptor **sd,
                                                           struct unicode_str *name,
                                                           struct object **root )
{
    abort();
}

int send_client_fd( struct process *process, int fd, obj_handle_t handle )
{
    if (handle != SERVER_PROTOCOL_VERSION)
        abort();

    return 0;
}

int receive_fd( struct process *process )
{
    abort();
}

void *set_reply_data_size( data_size_t size )
{
    abort();
}

void read_request( struct thread *thread )
{
    abort();
}
