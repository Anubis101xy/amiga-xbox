/* POSIX and zlib bits the UAE4All2 core uses that the Xbox C library
 * (nxdk/pdclib) doesn't have. Included before every core source file;
 * the functions are in compat.c. */
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef NXDK
#include "posix/sys/types.h"
#include "posix/sys/stat.h"
#include "posix/sys/time.h"
#include "posix/unistd.h"
#include "posix/fcntl.h"
#include "posix/dirent.h"
#include "posix/utime.h"
#include <zlib.h>

#ifdef __cplusplus
extern "C" {
#endif

/* folders mounted as Amiga drives: Xbox paths use backslashes */
#define FSDB_DIR_SEPARATOR '\\'

/* time */
/* nxdk's localtime() is an empty stub that returns NULL (the Amiga's
 * battery clock read through it, and crashed the Xbox at every hard disk
 * boot); this one uses the time zone set in the Xbox dashboard. */
struct tm *amigaxbox_localtime(const time_t *t);
#define localtime amigaxbox_localtime
uint64_t plat_time_us(void);
void plat_sleep_us(uint32_t us);
static inline int usleep(unsigned int us) { plat_sleep_us(us); return 0; }

/* strings */
int strcasecmp(const char *a, const char *b);
int strncasecmp(const char *a, const char *b, size_t n);
#define random() rand()
#define srandom(s) srand(s)

int mkstemp(char *templ);

/* zlib functions left out of nxdk's Z_SOLO build */
typedef struct gzFile_s *gzFile;
gzFile  gzopen(const char *path, const char *mode);
int     gzread(gzFile g, voidp buf, unsigned len);
z_off_t gzseek(gzFile g, z_off_t off, int whence);
z_off_t gztell(gzFile g);
int     gzrewind(gzFile g);
int     gzeof(gzFile g);
int     gzclose(gzFile g);
int compress2(Bytef *dest, uLongf *destLen, const Bytef *source, uLong sourceLen, int level);
int uncompress(Bytef *dest, uLongf *destLen, const Bytef *source, uLong sourceLen);

#ifdef __cplusplus
}
#endif
#endif
