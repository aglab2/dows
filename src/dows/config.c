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

void install_fonts(void)
{
    asprintf(&fonts_dir, "%s/drive_c/windows/fonts", config_dir);
    
    struct stat st;
    if (stat(fonts_dir, &st) == 0 && S_ISDIR(st.st_mode))
    {
        /* Check if there are any .ttf files */
        DIR *dir = opendir(fonts_dir);
        if (dir)
        {
            struct dirent *entry;
            BOOL has_fonts = FALSE;
            while ((entry = readdir(dir)) != NULL)
            {
                const char *name = entry->d_name;
                size_t len = strlen(name);
                if (len > 4 && strcmp(name + len - 4, ".ttf") == 0)
                {
                    has_fonts = TRUE;
                    break;
                }
            }
            closedir(dir);
            if (has_fonts)
            {
                return;
            }
        }
    }
    
    /* Get build dir path - this is where Fonts/ is copied to at build time */
    const char *build_dir = get_bindir(NULL);
    if (!build_dir)
    {
        fprintf(stderr, "dows: warning: cannot get build dir, skipping font install\n");
        return;
    }

    /* Source path: build_dir/Fonts/ */
    char src_fonts_dir[MAX_PATH];
    snprintf(src_fonts_dir, sizeof(src_fonts_dir), "%s/Fonts", build_dir);
    
    /* Check if source exists */
    if (stat(src_fonts_dir, &st) != 0 || !S_ISDIR(st.st_mode))
    {
        fprintf(stderr, "dows: warning: Fonts directory not found at %s, skipping font install\n", src_fonts_dir);
        return;
    }
    
    /* Create target directories */
    char windir[MAX_PATH];
    snprintf(windir, sizeof(windir), "%s/drive_c/windows", config_dir);
    mkdir(windir, 0755);
    mkdir(fonts_dir, 0755);
    
    /* Copy font files */
    DIR *src = opendir(src_fonts_dir);
    if (!src)
    {
        fprintf(stderr, "dows: warning: cannot open Fonts directory, skipping font install\n");
        return;
    }
    
    int copied = 0;
    struct dirent *entry;
    while ((entry = readdir(src)) != NULL)
    {
        const char *name = entry->d_name;
        size_t len = strlen(name);
        
        /* Only copy .ttf files */
        if (len <= 4 || strcmp(name + len - 4, ".ttf") != 0)
            continue;
        
        char src_path[MAX_PATH], dst_path[MAX_PATH];
        snprintf(src_path, sizeof(src_path), "%s/%s", src_fonts_dir, name);
        snprintf(dst_path, sizeof(dst_path), "%s/%s", fonts_dir, name);
        
        /* Copy the file */
        FILE *in = fopen(src_path, "rb");
        if (!in) continue;
        
        FILE *out = fopen(dst_path, "wb");
        if (!out)
        {
            fclose(in);
            continue;
        }
        
        char buf[8192];
        size_t n;
        while ((n = fread(buf, 1, sizeof(buf), in)) > 0)
            fwrite(buf, 1, n, out);
        
        fclose(in);
        fclose(out);
        copied++;
    }
    closedir(src);
    
    if (copied > 0)
    {
        fprintf(stderr, "dows: installed %d fonts to %s\n", copied, fonts_dir);
    }
    else
    {
        fprintf(stderr, "dows: no font files found to install\n");
    }
}
