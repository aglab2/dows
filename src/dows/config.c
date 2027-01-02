#include <windows.h>

#include <windows.h>
#include <winternl.h>

#include <stdio.h>
#include <stdlib.h>
#ifdef __APPLE__
#include <limits.h>
#include <mach-o/dyld.h>
#endif
#include <unistd.h>
#include <wchar.h>

#include <sys/errno.h>
#include <sys/fcntl.h>
#include <sys/stat.h>
#include <dirent.h>

#define fatal_perror(...) do{}while(0)
#define fatal_error(...) do{}while(0)

static char *strmake( const char* fmt, ... ) __attribute__ ((__format__ (__printf__, 1, 2)));
static inline char *strmake( const char* fmt, ... )
{
    int n;
    size_t size = 100;
    va_list ap;

    for (;;)
    {
        char *p = (char*) malloc( size + 10 );
        va_start( ap, fmt );
	n = vsnprintf( p, size, fmt, ap );
	va_end( ap );
        if (n == -1) size *= 2;
        else if ((size_t)n >= size) size = n + 1;
        else return p;
        free( p );
    }
}

static inline char *get_dirname( const char *file )
{
    const char *end = strrchr( file, '/' );
    if (!end) return strdup( "." );
    if (end == file) end++;
    return strmake( "%.*s", (int)(end - file), file );
}

static inline char *get_bindir( const char *argv0 )
{
#ifndef _WIN32
    char *dir = NULL;

#if defined(__linux__) || defined(__FreeBSD_kernel__) || defined(__NetBSD__) \
        || defined(__CYGWIN__) || defined(__MSYS__)
    dir = realpath( "/proc/self/exe", NULL );
#elif defined (__FreeBSD__) || defined(__DragonFly__)
    static int pathname[] = { CTL_KERN, KERN_PROC, KERN_PROC_PATHNAME, -1 };
    size_t path_size = PATH_MAX;
    char *path = xmalloc( path_size );
    if (!sysctl( pathname, ARRAY_SIZE(pathname), path, &path_size, NULL, 0 ))
        dir = realpath( path, NULL );
    free( path );
#elif defined(__APPLE__)
    uint32_t path_size = PATH_MAX;
    char *path = (char *) malloc( path_size );
    if (!_NSGetExecutablePath( path, &path_size ))
        dir = realpath( path, NULL );
    free( path );
#endif
    if (!dir && !(dir = realpath( argv0, NULL ))) return NULL;
    return get_dirname( dir );
#else
    char path[MAX_PATH], *p;
    GetModuleFileNameA( NULL, path, ARRAYSIZE(path) );
    for (p = path; *p; p++) if (*p == '\\') *p = '/';
    return get_dirname( path );
#endif
}

const char *config_dir;
const char *fonts_dir;

/* build a path from the specified dir and name */
static char *build_path( const char *dir, const char *name )
{
    size_t len = strlen( dir );
    char *ret = malloc( len + strlen( name ) + 2 );

    if (len)
    {
        memcpy( ret, dir, len );
        if (ret[len - 1] != '/') ret[len++] = '/';
        if (name[0] == '/') name++;
    }
    strcpy( ret + len, name );
    return ret;
}

static void set_config_dir(void)
{
    char *p, *dir;
    const char* home_dir = getenv("HOME");
    config_dir = build_path( home_dir, ".dows" );
}

static void setup_config_dir(void)
{
    char *p, *dir;
    struct stat st;
    // int fd_cwd = open( ".", O_RDONLY );

    if (chdir( config_dir ) == -1)
    {
        if (errno != ENOENT) fatal_perror( "cannot use directory %s", config_dir );
        dir = strdup( config_dir );
        if ((p = strrchr( dir, '/' )) && p != dir)
        {
            while (p > dir + 1 && p[-1] == '/') p--;
            *p = 0;
            if (!stat( dir, &st ) && st.st_uid != getuid())
                fatal_error( "'%s' is not owned by you, refusing to create a configuration directory there\n", dir );
        }
        free( dir );
        mkdir( config_dir, 0777 );
        if (chdir( config_dir ) == -1) fatal_perror( "chdir to %s", config_dir );
        // MESSAGE( "wine: created the configuration directory '%s'\n", config_dir );
    }

    if (stat( ".", &st ) == -1) fatal_perror( "stat %s", config_dir );
    if (st.st_uid != getuid()) fatal_error( "'%s' is not owned by you\n", config_dir );

    if (!mkdir( "dosdevices", 0777 ))
    {
        mkdir( "drive_c", 0777 );
        symlink( "../drive_c", "dosdevices/c:" );
        symlink( "/", "dosdevices/z:" );
    }
    else if (errno != EEXIST) fatal_perror( "cannot create %s/dosdevices", config_dir );
}



static WCHAR* nt_build_dir;

NTSTATUS unix_to_nt_file_name( const char *unix_name, WCHAR **nt, UINT disposition );

void dows_dirs_init()
{
    set_config_dir();
    setup_config_dir();
    unix_to_nt_file_name( config_dir, &nt_build_dir, FILE_OPEN );
}

const WCHAR *ntdll_get_build_dir(void)
{
    return nt_build_dir;
}

const WCHAR *WINAPI ntdll_get_data_dir(void)
{
    return nt_build_dir;
}

/* Increase when the bundled fonts change, otherwise existing installs do not get them. */
#define FONTS_VERSION 1

