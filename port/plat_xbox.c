/* Xbox version of the platform layer: 16-bit video straight into the frame
 * buffer, controllers through SDL, timing from the performance counter. */
#include "plat.h"
#include <hal/video.h>
#include <hal/xbox.h>
#include <windows.h>
#include <excpt.h>
#include <xboxkrnl/xboxkrnl.h>
#include <SDL.h>
#include <stdarg.h>
#include <string.h>
#include "../src/util.h"
#include "screen.h"

#define FB_W 640
#define FB_H_MAX 576

static int video_on, pal_on, normal_refresh;
static int pal_lines = 576;           /* PAL 50 Hz as 576 or 480 lines */
static int fb_h = 480;                /* lines of the current mode */
static uint8_t *menu_fb;              /* the frame buffer nxdk set up */
static uint8_t *bufs[3];              /* ours: drawn into in turn, shown when done */
static int next_buf;

/* Shows a frame buffer: the display chip takes its physical address (the
 * mapped address from MmAllocateContiguousMemoryEx would trip nxdk's assert) */
static void show_fb(uint8_t *fb)
{
    XVideoSetFB((unsigned char *)MmGetPhysicalAddress(fb));
}

/* in nxdk's hal (video.c) but not in its header: sets a mode by its kernel
 * mode number, without XVideoSetMode's check of the console's region */
void XVideoInit(DWORD dwMode, int width, int height, int bpp);

/* The kernel's PAL 50 Hz mode for the AV cable in use, or 0 if the cable
 * can't do PAL (VGA). 640x480 modes are in nxdk's table; the 640x576 ones
 * (the same kernel tables the XDK used for 720x576 PAL games) are from
 * Cxbx-Reloaded's list of the kernel's AV modes. */
static DWORD pal50_mode(int lines)
{
    int l576 = lines == 576;
    switch (XVideoGetEncoderSettings() & VIDEO_ADAPTER_MASK) {
    case AV_PACK_SCART:    return l576 ? 0x60050509 : 0x60030307;     /* RGB */
    case AV_PACK_HDTV:     return l576 ? 0x48050516 : 0x48030314;     /* component, 576i/480i timing */
    case AV_PACK_STANDARD:
    case AV_PACK_SVIDEO:
    case AV_PACK_RFU:      return l576 ? 0x44050509 : 0x44030307;
    default:               return 0;
    }
}

static void set_mode(int pal)
{
    if (pal && pal50_mode(pal_lines)) {
        /* PAL 50 Hz only while the emulator runs: nothing is written to the
         * EEPROM, the game list sets the console's own mode again */
        fb_h = pal_lines;
        XVideoInit(pal50_mode(fb_h), FB_W, fb_h, 16);
        pal_on = 1;
    } else {
        fb_h = 480;
        if (!XVideoSetMode(FB_W, fb_h, 16, normal_refresh))
            XVideoSetMode(FB_W, fb_h, 16, REFRESH_DEFAULT);
        pal_on = 0;
    }
    screen_set_height(fb_h);
    /* every Amiga line is doubled, so the encoder's flicker filter (level 5
     * by default) would only blur it */
    XVideoSetFlickerFilter(0);
    XVideoSetSoftenFilter(FALSE);
    menu_fb = XVideoGetFB();
    memset(menu_fb, 0, FB_W * fb_h * 2);
}

int plat_video_pal_possible(void) { return pal50_mode(480) != 0; }
int plat_video_is_pal(void) { return pal_on; }
void plat_video_set_pal_lines(int lines) { pal_lines = lines == 480 ? 480 : 576; }
int plat_screen_lines(void) { return fb_h / 2; }

void plat_video_set_pal(int pal)
{
    if (!video_on) return;
    set_mode(pal);
    if (pal_on) log_printf("emu video: PAL 50 Hz, %d lines (mode %08lX)", fb_h, (unsigned long)pal50_mode(fb_h));
    else log_printf("emu video: back to the console's own mode (%d Hz)", normal_refresh);
}

void plat_video_start(int pal)
{
    if (video_on) return;
    normal_refresh = XVideoGetMode().refresh;   /* the game list's 50 or 60 Hz */
    set_mode(pal);
    for (int i = 0; i < 3; i++) {
        bufs[i] = MmAllocateContiguousMemoryEx(FB_W * FB_H_MAX * 2, 0, 0x7FFFFFFF, 0x1000,
                                               PAGE_READWRITE | PAGE_WRITECOMBINE);
        if (!bufs[i]) {                  /* not enough memory: draw straight to the screen */
            for (int j = 0; j < i; j++) MmFreeContiguousMemory(bufs[j]);
            memset(bufs, 0, sizeof bufs);
            break;
        }
        memset(bufs[i], 0, FB_W * FB_H_MAX * 2);
    }
    log_printf("emu video: 640x%d 16 bpp, %s, %s, flicker filter off", fb_h,
               pal_on ? "PAL 50 Hz" : normal_refresh == 50 ? "50 Hz" : "60 Hz", bufs[0] ? "3 buffers" : "1 buffer");
    video_on = 1;
}

