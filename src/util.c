#include "util.h"
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <ctype.h>

static uint32_t crc_table[256];
static bool crc_ready;

uint32_t crc32_update(uint32_t crc, const void *data, size_t len)
{
    if (!crc_ready) {
        for (uint32_t i = 0; i < 256; i++) {
            uint32_t c = i;
            for (int k = 0; k < 8; k++)
                c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            crc_table[i] = c;
        }
        crc_ready = true;
    }
    const uint8_t *p = data;
    crc = ~crc;
    while (len--)
        crc = crc_table[(crc ^ *p++) & 0xFF] ^ (crc >> 8);
    return ~crc;
}

int str_icmp(const char *a, const char *b)
{
    for (;; a++, b++) {
        int ca = tolower((unsigned char)*a), cb = tolower((unsigned char)*b);
        if (ca != cb || !ca) return ca - cb;
    }
}

int str_icmp_n(const char *a, const char *b, size_t n)
{
    for (; n; n--, a++, b++) {
        int ca = tolower((unsigned char)*a), cb = tolower((unsigned char)*b);
        if (ca != cb || !ca) return ca - cb;
    }
    return 0;
}

bool ends_with_i(const char *s, const char *suffix)
{
    size_t ls = strlen(s), lx = strlen(suffix);
    return ls >= lx && str_icmp(s + ls - lx, suffix) == 0;
}

void str_copy(char *dst, size_t dst_size, const char *src)
{
    if (!dst_size) return;
    size_t n = strlen(src);
    if (n >= dst_size) n = dst_size - 1;
    memcpy(dst, src, n);
    dst[n] = 0;
}

void trim(char *s)
{
    char *p = s;
    while (*p == ' ' || *p == '\t') p++;
    if (p != s) memmove(s, p, strlen(p) + 1);
    size_t n = strlen(s);
    while (n && (s[n - 1] == ' ' || s[n - 1] == '\t' || s[n - 1] == '\r' || s[n - 1] == '\n'))
        s[--n] = 0;
}

#ifdef NXDK
/* On the Xbox, written lines sit in the disk cache until something forces
 * them out, and they are lost when the console locks up and is switched off.
 * So every line goes straight to the file and is flushed to the disk. */
#include <windows.h>
#include <xboxkrnl/xboxkrnl.h>

static HANDLE log_h = INVALID_HANDLE_VALUE;
static CRITICAL_SECTION log_cs;
static DWORD last_flush;

void log_open(const char *path)
{
    InitializeCriticalSection(&log_cs);
    /* Add to the end of the log, so a crash report from the last run is still
     * there after the game list starts again; start afresh once it gets big. */
    log_h = CreateFileA(path, GENERIC_WRITE, FILE_SHARE_READ, NULL, OPEN_ALWAYS,
                        FILE_ATTRIBUTE_NORMAL, NULL);
    if (log_h == INVALID_HANDLE_VALUE) return;
    DWORD size = GetFileSize(log_h, NULL);
    if (size == INVALID_FILE_SIZE || size > 256 * 1024) {
        SetFilePointer(log_h, 0, NULL, FILE_BEGIN);
        SetEndOfFile(log_h);
    } else {
        SetFilePointer(log_h, 0, NULL, FILE_END);
        if (size) {
            DWORD done;
            WriteFile(log_h, "\r\n", 2, &done, NULL);
        }
    }
}

void log_vprintf(const char *fmt, va_list ap)
{
    if (log_h == INVALID_HANDLE_VALUE) return;
    char buf[512];
    int n = vsnprintf(buf, sizeof buf - 2, fmt, ap);
    if (n < 0) return;
    if (n > (int)sizeof buf - 3) n = sizeof buf - 3;
    buf[n++] = '\r';
    buf[n++] = '\n';
    EnterCriticalSection(&log_cs);
    DWORD done;
    WriteFile(log_h, buf, (DWORD)n, &done, NULL);
    /* forcing every line to disk stalled the emulator (a Workbench boot
     * logs hundreds of lines), so at most once a second, and on a crash */
    DWORD now = GetTickCount();
    if (now - last_flush >= 1000) {
        IO_STATUS_BLOCK io;
        NtFlushBuffersFile(log_h, &io);
        last_flush = now;
    }
    LeaveCriticalSection(&log_cs);
}

void log_flush(void)
{
    if (log_h == INVALID_HANDLE_VALUE) return;
    IO_STATUS_BLOCK io;
    NtFlushBuffersFile(log_h, &io);
    last_flush = GetTickCount();
}

void log_close(void)
{
    if (log_h != INVALID_HANDLE_VALUE) CloseHandle(log_h);
    log_h = INVALID_HANDLE_VALUE;
}
#else
static FILE *log_file;

void log_open(const char *path)
{
    log_file = fopen(path, "w");
}

void log_vprintf(const char *fmt, va_list ap)
{
    if (!log_file) return;
    vfprintf(log_file, fmt, ap);
    fputs("\r\n", log_file);
    fflush(log_file);
}

void log_flush(void)
{
    if (log_file) fflush(log_file);
}

void log_close(void)
{
    if (log_file) fclose(log_file);
    log_file = NULL;
}
#endif

void log_printf(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    log_vprintf(fmt, ap);
    va_end(ap);
}
