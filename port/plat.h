/* What the emulator glue needs from the machine it runs on.
 * plat_xbox.c implements it for the Xbox, plat_host.c for a PC test build. */
#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

/* Switches the display to the emulator's 16-bit (RGB565) mode; pal: PAL
 * 50 Hz output even on an NTSC console (until the game list starts again). */
void plat_video_start(int pal);
void plat_video_set_pal(int pal);
/* PAL 50 Hz as 576 lines (the kernel's 640x576 PAL mode, every Amiga line
 * exactly two TV lines) or 480 lines (the encoder fits them to the TV).
 * Takes effect at the next plat_video_start / plat_video_set_pal. */
void plat_video_set_pal_lines(int lines);
/* TV lines the picture can use now: 240, or 288 in PAL 576-line mode */
int  plat_screen_lines(void);
int  plat_video_is_pal(void);
int  plat_video_pal_possible(void);
/* Shows one Amiga frame: h picture lines of w (320 or 640) pixels, as
 * `lines` lines on the TV, each doubled (see screen.c). */
void plat_present(const uint16_t *pixels, int w, int h, int pitch_bytes, int lines);
void plat_video_stop(void);

enum {
    PAD_A = 1 << 0, PAD_B = 1 << 1, PAD_X = 1 << 2, PAD_Y = 1 << 3,
    PAD_BLACK = 1 << 4, PAD_WHITE = 1 << 5,
    PAD_START = 1 << 6, PAD_BACK = 1 << 7,
    PAD_LSTICK = 1 << 8, PAD_RSTICK = 1 << 9,
    PAD_UP = 1 << 10, PAD_DOWN = 1 << 11, PAD_LEFT = 1 << 12, PAD_RIGHT = 1 << 13,
};

typedef struct {
    int      connected;
    int      port;              /* 1-4 */
    uint32_t buttons;           /* PAD_* */
    int      lx, ly, rx, ry;    /* -32768..32767 */
    int      lt, rt;            /* 0..32767 */
} plat_pad;

/* Fills pads[0..3]; connected pads come first. Returns how many are connected. */
int  plat_read_pads(plat_pad pads[4]);

uint64_t plat_time_us(void);
void plat_sleep_us(uint32_t us);

/* Leaves the emulator and goes back to the game list. Does not return. */
void plat_back_to_menu(void);

void plat_log(const char *fmt, ...);

/* Runs fn(arg). If it crashes (bad memory access and so on), the crash is
 * written to the log, crash_info() is called to add the emulator's state,
 * and -1 is returned instead of the whole Xbox locking up. */
typedef void (*plat_fn)(void *arg);
int plat_guarded(const char *where, plat_fn fn, void *arg, void (*crash_info)(void));

#ifdef __cplusplus
}
#endif
