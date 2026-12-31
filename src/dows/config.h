#pragma once

#include <windows.h>
#include <stdio.h>
#ifdef __linux__
#include <mntent.h>
#endif
#include <pthread.h>
#include <sys/vfs.h>
#include <wchar.h>
#include <msvcrt/corecrt.h>
#include <msvcrt/corecrt_wstring.h>
#include <sys/statvfs.h>
#include <sys/sysmacros.h>
#ifdef __linux__
#include <linux/major.h>
#endif
#include <winternl.h>
#include "unix_private.h"
#include "wine/debug.h"
#include "wine/exception.h"

extern wchar_t *wcsupr( wchar_t *str );
extern const char *config_dir;
extern void install_fonts(void);

#define mutex_lock pthread_mutex_lock
#define mutex_unlock pthread_mutex_unlock

static inline NTSTATUS _open_hkcu_key( const char *path, HANDLE *key )
{
    NTSTATUS status;
    char buffer[256];
    WCHAR bufferW[256];
    DWORD_PTR sid_data[(sizeof(TOKEN_USER) + SECURITY_MAX_SID_SIZE) / sizeof(DWORD_PTR)];
    DWORD i, len = sizeof(sid_data);
    SID *sid;
    UNICODE_STRING name;
    OBJECT_ATTRIBUTES attr;

    status = NtQueryInformationToken( GetCurrentThreadEffectiveToken(), TokenUser, sid_data, len, &len );
    if (status) return status;

    sid = ((TOKEN_USER *)sid_data)->User.Sid;
    len = snprintf( buffer, sizeof(buffer), "\\Registry\\User\\S-%u-%u", sid->Revision,
                   MAKELONG( MAKEWORD( sid->IdentifierAuthority.Value[5], sid->IdentifierAuthority.Value[4] ),
                             MAKEWORD( sid->IdentifierAuthority.Value[3], sid->IdentifierAuthority.Value[2] )));
    for (i = 0; i < sid->SubAuthorityCount; i++)
        len += snprintf( buffer + len, sizeof(buffer) - len, "-%u", sid->SubAuthority[i] );
    len += snprintf( buffer + len, sizeof(buffer) - len, "\\%s", path );

    ascii_to_unicode( bufferW, buffer, len + 1 );
    init_unicode_string( &name, bufferW );
    InitializeObjectAttributes( &attr, &name, OBJ_CASE_INSENSITIVE, 0, NULL );
    status = NtCreateKey( key, KEY_ALL_ACCESS, &attr, 0, NULL, 0, NULL );
    fprintf( stderr, "DOWS_DBG _open_hkcu_key client path='%s' status=%#lx\n", buffer, (unsigned long)status );
    return status;
}

static inline LPCSTR debugstr_us( const UNICODE_STRING *us )
{
    if (!us) return "<null>";
    return debugstr_wn( us->Buffer, us->Length / sizeof(WCHAR) );
}

static const ULONG_PTR limit_4g = (ULONG_PTR)((ULONGLONG)1 << 32);

#define page_size 4096

#define HAVE_CLOCK_GETTIME
#define HAVE_SYS_SYSCALL_H
#define HAVE_SCHED_H
#define HAVE_SYS_RESOURCE_H
#define USE_FUTEX
#define HAVE_SCHED_YIELD
#define HAVE_SYS_UCONTEXT_H

#ifdef __APPLE__
#include <AvailabilityMacros.h>
#undef USE_FUTEX
#define HAVE_SYS_PARAM_H
#define HAVE_SYS_MOUNT_H
#define HAVE_SYS_ATTR_H
#define HAVE_SYS_CONF_H
#define HAVE_SYS_VNODE_H
#define HAVE_SYS_XATTR_H
#define HAVE_SYS_SYSCTL_H
#define HAVE_GETATTRLIST
#define HAVE_MACH_CONTINUOUS_TIME
#define HAVE___CLEAR_CACHE 1
#define XATTR_ADDITIONAL_OPTIONS 1
#endif
