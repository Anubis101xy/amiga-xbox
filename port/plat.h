/* What the emulator glue needs from the machine it runs on.
 * plat_xbox.c implements it for the Xbox, plat_host.c for a PC test build. */
#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

/* Switches the display to the emulator's 16-bit (RGB565) mode. */
void plat_video_start(void);
/* Shows one Amiga frame: w is 320 or 640, h is how many picture lines to fit
 * on the 480-line screen (see plat_source_line). */
void plat_present(const uint16_t *pixels, int w, int h, int pitch_bytes);

/* Which of h picture lines goes on screen line y (0-479), or -1 for none:
 * up to 240 lines are shown doubled (sharp) and centred, more are scaled
 * down to fit, each screen line taking the picture line under its middle. */
static inline int plat_source_line(int y, int h)
{
    if (h <= 240) {
        int top = 240 - h;
        return (y < top || y >= top + 2 * h) ? -1 : (y - top) / 2;
    }
    if (h > 480) h = 480;
    return ((2 * y + 1) * h) / 960;
}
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
