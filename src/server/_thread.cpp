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

void dows_server_lock();
void dows_server_unlock();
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
    add_process_thread( process, inner );
}

Thread::~Thread()
{
    if (inner)
    {
        kill_thread(inner, 0 /*violent*/);
    }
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
