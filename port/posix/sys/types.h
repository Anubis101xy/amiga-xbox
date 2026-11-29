/* amiga-xbox: minimal POSIX types for the core (nxdk has none) */
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <time.h>
typedef int32_t  off_t;
typedef int32_t  ssize_t;
typedef uint32_t mode_t;
typedef uint32_t ino_t;
typedef uint32_t dev_t;
typedef uint32_t uid_t;
typedef uint32_t gid_t;
typedef uint32_t nlink_t;
typedef int32_t  pid_t;