void plat_video_stop(void)
{
    if (!video_on) return;
    memset(menu_fb, 0, FB_W * fb_h * 2);
    show_fb(menu_fb);
    video_on = 0;
}

void plat_present(const uint16_t *pixels, int w, int h, int pitch, int lines)
{
    if (!video_on) plat_video_start(0);
    uint8_t *dst = bufs[0] ? bufs[next_buf] : menu_fb;
    screen_render(dst, FB_W * 2, pixels, w, h, pitch, lines);
    if (bufs[0]) {
        asm __volatile__("sfence");
        show_fb(dst);                    /* the display picks it up at its next frame */
        next_buf = (next_buf + 1) % 3;
    }
}

/* ------------------------------------------------------------ pads */

static SDL_GameController *ctl[4];

static void open_pads(void)
{
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        if (e.type == SDL_CONTROLLERDEVICEADDED) {
            SDL_GameController *c = SDL_GameControllerOpen(e.cdevice.which);
            for (int i = 0; c && i < 4; i++) if (!ctl[i] || ctl[i] == c) { ctl[i] = c; break; }
        } else if (e.type == SDL_CONTROLLERDEVICEREMOVED) {
            for (int i = 0; i < 4; i++)
                if (ctl[i] && SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(ctl[i])) == e.cdevice.which) {
                    SDL_GameControllerClose(ctl[i]);
                    ctl[i] = NULL;
                }
        }
    }
    static int scanned;
    if (!scanned) {      /* pads opened by the menu before the emulator started */
        scanned = 1;
        for (int j = 0; j < SDL_NumJoysticks(); j++) {
            if (!SDL_IsGameController(j)) continue;
            SDL_GameController *c = SDL_GameControllerOpen(j);
            int known = 0;
            for (int i = 0; i < 4; i++) if (ctl[i] == c) known = 1;
            for (int i = 0; c && !known && i < 4; i++) if (!ctl[i]) { ctl[i] = c; break; }
        }
    }
}

int plat_read_pads(plat_pad pads[4])
{
    open_pads();
    SDL_GameControllerUpdate();
    memset(pads, 0, sizeof(plat_pad) * 4);
    int n = 0;
    /* lowest port first, so "pad 1" is whichever port has a pad in it */
    for (int port = 1; port <= 4 && n < 4; port++) {
        for (int i = 0; i < 4; i++) {
            SDL_GameController *c = ctl[i];
            if (!c || SDL_GameControllerGetPlayerIndex(c) != port) continue;
            plat_pad *p = &pads[n++];
            p->connected = 1;
            p->port = port;
            static const struct { SDL_GameControllerButton b; uint32_t bit; } map[] = {
                {SDL_CONTROLLER_BUTTON_A, PAD_A}, {SDL_CONTROLLER_BUTTON_B, PAD_B},
                {SDL_CONTROLLER_BUTTON_X, PAD_X}, {SDL_CONTROLLER_BUTTON_Y, PAD_Y},
                {SDL_CONTROLLER_BUTTON_LEFTSHOULDER, PAD_WHITE}, {SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, PAD_BLACK},
                {SDL_CONTROLLER_BUTTON_START, PAD_START}, {SDL_CONTROLLER_BUTTON_BACK, PAD_BACK},
                {SDL_CONTROLLER_BUTTON_LEFTSTICK, PAD_LSTICK}, {SDL_CONTROLLER_BUTTON_RIGHTSTICK, PAD_RSTICK},
                {SDL_CONTROLLER_BUTTON_DPAD_UP, PAD_UP}, {SDL_CONTROLLER_BUTTON_DPAD_DOWN, PAD_DOWN},
                {SDL_CONTROLLER_BUTTON_DPAD_LEFT, PAD_LEFT}, {SDL_CONTROLLER_BUTTON_DPAD_RIGHT, PAD_RIGHT},
            };
            for (size_t k = 0; k < sizeof map / sizeof map[0]; k++)
                if (SDL_GameControllerGetButton(c, map[k].b)) p->buttons |= map[k].bit;
            p->lx = SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_LEFTX);
            p->ly = SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_LEFTY);
            p->rx = SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_RIGHTX);
            p->ry = SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_RIGHTY);
            p->lt = SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_TRIGGERLEFT);
            p->rt = SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_TRIGGERRIGHT);
        }
    }
    return n;
}

