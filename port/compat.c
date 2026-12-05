/* POSIX and zlib functions the UAE4All2 core needs that nxdk doesn't provide.
 * Files go through the C library (pdclib) or the Xbox's Win32-style API. */
#include "compat.h"
#include <windows.h>
#include <errno.h>
#include <timezoneapi.h>
#include <ctype.h>
#include <stdarg.h>
#include <time.h>
#include <zlib.h>

/* ------------------------------------------------------------ strings */

int strcasecmp(const char *a, const char *b)
{
    for (;; a++, b++) {
        int ca = tolower((unsigned char)*a), cb = tolower((unsigned char)*b);
        if (ca != cb || !ca) return ca - cb;
    }
}

int strncasecmp(const char *a, const char *b, size_t n)
{
    for (; n; n--, a++, b++) {
        int ca = tolower((unsigned char)*a), cb = tolower((unsigned char)*b);
        if (ca != cb || !ca) return ca - cb;
    }
    return 0;
}

/* ------------------------------------------------------------ files by name */

/* errno from the last Windows error: the core turns errno into AmigaDOS
 * errors ("object not found", "directory not empty"...) for folder drives */
static int fail(void)
{
    switch (GetLastError()) {
    case ERROR_FILE_NOT_FOUND:
    case ERROR_PATH_NOT_FOUND:  errno = ENOENT; break;
    case ERROR_ALREADY_EXISTS:
    case ERROR_FILE_EXISTS:     errno = EEXIST; break;
    case ERROR_DIR_NOT_EMPTY:   errno = ENOTEMPTY; break;
    case ERROR_DISK_FULL:       errno = ENOSPC; break;
    case ERROR_ACCESS_DENIED:
    case ERROR_SHARING_VIOLATION: errno = EACCES; break;
    default:                    errno = EIO; break;
    }
    return -1;
}

