#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

#ifndef MAX_PATH
#define MAX_PATH 260
#endif

uint32_t crc32_update(uint32_t crc, const void *data, size_t len);
int      str_icmp(const char *a, const char *b);
bool     ends_with_i(const char *s, const char *suffix);
void     str_copy(char *dst, size_t dst_size, const char *src);
void     trim(char *s);

void log_open(const char *path);
void log_printf(const char *fmt, ...);
void log_close(void);
