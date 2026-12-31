#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "dows.h"

extern void dows_init( HMODULE hm );

#ifdef __APPLE__

#include <CoreFoundation/CoreFoundation.h>
#include <locale.h>
#include <pthread.h>
#include <unistd.h>

struct main_args
{
    HMODULE module;
    int (*fn)( int argc, char **argv );
    int argc;
    char **argv;
};

static void *app_thread( void *arg )
{
    struct main_args *args = arg;

    /* has to be done in this thread: it sets up the TEB of the caller, and waits for
     * the desktop, which needs the main thread to be in its run loop already */
    dows_init( args->module );
    exit( args->fn( args->argc, args->argv ));
}

static void dummy_perform( void *info ) {}

// Need to dispatch main thread to a different thread to free up for Cocoa
int dows_run_main( HMODULE module, int (*fn)( int argc, char **argv ), int argc, char **argv )
{
    CFRunLoopSourceContext context = { .perform = dummy_perform };
    struct main_args args = { module, fn, argc, argv };
    CFRunLoopSourceRef source;
    pthread_attr_t attr;
    pthread_t thread;
    int err;

    setenv( "LC_CTYPE", "UTF-8", 0 );
    setlocale( LC_CTYPE, "UTF-8" );

    pthread_attr_init( &attr );
    pthread_attr_setstacksize( &attr, 8 * 1024 * 1024 );
    pthread_attr_setdetachstate( &attr, PTHREAD_CREATE_DETACHED );
    if ((err = pthread_create( &thread, &attr, app_thread, &args )))
    {
        fprintf( stderr, "pthread_create: %s\n", strerror( err ));
        exit( 1 );
    }
    pthread_attr_destroy( &attr );

    /* the run loop exits right away if there is nothing to wait for */
    source = CFRunLoopSourceCreate( NULL, 0, &context );
    CFRunLoopAddSource( CFRunLoopGetCurrent(), source, kCFRunLoopCommonModes );
    CFRunLoopRun();
    for (;;) pause();
}

#else

int dows_run_main( HMODULE module, int (*fn)( int argc, char **argv ), int argc, char **argv )
{
    dows_init( module );
    return fn( argc, argv );
}

#endif