int stat(const char *path, struct stat *st)
{
    WIN32_FILE_ATTRIBUTE_DATA a;
    if (!GetFileAttributesExA(path, GetFileExInfoStandard, &a)) return fail();
    memset(st, 0, sizeof *st);
    st->st_mode = (a.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ? (S_IFDIR | 0755) : (S_IFREG | 0644);
    if (a.dwFileAttributes & FILE_ATTRIBUTE_READONLY) st->st_mode &= ~0222;
    st->st_size = (off_t)a.nFileSizeLow;
    st->st_nlink = 1;
    /* FILETIME (100 ns since 1601) to seconds since 1970 */
    uint64_t ft = ((uint64_t)a.ftLastWriteTime.dwHighDateTime << 32) | a.ftLastWriteTime.dwLowDateTime;
    st->st_mtime = st->st_atime = st->st_ctime = (time_t)(ft / 10000000ULL - 11644473600ULL);
    return 0;
}

int mkdir(const char *path, mode_t mode) { (void)mode; return CreateDirectoryA(path, NULL) ? 0 : fail(); }
int chmod(const char *path, mode_t mode) { (void)path; (void)mode; return 0; }
int unlink(const char *path) { return DeleteFileA(path) ? 0 : fail(); }
int rmdir(const char *path) { return RemoveDirectoryA(path) ? 0 : fail(); }
int access(const char *path, int mode) { (void)mode; return GetFileAttributesA(path) == INVALID_FILE_ATTRIBUTES ? fail() : 0; }
char *getcwd(char *buf, size_t size) { if (size < 3) return NULL; strcpy(buf, "D:"); return buf; }
int chdir(const char *path) { (void)path; return 0; }
int utime(const char *path, const struct utimbuf *t) { (void)path; (void)t; return 0; }
int mkstemp(char *templ) { (void)templ; return -1; }   /* no temporary files: packed formats that need them fail cleanly */

int truncate(const char *path, off_t len)
{
    HANDLE h = CreateFileA(path, GENERIC_WRITE, 0, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return -1;
    SetFilePointer(h, len, NULL, FILE_BEGIN);
    BOOL ok = SetEndOfFile(h);
    CloseHandle(h);
    return ok ? 0 : -1;
}

int gettimeofday(struct timeval *tv, void *tz)
{
    (void)tz;
    uint64_t us = plat_time_us();
    tv->tv_sec = (long)(us / 1000000u);
    tv->tv_usec = (long)(us % 1000000u);
    return 0;
}

/* local time from the Xbox clock (UTC) and the dashboard's time zone */
#undef localtime
struct tm *amigaxbox_localtime(const time_t *t)
{
    static struct tm out;
    TIME_ZONE_INFORMATION tz;
    DWORD id = GetTimeZoneInformation(&tz);
    long bias = 0;                        /* minutes: UTC = local time + bias */
    if (id != TIME_ZONE_ID_INVALID) {
        bias = tz.Bias;
        if (id == TIME_ZONE_ID_DAYLIGHT) bias += tz.DaylightBias;
        else if (id == TIME_ZONE_ID_STANDARD) bias += tz.StandardBias;
    }
    time_t local = *t - (time_t)bias * 60;
    struct tm *g = gmtime(&local);
    if (g) {
        out = *g;
    } else {
        memset(&out, 0, sizeof out);     /* 1 January 2000 rather than nothing */
        out.tm_year = 100;
        out.tm_mday = 1;
    }
    return &out;
}

/* ------------------------------------------------------------ file descriptors */

#define MAX_FDS 32
static FILE *fds[MAX_FDS];

int open(const char *path, int flags, ...)
{
    const char *mode;
    int acc = flags & 3;
    if (flags & O_TRUNC)       mode = acc == O_RDONLY ? "rb" : "w+b";
    else if (flags & O_APPEND) mode = "a+b";
    else if (acc == O_RDONLY)  mode = "rb";
    else {
        mode = "r+b";
        if ((flags & O_CREAT) && GetFileAttributesA(path) == INVALID_FILE_ATTRIBUTES) mode = "w+b";
    }
    for (int i = 3; i < MAX_FDS; i++) {
        if (fds[i]) continue;
        fds[i] = fopen(path, mode);
        if (fds[i]) return i;
        errno = GetFileAttributesA(path) == INVALID_FILE_ATTRIBUTES ? ENOENT : EACCES;
        return -1;
    }
    errno = EMFILE;
    return -1;
}

static FILE *fd_file(int fd) { return fd >= 0 && fd < MAX_FDS ? fds[fd] : NULL; }

int close(int fd)
{
    FILE *f = fd_file(fd);
    if (!f) return -1;
    fclose(f);
    fds[fd] = NULL;
    return 0;
}

ssize_t read(int fd, void *buf, size_t n)  { FILE *f = fd_file(fd); return f ? (ssize_t)fread(buf, 1, n, f) : -1; }
ssize_t write(int fd, const void *buf, size_t n) { FILE *f = fd_file(fd); return f ? (ssize_t)fwrite(buf, 1, n, f) : -1; }

off_t lseek(int fd, off_t off, int whence)
{
    FILE *f = fd_file(fd);
    if (!f || fseek(f, off, whence)) return -1;
    return (off_t)ftell(f);
}

int fstat(int fd, struct stat *st)
{
    FILE *f = fd_file(fd);
    if (!f) return -1;
    long pos = ftell(f);
    fseek(f, 0, SEEK_END);
    memset(st, 0, sizeof *st);
    st->st_mode = S_IFREG | 0644;
    st->st_size = (off_t)ftell(f);
    fseek(f, pos, SEEK_SET);
    return 0;
}

int ftruncate(int fd, off_t len) { (void)fd; (void)len; return -1; }
int fsync(int fd) { FILE *f = fd_file(fd); return f ? fflush(f) : -1; }

/* ------------------------------------------------------------ directories */

struct xbox_DIR {
    HANDLE h;
    WIN32_FIND_DATAA fd;
    int have;               /* fd holds an entry not yet returned */
    char pattern[MAX_PATH];
    struct dirent ent;
};

DIR *opendir(const char *path)
{
    DIR *d = (DIR *)calloc(1, sizeof *d);
    if (!d) return NULL;
    size_t n = strlen(path);
    snprintf(d->pattern, sizeof d->pattern, "%s%s*", path, n && (path[n - 1] == '\\' || path[n - 1] == '/') ? "" : "\\");
    for (char *p = d->pattern; *p; p++) if (*p == '/') *p = '\\';
    d->h = FindFirstFileA(d->pattern, &d->fd);
    if (d->h == INVALID_HANDLE_VALUE) {
        /* an empty folder still opens */
        if (GetFileAttributesA(path) == INVALID_FILE_ATTRIBUTES) { free(d); fail(); return NULL; }
        d->have = 0;
    } else {
        d->have = 1;
    }
    return d;
}

struct dirent *readdir(DIR *d)
{
    if (!d || !d->have) return NULL;
    strncpy(d->ent.d_name, d->fd.cFileName, sizeof d->ent.d_name - 1);
    d->ent.d_name[sizeof d->ent.d_name - 1] = 0;
    d->have = FindNextFileA(d->h, &d->fd) ? 1 : 0;
    return &d->ent;
}

int closedir(DIR *d)
{
    if (!d) return -1;
    if (d->h != INVALID_HANDLE_VALUE) FindClose(d->h);
    free(d);
    return 0;
}

void rewinddir(DIR *d)
{
    if (!d) return;
    if (d->h != INVALID_HANDLE_VALUE) FindClose(d->h);
    d->h = FindFirstFileA(d->pattern, &d->fd);
    d->have = d->h != INVALID_HANDLE_VALUE;
}

/* ------------------------------------------------------------ zlib extras
 * nxdk builds zlib with Z_SOLO (no file functions, no compress/uncompress).
 * These are small versions of the ones the core uses. */

int compress2(Bytef *dest, uLongf *destLen, const Bytef *source, uLong sourceLen, int level)
{
    z_stream s;
    memset(&s, 0, sizeof s);
    if (deflateInit(&s, level) != Z_OK) return Z_MEM_ERROR;
    s.next_in = (Bytef *)source;
    s.avail_in = (uInt)sourceLen;
    s.next_out = dest;
    s.avail_out = (uInt)*destLen;
    int r = deflate(&s, Z_FINISH);
    *destLen = s.total_out;
    deflateEnd(&s);
    return r == Z_STREAM_END ? Z_OK : (r == Z_OK ? Z_BUF_ERROR : r);
}

int uncompress(Bytef *dest, uLongf *destLen, const Bytef *source, uLong sourceLen)
{
    z_stream s;
    memset(&s, 0, sizeof s);
    if (inflateInit(&s) != Z_OK) return Z_MEM_ERROR;
    s.next_in = (Bytef *)source;
    s.avail_in = (uInt)sourceLen;
    s.next_out = dest;
    s.avail_out = (uInt)*destLen;
    int r = inflate(&s, Z_FINISH);
    *destLen = s.total_out;
    inflateEnd(&s);
    return r == Z_STREAM_END ? Z_OK : (r == Z_NEED_DICT || (r == Z_BUF_ERROR && s.avail_in == 0) ? Z_DATA_ERROR : r);
}

/* Read-only gzip files. Like zlib's own gzopen, plain files are read as
 * they are, so floppy images can be .adf or gzipped .adz. */
struct gzFile_s {
    FILE *f;
    int gz;                 /* 1 if gzip data */
    z_stream s;
    unsigned char in[16384];
    long pos;               /* uncompressed position */
    int eof;
};

gzFile gzopen(const char *path, const char *mode)
{
    if (strchr(mode, 'w') || strchr(mode, 'a')) return NULL;
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    gzFile g = (gzFile)calloc(1, sizeof *g);
    if (!g) { fclose(f); return NULL; }
    g->f = f;
    unsigned char magic[2] = {0, 0};
    size_t n = fread(magic, 1, 2, f);
    fseek(f, 0, SEEK_SET);
    if (n == 2 && magic[0] == 0x1f && magic[1] == 0x8b) {
        g->gz = 1;
        if (inflateInit2(&g->s, 16 + MAX_WBITS) != Z_OK) { fclose(f); free(g); return NULL; }
    }
    return g;
}

int gzread(gzFile g, voidp buf, unsigned len)
{
    if (!g) return -1;
    if (!g->gz) {
        size_t n = fread(buf, 1, len, g->f);
        g->pos += (long)n;
        if (n < len) g->eof = 1;
        return (int)n;
    }
    g->s.next_out = (Bytef *)buf;
    g->s.avail_out = len;
    while (g->s.avail_out && !g->eof) {
        if (!g->s.avail_in) {
            g->s.avail_in = (uInt)fread(g->in, 1, sizeof g->in, g->f);
            g->s.next_in = g->in;
            if (!g->s.avail_in) { g->eof = 1; break; }
        }
        int r = inflate(&g->s, Z_NO_FLUSH);
        if (r == Z_STREAM_END) { g->eof = 1; break; }
        if (r != Z_OK) return -1;
    }
    int got = (int)(len - g->s.avail_out);
    g->pos += got;
    return got;
}

int gzrewind(gzFile g)
{
    if (!g) return -1;
    fseek(g->f, 0, SEEK_SET);
    g->pos = 0;
    g->eof = 0;
    if (g->gz) { inflateReset(&g->s); g->s.avail_in = 0; }
    return 0;
}

z_off_t gzseek(gzFile g, z_off_t off, int whence)
{
    if (!g) return -1;
    if (!g->gz) {
        if (fseek(g->f, off, whence)) return -1;
        g->eof = 0;
        g->pos = ftell(g->f);
        return g->pos;
    }
    long target = whence == SEEK_SET ? off : whence == SEEK_CUR ? g->pos + off : -1;
    if (target < 0) return -1;                    /* SEEK_END is not possible on a stream */
    if (target < g->pos) gzrewind(g);
    unsigned char skip[4096];
    while (g->pos < target && !g->eof) {
        long want = target - g->pos;
        if (gzread(g, skip, (unsigned)(want > (long)sizeof skip ? sizeof skip : want)) <= 0) break;
    }
    return g->pos;
}

z_off_t gztell(gzFile g) { return g ? g->pos : -1; }
int gzeof(gzFile g) { return g ? g->eof : 1; }

int gzclose(gzFile g)
{
    if (!g) return Z_STREAM_ERROR;
    if (g->gz) inflateEnd(&g->s);
    fclose(g->f);
    free(g);
    return Z_OK;
}
