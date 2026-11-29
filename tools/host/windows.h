/* Host stand-in for the Win32 file API used by library.c (maps \ to /). */
#pragma once
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <dirent.h>
#include <sys/stat.h>
typedef void *HANDLE; typedef uint32_t DWORD; typedef int BOOL;
#define INVALID_HANDLE_VALUE ((HANDLE)0)
#define FILE_ATTRIBUTE_DIRECTORY 0x10
typedef struct { DWORD dwFileAttributes; DWORD nFileSizeLow; char cFileName[260]; } WIN32_FIND_DATAA;
typedef struct { DIR *d; char dir[512]; } host_find;
static void host_path(char *out, const char *in) { strcpy(out, in); for (char *p = out; *p; p++) if (*p == '\\') *p = '/'; }
static BOOL FindNextFileA(HANDLE h, WIN32_FIND_DATAA *fd) {
  host_find *f = h; struct dirent *e = readdir(f->d); if (!e) return 0;
  char full[1024]; struct stat st; snprintf(full, sizeof full, "%s/%s", f->dir, e->d_name); stat(full, &st);
  strcpy(fd->cFileName, e->d_name); fd->dwFileAttributes = S_ISDIR(st.st_mode) ? FILE_ATTRIBUTE_DIRECTORY : 0;
  fd->nFileSizeLow = (DWORD)st.st_size; return 1; }
static HANDLE FindFirstFileA(const char *pat, WIN32_FIND_DATAA *fd) {
  host_find *f = calloc(1, sizeof *f); host_path(f->dir, pat); char *s = strrchr(f->dir, '/'); if (s) *s = 0;
  f->d = opendir(f->dir); if (!f->d) { free(f); return 0; }
  if (!FindNextFileA(f, fd)) return 0;
  return f; }
static void FindClose(HANDLE h) { host_find *f = h; closedir(f->d); free(f); }
static FILE *host_fopen(const char *p, const char *m) { char q[1024]; host_path(q, p); return fopen(q, m); }
#define fopen host_fopen
#define INVALID_FILE_ATTRIBUTES ((DWORD)-1)
static DWORD GetFileAttributesA(const char *p) { char q[1024]; struct stat st; host_path(q, p); return stat(q, &st) ? INVALID_FILE_ATTRIBUTES : (S_ISDIR(st.st_mode) ? FILE_ATTRIBUTE_DIRECTORY : 0); }
