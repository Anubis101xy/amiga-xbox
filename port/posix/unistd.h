/* amiga-xbox: replaces nxdk's (empty) unistd.h for the core */
#pragma once
#include <sys/types.h>
#ifdef __cplusplus
extern "C" {
#endif
#define F_OK 0
#define R_OK 4
#define W_OK 2
#define X_OK 1
#ifndef SEEK_SET
#define SEEK_SET 0
#define SEEK_CUR 1
#define SEEK_END 2
#endif
int     close(int fd);
ssize_t read(int fd, void *buf, size_t n);
ssize_t write(int fd, const void *buf, size_t n);
off_t   lseek(int fd, off_t off, int whence);
int     unlink(const char *path);
int     rmdir(const char *path);
int     access(const char *path, int mode);
char   *getcwd(char *buf, size_t size);
int     chdir(const char *path);
int     ftruncate(int fd, off_t len);
int     truncate(const char *path, off_t len);
int     fsync(int fd);
#ifdef __cplusplus
}
#endif
