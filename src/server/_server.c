#include <windows.h>
#include <winternl.h>

#include <stdlib.h>
#include <string.h>

#include <pthread.h>
#include <unistd.h>

#include "_thread.h"
#include "handle.h"
#include "ntstatus.h"
#include "process.h"
#include "thread.h"
#include "security.h"
#include "wine/server.h"
#include "request_handlers.h"

#define TICKS_PER_SEC 10000000

timeout_t master_socket_timeout = 3 * -TICKS_PER_SEC;  /* master socket timeout, default is 3 seconds */

struct thread *current = NULL;  /* thread handling the current request */
unsigned int global_error = 0;  /* global error code for when no thread is current */
timeout_t server_start_time = 0;  /* server startup time */
char *server_dir = NULL;   /* server directory */
int server_dir_fd = -1;    /* file descriptor for the server dir */
int config_dir_fd = -1;    /* file descriptor for the config dir */

static pthread_mutex_t g_mutex = PTHREAD_MUTEX_INITIALIZER;

void dows_server_lock()
{
    pthread_mutex_lock(&g_mutex);
}

void dows_server_unlock()
{
    pthread_mutex_unlock(&g_mutex);
}

unsigned int CDECL wine_server_call( void* req_ptr )
{
    // dows_server_get_thread may take dows server lock itself
    struct thread* thr = dows_server_get_thread();

    dows_server_lock();

    current = thr;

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
    current->reply_data = NULL;
    current->reply_size = 0;

    set_error(0);
    req_handlers[req]( &current->req, &reqv->u.reply );

    reqv->u.reply.reply_header.error = current->error;
    reqv->u.reply.reply_header.reply_size = current->reply_size;

    current->req_data = NULL;
    if (combined_data_alloc)
        free(combined_data);

    if (current->reply_data)
    {
        memcpy(reqv->reply_data, current->reply_data, current->reply_size);
        free(current->reply_data);
        current->reply_data = NULL;
    }

    dows_server_unlock();

    return reqv->u.reply.reply_header.error;
}

void *set_reply_data_size( data_size_t size )
{
    assert( size <= get_reply_max_size() );
    if (size && !(current->reply_data = mem_alloc( size ))) size = 0;
    current->reply_size = size;
    return current->reply_data;
}

/***********************************************************************
 *           wine_server_fd_to_handle
 */
NTSTATUS CDECL wine_server_fd_to_handle( int fd, unsigned int access, unsigned int attributes,
                                         HANDLE *handle )
{
    unsigned int ret;

    *handle = 0;
    wine_server_send_fd( fd );

    SERVER_START_REQ( alloc_file_handle )
    {
        req->access     = access;
        req->attributes = attributes;
        req->fd         = fd;
        if (!(ret = wine_server_call( req ))) *handle = wine_server_ptr_handle( reply->handle );
    }
    SERVER_END_REQ;
    return ret;
}


/***********************************************************************
 *           wine_server_handle_to_fd (NTDLL.@)
 */
NTSTATUS CDECL wine_server_handle_to_fd( HANDLE handle, unsigned int access, int *unix_fd,
                                         unsigned int *options )
{
#if 0
    int needs_close;
    NTSTATUS ret = server_get_unix_fd( handle, access, unix_fd, &needs_close, NULL, options );

    if (!ret && !needs_close)
    {
        if ((*unix_fd = dup(*unix_fd)) == -1) ret = STATUS_TOO_MANY_OPENED_FILES;
    }
    return ret;
#else
    abort();
#endif
}

_Thread_local int g_recvt_fd = -1;
void CDECL wine_server_send_fd( int fd )
{
    if (-1 != g_recvt_fd)
        abort();

    g_recvt_fd = fd;
}

void write_reply( struct thread *thread )
{
    abort();
}

int receive_fd( struct process *process )
{
    if (-1 == g_recvt_fd)
        abort();

    current->inflight[0].client = g_recvt_fd;
    current->inflight[0].server = dup(g_recvt_fd);
    g_recvt_fd = -1;
    return 0;
}

static const struct object_attributes empty_attributes;

/* return a pointer to the request data following an object attributes structure */
const void *get_req_data_after_objattr( const struct object_attributes *attr, data_size_t *len )
{
    data_size_t size = (sizeof(*attr) + (attr->sd_len & ~1) + (attr->name_len & ~1) + 3) & ~3;

    if (attr == &empty_attributes || size >= get_req_data_size())
    {
        *len = 0;
        return NULL;
    }
    *len = get_req_data_size() - size;
    return (const char *)get_req_data() + size;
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

static const struct object_attributes empty_attributes;

const struct object_attributes *get_req_object_attributes( const struct security_descriptor **sd,
                                                           struct unicode_str *name,
                                                           struct object **root )
{
    const struct object_attributes *attr = get_req_data();
    data_size_t size = get_req_data_size();

    if (root) *root = NULL;

    if (!size)
    {
        *sd = NULL;
        name->len = 0;
        return &empty_attributes;
    }

    if ((size < sizeof(*attr)) || (size - sizeof(*attr) < attr->sd_len) ||
        (size - sizeof(*attr) - attr->sd_len < attr->name_len))
    {
        set_error( STATUS_ACCESS_VIOLATION );
        return NULL;
    }
    if (attr->sd_len && !sd_is_valid( (const struct security_descriptor *)(attr + 1), attr->sd_len ))
    {
        set_error( STATUS_INVALID_SECURITY_DESCR );
        return NULL;
    }
    if ((attr->name_len & (sizeof(WCHAR) - 1)) || attr->name_len >= 65534)
    {
        set_error( STATUS_OBJECT_NAME_INVALID );
        return NULL;
    }
    if (root && attr->rootdir && attr->name_len)
    {
        if (!(*root = get_handle_obj( current->process, attr->rootdir, 0, NULL ))) return NULL;
    }
    *sd = attr->sd_len ? (const struct security_descriptor *)(attr + 1) : NULL;
    name->len = attr->name_len;
    name->str = (const WCHAR *)(attr + 1) + attr->sd_len / sizeof(WCHAR);
    return attr;
}

_Thread_local int g_sent_fd;
int dows_server_get_sent_fd()
{
    return g_sent_fd;
}

int send_client_fd( struct process *process, int fd, obj_handle_t handle )
{
    g_sent_fd = fd;
    return 0;
}

void read_request( struct thread *thread )
{
    abort();
}

extern void dows_server_drain();
static void* server_thread(void * _)
{
    dows_server_drain();
    return NULL;
}

extern void init_epoll(void);
extern void set_current_time();
extern void init_memory();
extern void dows_init_directories();
void dows_server_init()
{
    init_epoll();
    set_current_time();
    // init_signals();
    init_memory();
    dows_init_directories();
    init_threading();
    init_registry();

    pthread_t thrId;
    pthread_create(&thrId, NULL, server_thread, NULL);
}
