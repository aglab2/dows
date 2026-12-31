#include <sys/fcntl.h>
#include <unistd.h>
#include <syscall.h>
#ifdef __APPLE__
#include <mach/mach.h>
#endif

#include "wine/server.h"
#include "ntstatus.h"

static _Thread_local int g_dows_wait_fd[3] = {-1,-1,-1};

#define server_protocol_perror(...) abort()


/***********************************************************************
 *           get_unix_tid
 *
 * Retrieve the Unix tid to use on the server side for the current thread.
 */
static int get_unix_tid(void)
{
    int ret = -1;
#ifdef HAVE_PTHREAD_GETTHREADID_NP
    ret = pthread_getthreadid_np();
#elif defined(linux)
    ret = syscall( __NR_gettid );
#elif defined(__sun)
    ret = pthread_self();
#elif defined(__APPLE__)
    ret = mach_thread_self();
    mach_port_deallocate(mach_task_self(), ret);
#elif defined(__NetBSD__)
    ret = _lwp_self();
#elif defined(__FreeBSD__)
    long lwpid;
    thr_self( &lwpid );
    ret = lwpid;
#elif defined(__DragonFly__)
    ret = lwp_gettid();
#endif
    return ret;
}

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
 *           init_thread_pipe
 *
 * Create the server->client communication pipe.
 */
static int init_thread_pipe(  )
{
    //  reply_pipe[2];
    // if (server_pipe( reply_pipe ) == -1) server_protocol_perror( "pipe" );
    if (server_pipe( g_dows_wait_fd ) == -1) server_protocol_perror( "pipe" );
    // wine_server_send_fd( reply_pipe[1] );
    wine_server_send_fd( g_dows_wait_fd[1] );
    // data->reply_fd = reply_pipe[0];
    return -1; // reply_pipe[1];
}

/***********************************************************************
 *           server_init_thread
 *
 * Send an init thread request.
 */
void server_init_thread(  )
{
    int reply_pipe;
    reply_pipe = init_thread_pipe( );
    SERVER_START_REQ( init_thread )
    {
        req->unix_tid  = get_unix_tid();
        req->teb       = (client_ptr_t) NULL;
        req->reply_fd  = reply_pipe;
        req->wait_fd   = g_dows_wait_fd[1];
        wine_server_call( req );
    }
    SERVER_END_REQ;
    // close( reply_pipe );
}

int* dows_server_get_wait_fds()
{
    return g_dows_wait_fd;
}