static const struct { const char *name; off_t size; } retired_fonts[] =
{
    { "andalemo.ttf", 105468 },
    { "arial.ttf", 275572 },
    { "arialbd.ttf", 286620 },
    { "arialbi.ttf", 224692 },
    { "ariali.ttf", 206132 },
    { "ariblk.ttf", 117028 },
    { "comic.ttf", 126364 },
    { "comicbd.ttf", 111476 },
    { "cour.ttf", 302688 },
    { "courbd.ttf", 311508 },
    { "courbi.ttf", 234788 },
    { "couri.ttf", 244156 },
    { "georgia.ttf", 142964 },
    { "georgiab.ttf", 139584 },
    { "georgiai.ttf", 156668 },
    { "georgiaz.ttf", 158796 },
    { "impact.ttf", 136076 },
    { "LiberationSans-Regular.ttf", 402112 },
    { "times.ttf", 330412 },
    { "timesbd.ttf", 333900 },
    { "timesbi.ttf", 238612 },
    { "timesi.ttf", 247092 },
    { "trebuc.ttf", 126796 },
    { "trebucbd.ttf", 123828 },
    { "trebucbi.ttf", 131188 },
    { "trebucit.ttf", 139288 },
    { "verdana.ttf", 139640 },
    { "verdanab.ttf", 136032 },
    { "verdanai.ttf", 154264 },
    { "verdanaz.ttf", 153324 },
    { "webdings.ttf", 118752 },
};

static BOOL is_ttf( const char *name )
{
    size_t len = strlen( name );
    return len > 4 && !strcmp( name + len - 4, ".ttf" );
}

static BOOL is_retired_font( const char *name, off_t size )
{
    for (size_t i = 0; i < ARRAYSIZE(retired_fonts); i++)
        if (size == retired_fonts[i].size && !strcmp( name, retired_fonts[i].name )) return TRUE;
    return FALSE;
}

static int read_fonts_version( const char *marker )
{
    int version = 0;
    FILE *file = fopen( marker, "r" );
    if (!file) return 0;
    if (fscanf( file, "%d", &version ) != 1) version = 0;
    fclose( file );
    return version;
}

static BOOL copy_font( const char *src, const char *dst )
{
    char buf[65536];
    size_t n;
    BOOL ok = TRUE;
    FILE *in, *out;
    char *tmp = strmake( "%s.%d.tmp", dst, (int)getpid() );

    if (!(in = fopen( src, "rb" )))
    {
        free( tmp );
        return FALSE;
    }
    if (!(out = fopen( tmp, "wb" )))
    {
        fclose( in );
        free( tmp );
        return FALSE;
    }
    while (ok && (n = fread( buf, 1, sizeof(buf), in )) > 0) ok = fwrite( buf, 1, n, out ) == n;
    if (ferror( in )) ok = FALSE;
    fclose( in );
    if (fclose( out )) ok = FALSE;
    if (ok) ok = !rename( tmp, dst );
    if (!ok) unlink( tmp );
    free( tmp );
    return ok;
}

static void remove_retired_fonts(void)
{
    for (size_t i = 0; i < ARRAYSIZE(retired_fonts); i++)
    {
        struct stat st;
        char *path = build_path( fonts_dir, retired_fonts[i].name );
        if (!stat( path, &st ) && st.st_size == retired_fonts[i].size) unlink( path );
        free( path );
    }
}

void install_fonts(void)
{
    struct stat st;
    struct dirent *entry;
    int copied = 0;
    BOOL complete = TRUE;
    DIR *src;
    FILE *file;
    char *bin_dir, *src_dir, *windows_dir, *marker;

    windows_dir = build_path( config_dir, "drive_c/windows" );
    fonts_dir = build_path( windows_dir, "fonts" );
    marker = build_path( fonts_dir, ".dows-fonts-version" );
    if (read_fonts_version( marker ) >= FONTS_VERSION) goto done;

    /* Fonts/ is next to the executable */
    if (!(bin_dir = get_bindir( NULL )))
    {
        fprintf( stderr, "dows: warning: cannot get build dir, skipping font install\n" );
        goto done;
    }
    src_dir = build_path( bin_dir, "Fonts" );
    free( bin_dir );
    if (!(src = opendir( src_dir )))
    {
        fprintf( stderr, "dows: warning: cannot open %s, skipping font install\n", src_dir );
        free( src_dir );
        goto done;
    }

    mkdir( windows_dir, 0755 );
    mkdir( fonts_dir, 0755 );
    remove_retired_fonts();

    while ((entry = readdir( src )))
    {
        char *src_path, *dst_path;

        if (!is_ttf( entry->d_name )) continue;
        src_path = build_path( src_dir, entry->d_name );
        dst_path = build_path( fonts_dir, entry->d_name );
        // !!! LunaU does not delete files, so the retired fonts are still here after an update.
        if (stat( src_path, &st )) complete = FALSE;
        else if (!is_retired_font( entry->d_name, st.st_size ) && access( dst_path, F_OK ))
        {
            if (copy_font( src_path, dst_path )) copied++;
            else complete = FALSE;
        }
        free( src_path );
        free( dst_path );
    }
    closedir( src );
    free( src_dir );

    if (copied) fprintf( stderr, "dows: installed %d fonts to %s\n", copied, fonts_dir );
    if (!complete) fprintf( stderr, "dows: warning: some fonts could not be installed\n" );
    else if ((file = fopen( marker, "w" )))
    {
        fprintf( file, "%d\n", FONTS_VERSION );
        fclose( file );
    }

done:
    free( windows_dir );
    free( marker );
}
