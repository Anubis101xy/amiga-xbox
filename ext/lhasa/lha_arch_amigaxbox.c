/* lhasa's platform functions for Amiga Xbox (Xbox and the PC tests).
 * Amiga Xbox unpacks archives itself (src/whd.c), so only what the reader
 * needs to compile and read is here; owner, permissions and times are
 * left alone. */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "lha_arch.h"

#ifdef NXDK
#include <windows.h>
#else
#include <sys/stat.h>
#endif

int lha_arch_vasprintf(char **result, const char *fmt, va_list args)
{
    va_list copy;
    va_copy(copy, args);
    int len = vsnprintf(NULL, 0, fmt, copy);
    va_end(copy);
    if (len < 0) return -1;
    *result = malloc((size_t)len + 1);
    if (!*result) return -1;
    vsnprintf(*result, (size_t)len + 1, fmt, args);
    return len;
}

void lha_arch_set_binary(FILE *handle) { (void)handle; }

int lha_arch_mkdir(char *path, unsigned int unix_perms)
{
    (void)unix_perms;
#ifdef NXDK
    return CreateDirectoryA(path, NULL) ? 1 : 0;
#else
    return mkdir(path, 0755) == 0;
#endif
}

int lha_arch_chown(char *filename, int unix_uid, int unix_gid)
{
    (void)filename; (void)unix_uid; (void)unix_gid;
    return 1;
}

int lha_arch_chmod(char *filename, int unix_perms) { (void)filename; (void)unix_perms; return 1; }
int lha_arch_utime(char *filename, unsigned int timestamp) { (void)filename; (void)timestamp; return 1; }

int lha_arch_set_windows_timestamps(char *filename, uint64_t creation_time, uint64_t modification_time,
                                    uint64_t access_time)
{
    (void)filename; (void)creation_time; (void)modification_time; (void)access_time;
    return 1;
}

FILE *lha_arch_fopen(char *filename, int unix_uid, int unix_gid, int unix_perms)
{
    (void)unix_uid; (void)unix_gid; (void)unix_perms;
    return fopen(filename, "wb");
}

LHAFileType lha_arch_exists(char *filename)
{
#ifdef NXDK
    DWORD a = GetFileAttributesA(filename);
    if (a == INVALID_FILE_ATTRIBUTES) return LHA_FILE_NONE;
    return (a & FILE_ATTRIBUTE_DIRECTORY) ? LHA_FILE_DIRECTORY : LHA_FILE_FILE;
#else
    struct stat st;
    if (stat(filename, &st) != 0) return LHA_FILE_NONE;
    return S_ISDIR(st.st_mode) ? LHA_FILE_DIRECTORY : LHA_FILE_FILE;
#endif
}

int lha_arch_symlink(char *path, char *target) { (void)path; (void)target; return 0; }
