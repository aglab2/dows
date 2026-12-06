#include "_thread.h"

#include <unistd.h>

extern "C"
{
extern struct thread *create_thread( int fd, struct process *process, const struct security_descriptor *sd );
extern void add_process_thread( struct process *process, struct thread *thread );
extern void kill_thread( struct thread *thread, int violent_death );
extern struct process *create_process( int fd, struct process *parent, unsigned int flags,
                                const struct startup_info_data *info,
                                const struct security_descriptor *sd, void *handles,
                                unsigned int handle_count, struct token *token );
extern int get_process_id_ex(struct process *process);

int* dows_server_get_wait_fds();
void dows_server_lock();
void dows_server_unlock();
extern int dows_server_get_sent_fd();

struct thread *get_thread_from_id( int id );
void release_object( void *ptr );
void abort();
}

static struct process* g_process = NULL;

struct Thread
{
public:
    Thread() : inner(nullptr) {}
    Thread(struct process* process);
    ~Thread();

    Thread& operator=(const Thread&) = delete;
    Thread(const Thread&) = delete;

    void init(struct process* process);
    void init(struct thread* thr);

    struct thread* get() const { return inner; }
    explicit operator bool() const { return !!inner; }

private:
    struct thread* inner;
};

Thread::Thread(struct process* process)
{
    init(process);
}

void Thread::init(struct process* process)
{
    inner = create_thread( -1, process, NULL );
    dows_server_get_wait_fds()[2] = dows_server_get_sent_fd();
    add_process_thread( process, inner );
}

void Thread::init(struct thread* thr)
{
    inner = thr;
}

Thread::~Thread()
{
    // this will HUP the other end of the pipe causing inner thread to be automatically destroyed
    close(*dows_server_get_wait_fds());
    close(dows_server_get_wait_fds()[2]);
}

extern "C" void server_init_thread();

static thread_local Thread g_thread;

int dows_server_process_create()
{
    int fds[2];
    pipe(fds);
    g_process = create_process( *fds, NULL, 0, NULL, NULL, NULL, 0, NULL );
    return get_process_id_ex(g_process);
}

struct thread* dows_server_get_thread()
{
    if (g_thread)
    {
        return g_thread.get();
    }

    dows_server_lock();
    g_thread.init(g_process);
    struct thread* thr = g_thread.get();
    dows_server_unlock();

    server_init_thread();

    return thr;
}

extern "C" void dows_server_donate_thread(DWORD tid, int pipe)
{
    dows_server_get_wait_fds()[2] = pipe;

    dows_server_lock();
    struct thread* thr = get_thread_from_id( tid );
    if (!thr)
        abort();

    g_thread.init(thr);
    release_object(thr);
    dows_server_unlock();

    server_init_thread();
}
