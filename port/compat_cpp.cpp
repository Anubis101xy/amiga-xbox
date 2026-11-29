/* Replacement for the core's fsusage.cpp, which needs Unix mount headers.
 * Only used for folders mounted as Amiga drives: report plenty of space. */
#include "sysconfig.h"
#include "sysdeps.h"
#include "fsusage.h"

int get_fs_usage(const char *path, const char *disk, struct fs_usage *fsp)
{
    (void)path; (void)disk;
    fsp->fsu_blocks = 4 * 1024 * 1024;   /* in 512-byte blocks: 2 GB */
    fsp->fsu_bfree = fsp->fsu_bavail = 2 * 1024 * 1024;
    fsp->fsu_files = 100000;
    fsp->fsu_ffree = 50000;
    return 0;
}
