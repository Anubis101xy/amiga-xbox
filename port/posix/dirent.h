/* amiga-xbox: directory listing on top of FindFirstFile, see port/compat.c */
#pragma once
#include <sys/types.h>
#ifdef __cplusplus
extern "C" {
#endif
struct dirent { ino_t d_ino; char d_name[256]; };
typedef struct xbox_DIR DIR;
DIR *opendir(const char *path);
struct dirent *readdir(DIR *d);
int closedir(DIR *d);
void rewinddir(DIR *d);
#ifdef __cplusplus
}
#endif
