/* PC test version of the platform layer: no window, frames are saved as
 * PPM images. Used to check that the core boots before trying it on the Xbox.
 *
 * Environment:
 *   AMIGA_DUMP=50,500,1500   frame numbers to save as frame_NNNNN.ppm
 *   AMIGA_FRAMES=2000        stop after this many frames
 *   AMIGA_OUT=/tmp/out       folder for the images
 *   AMIGA_PRESS=600:A,700:START   press a pad button for 5 frames at a frame
 *   (A B X Y START BACK UP DOWN LEFT RIGHT WHITE BLACK) */
#include "plat.h"
#include "screen.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <time.h>
#include <unistd.h>

static unsigned long frame;
static uint32_t screen[640 * 576];

static int host_pal, host_pal_lines = 576, host_h = 480;
static void host_mode(int pal) { host_pal = pal; host_h = pal ? host_pal_lines : 480; screen_set_height(host_h); }
void plat_video_start(int pal) { host_mode(pal); }
void plat_video_set_pal(int pal) { host_mode(pal); }
void plat_video_set_pal_lines(int lines) { host_pal_lines = lines == 480 ? 480 : 576; }
int  plat_screen_lines(void) { return host_h / 2; }
int  plat_video_is_pal(void) { return host_pal; }
int  plat_video_pal_possible(void) { return 1; }
void plat_video_stop(void) {}

static int listed(const char *env, unsigned long n)
{
    const char *s = getenv(env);
    while (s && *s) {
        if (strtoul(s, NULL, 10) == n) return 1;
        s = strchr(s, ',');
        if (s) s++;
    }
    return 0;
}

static unsigned long reads_since_frame;   /* pads read with no new frame: time passing */

void plat_present(const uint16_t *pixels, int w, int h, int pitch, int lines)
{
    frame++;
    reads_since_frame = 0;
    static uint16_t fb[640 * 576];
    screen_render((uint8_t *)fb, 640 * 2, pixels, w, h, pitch, lines);   /* same as the Xbox */
    for (int i = 0; i < 640 * host_h; i++) {
        uint16_t p = fb[i];
        screen[i] = ((p >> 11) & 31) << 19 | ((p >> 5) & 63) << 10 | (p & 31) << 3;
    }
    if (listed("AMIGA_DUMP", frame)) {
        char path[512];
        snprintf(path, sizeof path, "%s/frame_%05lu.ppm", getenv("AMIGA_OUT") ? getenv("AMIGA_OUT") : ".", frame);
        FILE *f = fopen(path, "wb");
        fprintf(f, "P6\n640 %d\n255\n", host_h);
        for (int i = 0; i < 640 * host_h; i++) {
            unsigned char rgb[3] = {(unsigned char)(screen[i] >> 16), (unsigned char)(screen[i] >> 8), (unsigned char)screen[i]};
            fwrite(rgb, 1, 3, f);
        }
        fclose(f);
        fprintf(stderr, "[host] saved %s\n", path);
    }
    const char *max = getenv("AMIGA_FRAMES");
    if (max && frame >= strtoul(max, NULL, 10)) {
        fprintf(stderr, "[host] stopping after %lu frames\n", frame);
        exit(0);
    }
}

int plat_read_pads(plat_pad pads[4])
{
    memset(pads, 0, sizeof(plat_pad) * 4);
    pads[0].connected = 1;
    pads[0].port = 1;
    const char *s = getenv("AMIGA_PRESS");
    /* a loop waiting for a button to be let go reads the pads without
     * showing frames: count every two reads as a frame there */
    unsigned long now = frame + reads_since_frame++ / 2;
    while (s && *s) {
        unsigned long at = strtoul(s, NULL, 10);
        const char *name = strchr(s, ':');
        if (!name) break;
        name++;
        if (now >= at && now < at + 5) {
            static const struct { const char *n; uint32_t b; } names[] = {
                {"A", PAD_A}, {"B", PAD_B}, {"X", PAD_X}, {"Y", PAD_Y}, {"START", PAD_START}, {"BACK", PAD_BACK},
                {"UP", PAD_UP}, {"DOWN", PAD_DOWN}, {"LEFT", PAD_LEFT}, {"RIGHT", PAD_RIGHT},
                {"WHITE", PAD_WHITE}, {"BLACK", PAD_BLACK}, {"L3", PAD_LSTICK}, {"R3", PAD_RSTICK}};
            size_t len = strcspn(name, ",");
            for (size_t k = 0; k < sizeof names / sizeof names[0]; k++)
                if (strlen(names[k].n) == len && !strncmp(name, names[k].n, len)) pads[0].buttons |= names[k].b;
        }
        s = strchr(s, ',');
        if (s) s++;
    }
    return 1;
}

uint64_t plat_time_us(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000u + ts.tv_nsec / 1000;
}

void plat_sleep_us(uint32_t us)
{
    /* run as fast as possible unless AMIGA_REALTIME is set */
    if (getenv("AMIGA_REALTIME")) usleep(us);
}

void plat_back_to_menu(void)
{
    fprintf(stderr, "[host] back to menu\n");
    exit(0);
}

void plat_log(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    fprintf(stderr, "[emu] ");
    vfprintf(stderr, fmt, ap);
    fputc('\n', stderr);
    va_end(ap);
}

/* No crash catcher on the PC: a crash there goes to the debugger. */
int plat_guarded(const char *where, plat_fn fn, void *arg, void (*crash_info)(void))
{
    (void)where; (void)crash_info;
    fn(arg);
    return 0;
}
