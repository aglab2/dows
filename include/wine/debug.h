#pragma once

// TODO: Find where this should be actually included from.
#include <msvcrt/corecrt_wstring.h>

#define WINE_DEFAULT_DEBUG_CHANNEL(c) 
#define WINE_DECLARE_DEBUG_CHANNEL(c)

#define WINE_TRACE_ON(ch) 0

static inline const char *debugstr_wn( const WCHAR *s, int n ) { return NULL; }
static inline const char *debugstr_w( const WCHAR *s ) { return NULL; }
static inline const char * wine_dbg_sprintf( const char *format, ... ) { return NULL; }
static inline const char *wine_dbgstr_rect( const RECT *rect ) { return NULL; }
static inline const char *wine_dbgstr_point( const POINT *point ) { return NULL; }
static inline const char *wine_dbgstr_size( const SIZE *size ) { return NULL; }

#define WINE_TRACE(...) do { } while(0)
#define WINE_TRACE_(ch) WINE_TRACE

#define WINE_WARN(...) do { } while(0)
#define WINE_WARN_(ch) WINE_WARN

#define WINE_FIXME(...) do { } while(0)
#define WINE_FIXME_(ch) WINE_FIXME

#define WINE_ERR(...) do { } while(0)
#define WINE_ERR_(ch) WINE_ERR

#define WINE_MESSAGE(...) do { } while(0)

#define TRACE                      WINE_TRACE
#define TRACE_(ch)                 WINE_TRACE_(ch)
#define TRACE_ON(ch)               WINE_TRACE_ON(ch)

#define WARN                       WINE_WARN
#define WARN_(ch)                  WINE_WARN_(ch)
#define WARN_ON(ch)                WINE_WARN_ON(ch)

#define FIXME                      WINE_FIXME
#define FIXME_(ch)                 WINE_FIXME_(ch)
#define FIXME_ON(ch)               WINE_FIXME_ON(ch)

#undef ERR  /* Solaris got an 'ERR' define in <sys/reg.h> */
#define ERR                        WINE_ERR
#define ERR_(ch)                   WINE_ERR_(ch)
#define ERR_ON(ch)                 WINE_ERR_ON(ch)

#define MESSAGE                    WINE_MESSAGE
