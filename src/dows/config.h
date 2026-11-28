#pragma once

#include <windows.h>
#include <mntent.h>
#include <pthread.h>
#include <sys/vfs.h>
#include <wchar.h>
#include <msvcrt/corecrt.h>
#include <msvcrt/corecrt_wstring.h>
#include <sys/statvfs.h>
#include <sys/sysmacros.h>
#include <linux/major.h>

extern wchar_t *wcsupr( wchar_t *str );
extern const char *config_dir;
extern void install_fonts(void);
