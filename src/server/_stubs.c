#include <assert.h>
#include <stdlib.h>

struct console;
#include "file.h"

int foreground = 0;
unsigned short supported_machines[8] = {};
unsigned int supported_machines_count = 0;
unsigned short native_machine = 0;
int debug_level = 0;

void req_recv_socket() { abort(); }
void req_set_kernel_object_ptr() { abort(); }
void req_set_registry_notification() { abort(); }
void req_create_device() { abort(); }
void req_open_semaphore() { abort(); }
void req_create_device_manager() { abort(); }
void add_completion( struct completion *completion, apc_param_t ckey, apc_param_t cvalue, unsigned int status, apc_param_t information ) { abort(); }
struct object *create_dir_obj( struct fd *fd, unsigned int access, mode_t mode ) { abort(); }
void trace_request() { abort(); }
void req_get_next_console_request() { abort(); }
void sigchld_callback() { abort(); }
void set_thread_context() { abort(); }
const char *server_argv0 = NULL;
void send_thread_signal() { abort(); }
void req_delete_key() { abort(); }
void req_socket_send_icmp_id() { abort(); }
void req_create_mutex() { abort(); }
void req_set_debug_obj_info() { abort(); }
void req_read_change() { abort(); }
void req_create_mailslot() { abort(); }
void req_create_named_pipe() { abort(); }
void init_thread_context() { abort(); }
void req_create_debug_obj() { abort(); }
void resume_delayed_debug_events( struct thread *thread ) { abort(); }
void req_set_serial_info() { abort(); }
void req_delete_device() { abort(); }
void req_set_irp_result() { abort(); }
void req_set_mailslot_info() { abort(); }
void req_rename_key() { abort(); }
void req_release_mutex() { abort(); }
int is_serial_fd( struct fd *fd ) { abort(); }
void flush_registry() { abort(); }
void req_debug_process() { abort(); }
void req_socket_get_icmp_id() { abort(); }
void req_socket_get_events() { abort(); }
void req_get_next_device_request() { abort(); }
void req_enum_key_value() { abort(); }
void req_get_exception_status() { abort(); }
void req_get_kernel_object_handle() { abort(); }
struct dir *get_dir_obj( struct process *process, obj_handle_t handle, unsigned int access ) { abort(); }

void free_kernel_objects( struct object *obj ) {}

void req_send_socket() { abort(); }
void req_open_key() { abort(); }
void req_set_named_pipe_info() { abort(); }
void req_create_completion() { abort(); }
void req_enum_key() { abort(); }
void req_cancel_timer() { abort(); }
void req_get_kernel_object_ptr() { abort(); }
void cleanup_thread_completion( struct thread *thread ) { abort(); }
void req_get_tcp_connections() { abort(); }
void req_unload_registry() { abort(); }
void req_set_timer() { abort(); }
void req_open_timer() { abort(); }
void req_query_completion() { abort(); }
void req_get_thread_completion() { abort(); }
void sigio_callback(void) { abort(); }
void req_release_kernel_object() { abort(); }
void do_change_notify( int unix_fd ) { abort(); }
void get_thread_context() { abort(); }
void req_query_symlink() { abort(); }
void req_continue_debug_event() { abort(); }
void generate_debug_event( struct thread *thread, int code, const void *arg ) { abort(); }
void req_delete_key_value() { abort(); }
void init_tracing_mechanism() { abort(); }
void req_create_timer() { abort(); }
void req_flush_key() { abort(); }
void req_read_directory_changes() { abort(); }
void req_open_symlink() { abort(); }
void req_query_mutex() { abort(); }
void req_queue_exception_event() { abort(); }
void req_set_key_value() { abort(); }
void req_create_symlink() { abort(); }
void req_open_completion() { abort(); }
struct completion *get_completion_obj( struct process *process, obj_handle_t handle, unsigned int access ) { abort(); }
void req_get_key_value() { abort(); }
void req_open_mutex() { abort(); }
void req_get_directory_cache_entry() { abort(); }
void req_wait_debug_event() { abort(); }
void req_get_timer_info() { abort(); }
struct list *no_kernel_obj_list( struct object *obj ) { abort(); }
void req_create_key() { abort(); }
void trace_reply() { abort(); }
void req_grab_kernel_object() { abort(); }
struct object *create_serial( struct fd *fd ) { abort(); }
void req_add_completion() { abort(); }
void req_release_semaphore() { abort(); }
void req_save_registry() { abort(); }
void req_remove_completion() { abort(); }
void req_load_registry() { abort(); }
void req_get_serial_info() { abort(); }
void abandon_mutexes( struct thread *thread ) { abort(); }
void req_get_udp_endpoints() { abort(); }
void req_create_semaphore() { abort(); }
void req_query_semaphore() { abort(); }
int read_process_memory( struct process *process, client_ptr_t ptr, data_size_t size, char *dest ) { abort(); }
struct thread *console_get_renderer( struct console *console ) { abort(); }
void finish_process_tracing( struct process *process ) { abort(); }
void init_process_tracing( struct process *process ) { abort(); }
struct debug_obj *get_debug_obj( struct process *process, obj_handle_t handle, unsigned int access ) { abort(); }
void close_master_socket( timeout_t timeout ) { abort(); }
void debugger_detach( struct process *process, struct debug_obj *debug_obj ) { abort(); }
int write_process_memory( struct process *process, client_ptr_t ptr, data_size_t size, const char *src, data_size_t *written ) { abort(); }

struct type_descr semaphore_type;
struct type_descr completion_type;
struct type_descr symlink_type;
struct type_descr device_type;
struct type_descr key_type;
struct type_descr mutex_type;
struct type_descr timer_type;
struct type_descr debug_obj_type;
