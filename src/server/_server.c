#include <windows.h>
#include <winternl.h>

#include <stdlib.h>
#include <string.h>

#include <pthread.h>

#include "process.h"
#include "wine/server.h"
#include "request_handlers.h"

#define TICKS_PER_SEC 10000000

timeout_t master_socket_timeout = 3 * -TICKS_PER_SEC;  /* master socket timeout, default is 3 seconds */

static struct process* g_process = NULL;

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

    if (!g_process)
    {
        g_process = create_process( -1, NULL, 0, NULL, NULL, NULL, 0, NULL );
    }

    if (!g_thread)
    {
        g_thread = create_thread( -1, g_process, NULL );
    }

    current = g_thread;

    struct __server_request_info *reqv = req_ptr;
    enum request req = reqv->u.req.request_header.req;

    /* Reconstruct buffer if multiple data segments */
    void *combined_data = NULL;
    int combined_data_alloc = 0;
    data_size_t total_data_size = 0;
    if (reqv->data_count == 1)
    {
        combined_data = (void *)reqv->data[0].ptr;
        total_data_size = reqv->data[0].size;
    }
    else
    {
        for (unsigned int i = 0; i < reqv->data_count; ++i)
        {
            total_data_size += reqv->data[i].size;
        }
        if (total_data_size)
        {
            combined_data = malloc(total_data_size);
            combined_data_alloc = 1;
            data_size_t offset = 0;
            for (unsigned int i = 0; i < reqv->data_count; ++i)
            {
                memcpy(combined_data + offset, reqv->data[i].ptr, reqv->data[i].size);
                offset += reqv->data[i].size;
            }
        }
    }

    /* Initialize thread state for request handler access */
    current->req = reqv->u.req;
    current->req_data = combined_data;
    current->reply_data = reqv->reply_data;
    current->reply_size = reqv->u.req.request_header.reply_size;

    req_handlers[req]( &current->req, &reqv->u.reply );

    current->req_data = NULL;
    if (combined_data_alloc)
        free(combined_data);

    current->reply_data = NULL;

    pthread_mutex_unlock(&g_mutex);

    return 0;
}

void *set_reply_data_size( data_size_t size )
{
    if (current->reply_size >= size) {
        return current->reply_data;
    } else {
        return NULL;
    }
    abort();
}

NTSTATUS CDECL wine_server_handle_to_fd( HANDLE handle, unsigned int access, int *unix_fd, unsigned int *options )
{
    abort();
}

void CDECL wine_server_send_fd( int fd )
{
    abort();
}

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

void fatal_error( const char *err, ... )
{
    abort();
}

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

void read_request( struct thread *thread )
{
    abort();
}

extern void set_current_time();
extern void init_memory();
extern void dows_init_directories();
void dows_server_init()
{
    set_current_time();
    // init_signals();
    init_memory();
    dows_init_directories();
    init_threading();
    init_registry();
}