/* ------------------------------------------------------------ time, exit, log */

uint64_t plat_time_us(void)
{
    static uint64_t per_us;
    if (!per_us) {
        per_us = SDL_GetPerformanceFrequency() / 1000000u;
        if (!per_us) per_us = 1;
    }
    return SDL_GetPerformanceCounter() / per_us;
}

void plat_sleep_us(uint32_t us)
{
    uint64_t end = plat_time_us() + us;
    if (us >= 2000) SDL_Delay((us - 1000) / 1000);   /* sleep most of it ... */
    while (plat_time_us() < end) {}                  /* ... and wait out the rest */
}

void plat_back_to_menu(void)
{
    plat_video_stop();
    /* Relaunch this XBE by its full device path: "D:\default.xbe" goes to
     * the kernel as \??\D:, a link that only exists while this program runs,
     * and if the kernel can't follow it the console reboots to the dashboard. */
    char path[MAX_PATH];
    int n = XeImageFileName->Length < sizeof path - 1 ? XeImageFileName->Length : (int)sizeof path - 1;
    memcpy(path, XeImageFileName->Buffer, n);
    path[n] = 0;
    log_printf("emu: back to the game list (%s)", path);
    log_close();
    if (n && !memcmp(path, "\\Device\\", 8)) XLaunchXBE(path);
    XLaunchXBE("D:\\default.xbe");     /* only gets here if that didn't work */
    XReboot();
}

void plat_log(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    log_vprintf(fmt, ap);
    va_end(ap);
}

/* ------------------------------------------------------------ crash catcher */

static void log_crash(EXCEPTION_POINTERS *ep, const char *where)
{
    EXCEPTION_RECORD *r = ep->ExceptionRecord;
    CONTEXT *c = ep->ContextRecord;
    log_printf("CRASH in %s: exception %08lX at %08lX, info %08lX %08lX", where,
               (unsigned long)r->ExceptionCode, (unsigned long)r->ExceptionAddress,
               r->NumberParameters > 0 ? (unsigned long)r->ExceptionInformation[0] : 0ul,
               r->NumberParameters > 1 ? (unsigned long)r->ExceptionInformation[1] : 0ul);
    log_printf("  eax %08lX ebx %08lX ecx %08lX edx %08lX esi %08lX edi %08lX",
               c->Eax, c->Ebx, c->Ecx, c->Edx, c->Esi, c->Edi);
    log_printf("  eip %08lX esp %08lX ebp %08lX eflags %08lX", c->Eip, c->Esp, c->Ebp, c->EFlags);

    PKTHREAD t = KeGetCurrentThread();
    DWORD lo = (DWORD)t->StackLimit, hi = (DWORD)t->StackBase;
    log_printf("  stack %08lX-%08lX", lo, hi);
    /* raw stack words, to find return addresses */
    DWORD sp = c->Esp & ~3u;
    for (int row = 0; row < 8 && sp >= lo && sp + 32 <= hi; row++, sp += 32) {
        const DWORD *w = (const DWORD *)sp;
        log_printf("  %08lX: %08lX %08lX %08lX %08lX %08lX %08lX %08lX %08lX",
                   sp, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7]);
    }
    /* frame pointer chain */
    DWORD bp = c->Ebp;
    for (int i = 0; i < 16 && bp >= lo && bp + 8 <= hi && !(bp & 3); i++) {
        const DWORD *f = (const DWORD *)bp;
        log_printf("  frame %2d: ebp %08lX return %08lX", i, bp, f[1]);
        if (f[0] <= bp) break;
        bp = f[0];
    }
}

static LONG crash_filter(EXCEPTION_POINTERS *ep, const char *where, void (*crash_info)(void))
{
    static volatile LONG busy;
    if (InterlockedExchange(&busy, 1) == 0) {   /* one report at a time */
        log_crash(ep, where);
        if (crash_info) crash_info();
        log_flush();
        busy = 0;
    }
    return EXCEPTION_EXECUTE_HANDLER;
}

/* separate function, so the faulting code is always a call from the __try */
static __attribute__((noinline)) void guarded_body(plat_fn fn, void *arg) { fn(arg); }

int plat_guarded(const char *where, plat_fn fn, void *arg, void (*crash_info)(void))
{
    __try {
        guarded_body(fn, arg);
    } __except (crash_filter(GetExceptionInformation(), where, crash_info)) {
        return -1;
    }
    return 0;
}
