#include "wine/debug.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Wine debug class name strings */
static const char * const debug_class_name[] =
{
    "FIXME",
    "ERROR",
    "WARN",
    "TRACE"
};

/* Write string to debug output (stderr) */
NTSYSAPI int WINAPI __wine_dbg_write( const char *str, unsigned int len )
{
    return (int)fwrite( str, 1, len, stderr );
}

/* Get channel flags */
DECLSPEC_EXPORT unsigned char __cdecl __wine_dbg_get_channel_flags( struct __wine_debug_channel *channel )
{
    return channel->flags;
}

/* Duplicate a string using malloc */
DECLSPEC_EXPORT const char * __cdecl __wine_dbg_strdup( const char *str )
{
    char *ret = malloc( strlen( str ) + 1 );
    if (ret) strcpy( ret, str );
    return ret;
}

/* Output a string to debug output */
DECLSPEC_EXPORT int __cdecl __wine_dbg_output( const char *str )
{
    return __wine_dbg_write( str, strlen( str ) );
}

/* Output debug header (class prefix and function name) */
DECLSPEC_EXPORT int __cdecl __wine_dbg_header( enum __wine_debug_class cls, const char *function )
{
    int ret;
    char buf[128];

    if (cls > __WINE_DBCL_TRACE) return -1;

    ret = snprintf( buf, sizeof(buf), "[%s] ", debug_class_name[cls]);
    if (function) ret += snprintf( buf + ret, sizeof(buf) - ret, "%s: ", function );

    return __wine_dbg_output( buf );
}
