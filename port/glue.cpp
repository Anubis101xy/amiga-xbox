/* The front-end functions and settings the UAE4All2 core expects, written for
 * Amiga Xbox. Replaces the core's original sdlgfx.cpp, gui.cpp, od-joy.cpp,
 * gp2x.cpp and menu_config.cpp. */
#include "sysconfig.h"
#include "sysdeps.h"
#include <math.h>
#include <stdlib.h>
#include "config.h"
#include "uae.h"
#include "options.h"
#include "memory-uae.h"
#include "custom.h"
#include "xwin.h"
#include "drawing.h"
#include "events.h"
#include "disk.h"
#include "autoconf.h"
#include "sound.h"
#include "gui.h"
#include "keybuf.h"
#include "keyboard.h"
#include "joystick.h"
#include "blitter.h"
#include "zfile.h"
#include "savestate.h"
#include "m68k/m68k_intrf.h"
#include "menu.h"          /* M68000, M68020 */
#include "SDL.h"

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdarg.h>

#include "emu.h"
#include "plat.h"
#include "screen.h"
#include "osd.h"
#include "vkbd.h"

extern void real_main(int argc, char **argv);
extern int moveY;                    /* drawing.cpp: first line drawn, from the top */
static int screen_sharp, screen_lines = 228, screen_shift;   /* picture on the TV, see present() */
static int rest_rx, rest_ry, rest_known, still_frames, last_rx, last_ry;  /* stick mouse, see stick_mouse() */

/* ------------------------------------------------------------ settings */

static emu_config cfg;
int amigaxbox_trace;                 /* autoconf.cpp / hardfile.cpp: start-up trace */
static int cur_disk;                 /* which of cfg.disks is in DF0: */

char launchDir[300] = "D:";
char uae4all_image_file0[256], uae4all_image_file1[256], uae4all_image_file2[256], uae4all_image_file3[256];
char uae4all_hard_dir[256];

int mainMenu_CPU_speed = 0;
int mainMenu_autosave = 0;
int mainMenu_displayHires = 0;
int mainMenu_displayedLines = 240;
int mainMenu_drives = 1;
int mainMenu_floppyspeed = 100;
int mainMenu_mouseEmulation = 1;
int mainMenu_ntsc = 0;
int mainMenu_showStatus = 0;
int mainMenu_soundStereo = 1;
int mainMenu_soundStereoSep = 2;
int mainMenu_spriteCollisions = 0;
int visibleAreaWidth = 320;

int prefs_gfx_framerate = 0, changed_gfx_framerate = 0;
int drawfinished = 0;
int fcounter = 0;
int mouseMoving = 0;
SDL_Surface *prSDLScreen = NULL;
SDL_Surface *current_screenshot = NULL;
char *gfx_mem = NULL;
unsigned gfx_rowbytes = 0;

static int mounted_units;

void reset_hdConf(void)
{
    for (int i = 0; i < mounted_units; i++)
        kill_filesys_unit(currprefs.mountinfo, 0);
    mounted_units = 0;
    for (int i = 0; i < cfg.nhard; i++) {
        static char path[4][EMU_PATH];
        strcpy(path[i], cfg.hard[i]);
        FILE *f = fopen(path[i], "rb");
        long size = 0;
        if (f) { fseek(f, 0, SEEK_END); size = ftell(f); fclose(f); }
        /* Same geometry rule as the core's own config code: the image is
         * addressed as 32 sectors x surfaces x cylinders, 2 reserved blocks. */
        unsigned long usize = (unsigned long)size;
        int surfaces = usize >= 2147483648UL ? 4 : usize >= 1073741824UL ? 2 : 1;
        char *err = add_filesys_unit(currprefs.mountinfo, NULL, path[i], 0, 32, surfaces, 2, 512);
        plat_log("hd%d: %s, %ld bytes, %d surfaces%s%s", i, path[i], size, surfaces, err ? " - " : "", err ? err : "");
        if (!err) mounted_units++;
    }
    /* folders as drives (the core's directory file system), after the
     * hard drives so they never become the boot drive: a WHDLoad game
     * unpacked from its .lha as Game:, then the Sandbox */
    if (cfg.game_dir[0] && mounted_units < 4) {
        static char dir[EMU_PATH];
        strcpy(dir, cfg.game_dir);
        char *err = add_filesys_unit(currprefs.mountinfo, (char *)"Game", dir, 0, 0, 0, 0, 0);
        plat_log("folder: %s as Game:%s%s", dir, err ? " - " : "", err ? err : "");
        if (!err) mounted_units++;
    }
    if (cfg.whd_games_dir[0] && mounted_units < 4) {
        static char dir[EMU_PATH];
        strcpy(dir, cfg.whd_games_dir);
        char *err = add_filesys_unit(currprefs.mountinfo, (char *)"WHDGames", dir, 0, 0, 0, 0, 0);
        plat_log("folder: %s as WHDGames:%s%s", dir, err ? " - " : "", err ? err : "");
        if (!err) mounted_units++;
    }
    if (cfg.shared_dir[0] && mounted_units < 4) {
        static char dir[EMU_PATH], name[32];
        strcpy(dir, cfg.shared_dir);
        strcpy(name, cfg.shared_name[0] ? cfg.shared_name : "Sandbox");
        char *err = add_filesys_unit(currprefs.mountinfo, name, dir, 0, 0, 0, 0, 0);
        plat_log("folder: %s as %s:%s%s", dir, name, err ? " - " : "", err ? err : "");
        if (!err) mounted_units++;
    }
}

static void set_floppies(void)
{
    char *slot[4] = {uae4all_image_file0, uae4all_image_file1, uae4all_image_file2, uae4all_image_file3};
    for (int i = 0; i < 4; i++) slot[i][0] = 0;
    /* A multi-disk game gets a second drive with its next disk in it:
     * many games read disk 2 from DF1: without asking. */
    mainMenu_drives = cfg.drives >= 1 && cfg.drives <= 4 ? cfg.drives : cfg.ndisks > 1 ? 2 : 1;
    if (cfg.ndisks > 0) strcpy(uae4all_image_file0, cfg.disks[cur_disk]);
    if (cfg.ndisks > 1 && mainMenu_drives > 1) strcpy(uae4all_image_file1, cfg.disks[(cur_disk + 1) % cfg.ndisks]);
    for (int i = 0; i < 4; i++) strcpy(prefs_df[i], slot[i]);
}

/* Called by the core during start-up, after its own defaults. */
void SetDefaultMenuSettings(int general)
{
    (void)general;
    if (cfg.machine == MACHINE_A1200) {
        changed_prefs.cpu_level = M68020;
        changed_prefs.chipset_mask = CSMASK_ECS_AGNUS | CSMASK_ECS_DENISE | CSMASK_AGA;
        prefs_chipmem_size = 0x200000;          /* 2 MB chip */
        prefs_bogomem_size = 0;
    } else {
        changed_prefs.cpu_level = M68000;
        changed_prefs.chipset_mask = CSMASK_ECS_AGNUS;
        prefs_chipmem_size = 0x80000;           /* 512K chip */
        prefs_bogomem_size = 0x80000;           /* + 512K slow, like a trapdoor expansion */
    }
    if (cfg.chip_kb == 512 || cfg.chip_kb == 1024 || cfg.chip_kb == 2048) prefs_chipmem_size = cfg.chip_kb * 1024;
    if (cfg.slow_kb == 0 || cfg.slow_kb == 512) prefs_bogomem_size = cfg.slow_kb * 1024;
    if (prefs_chipmem_size > 0x80000) prefs_bogomem_size = 0;   /* slow RAM only fits beside 512K chip */
    mainMenu_floppyspeed = cfg.floppy_speed >= 100 ? cfg.floppy_speed : 100;
    int fast = cfg.fast_mb;
    changed_prefs.fastmem_size = fast >= 8 ? 0x800000 : fast >= 4 ? 0x400000 : fast >= 2 ? 0x200000 : fast >= 1 ? 0x100000 : 0;
    changed_prefs.immediate_blits = false;
    blitter_in_partial_mode = 0;

    mainMenu_CPU_speed = cfg.cpu_speed;
    mainMenu_ntsc = cfg.ntsc;
    mainMenu_displayHires = cfg.hires;
    visibleAreaWidth = cfg.hires ? 640 : 320;
    mainMenu_displayedLines = gfxHeight;   /* every line the Amiga can show; framed in present() */
    screen_sharp = cfg.picture_sharp;
    screen_lines = cfg.picture_lines >= 160 && cfg.picture_lines <= 240 ? cfg.picture_lines : 228;
    screen_shift = cfg.picture_shift;
    screen_set_offset(screen_sharp ? 0 : screen_shift);   /* fit: moves the picture in its border */
    if (cfg.mouse_deadzone < 1000 || cfg.mouse_deadzone > 24000) cfg.mouse_deadzone = 8000;
    if (cfg.mouse_speed < 10 || cfg.mouse_speed > 400) cfg.mouse_speed = 100;
    rest_known = 0;
    amigaxbox_trace = cfg.trace;
    /* audio.cpp: the A500's fixed low-pass plus the LED filter, or on an
     * A1200 only the LED filter (its fixed one is far above hearing) */
    extern int amigaxbox_sound_filter;
    amigaxbox_sound_filter = cfg.sound_filter_off ? 0 : cfg.machine == MACHINE_A1200 ? 2 : 1;
    moveY = 0;

    produce_sound = changed_produce_sound = cfg.no_sound ? 0 : 2;
    strcpy(romfile, cfg.kickstart);
    extfile[0] = 0;
    set_floppies();
    reset_hdConf();

    plat_log("machine: %s, kickstart %s, chip %uK, slow %uK, fast %uK, cpu speed x%d, %s, %s",
             cfg.machine == MACHINE_A1200 ? "A1200 (68020, AGA)" : "A500 (68000, ECS)", romfile,
             prefs_chipmem_size / 1024, prefs_bogomem_size / 1024, (unsigned)changed_prefs.fastmem_size / 1024,
             1 << cfg.cpu_speed, cfg.ntsc ? "NTSC" : "PAL", cfg.hires ? "hires" : "lores");
    plat_log("machine: %d floppy drive(s) at %d%%, pad in port %d, mouse speed %d%%, dead zone %d%s",
             mainMenu_drives, mainMenu_floppyspeed, cfg.joy_port ? 1 : 2, cfg.mouse_speed, cfg.mouse_deadzone,
             cfg.no_sound ? ", no sound" : "");
    for (int i = 0; i < cfg.ndisks; i++) plat_log("disk %d: %s", i + 1, cfg.disks[i]);
}

void loadconfig(int general) { (void)general; }

/* ------------------------------------------------------------ graphics */

int graphics_init(void);

/* The core's original menu made the screen surface before the emulator
 * started, and later start-up steps expect it, so make it here. */
int graphics_setup(void) { return graphics_init(); }

int graphics_init(void)
{
    if (prSDLScreen) SDL_FreeSurface(prSDLScreen);
    prSDLScreen = SDL_CreateRGBSurfaceWithFormat(0, visibleAreaWidth, mainMenu_displayedLines, 16,
                                                 SDL_PIXELFORMAT_RGB565);
    if (!prSDLScreen) {
        plat_log("graphics_init: %s", SDL_GetError());
        return 0;
    }
    memset(prSDLScreen->pixels, 0, prSDLScreen->h * prSDLScreen->pitch);
    InitDisplayArea(320);
    gfx_mem = (char *)prSDLScreen->pixels;
    gfx_rowbytes = prSDLScreen->pitch;

    alloc_colors64k(5, 6, 5, 11, 5, 0);           /* RGB565 */
    for (int i = 0; i < 4096; i++) xcolors[i] = xcolors[i] * 0x00010001;

    check_all_prefs();
    buttonstate[0] = buttonstate[1] = buttonstate[2] = 0;
    return 1;
}

void graphics_leave(void)
{
    if (prSDLScreen) SDL_FreeSurface(prSDLScreen);
    prSDLScreen = NULL;
}

void switch_to_hw_sdl(int first_time)
{
    (void)first_time;
    if (cfg.pal_lines != 480 && cfg.pal_lines != 576) cfg.pal_lines = 0;
    plat_video_set_pal_lines(cfg.pal_lines == 576 ? 576 : 480);
    plat_video_start(cfg.video_pal == 1);
    graphics_init();
    plat_log("core set up, starting the Amiga");
}

void gp2x_init(int argc, char **argv) { (void)argc; (void)argv; }

int lockscr(void) { return 1; }
void unlockscr(void) {}

/* ---- framing the picture on the TV
 * The core draws every line the Amiga can show (286 on PAL). Which of them
 * go on the TV follows the lines that actually have a picture (bitplane
 * DMA). Each Amiga line is always doubled (screen.c), so there are 240 lines:
 *  fit:   the picture uses picture_lines of them (228 leaves a border for TVs
 *         that cut the edges); a taller picture is shrunk to that.
 *  sharp: 240 lines exactly doubled, a taller picture is cropped, and can be
 *         moved up or down (left/right on the menu line).
 * The view grows at once when the picture gets bigger and zooms back in only
 * after the picture has been smaller for two seconds, so it doesn't jump. */
extern int amigaxbox_frame_first, amigaxbox_frame_last;
static int view_top, view_h;             /* rows of prSDLScreen on the TV (0: not framed yet) */
static int view_raw0, view_raw1;         /* the picture lines the view was made for */
static int smaller_frames;

/* TV lines for the picture: all of them in sharp mode, picture_lines (of
 * 240) in fit mode - the same share of the screen in the PAL 576-line mode,
 * where there are 288 */
static int tv_lines(void)
{
    int full = plat_screen_lines();
    if (screen_sharp) return full;
    return full == 240 ? screen_lines : (screen_lines * full / 240) & ~1;
}

/* The view for picture rows [r0, r1): tv_lines() rows around a small
 * picture; a taller one whole (fit) or cropped to 240 (sharp). */
static void ideal_view(int r0, int r1, int *top, int *h)
{
    int rows = prSDLScreen->h, n = tv_lines();
    if (screen_sharp && r1 - r0 > n) {
        r0 += (r1 - r0 - n) / 2 + screen_shift;
        r1 = r0 + n;
    }
    if (r1 - r0 < n) {
        r0 -= (n - (r1 - r0)) / 2;
        if (screen_sharp) r0 += screen_shift;
        r1 = r0 + n;
    }
    if (r0 < 0) { r1 -= r0; r0 = 0; }
    if (r1 > rows) { r0 -= r1 - rows; r1 = rows; if (r0 < 0) r0 = 0; }
    *top = r0;
    *h = r1 - r0;
}

static void set_view(int r0, int r1)
{
    view_raw0 = r0;
    view_raw1 = r1;
    ideal_view(r0, r1, &view_top, &view_h);
    smaller_frames = 0;
    static int logged;
    if (logged++ < 40)
        plat_log("picture: lines %d-%d, showing %d-%d (%d lines) on %d", r0 + minfirstline, r1 - 1 + minfirstline,
                 view_top + minfirstline, view_top + view_h - 1 + minfirstline, view_h, tv_lines());
}

static void update_view(void)
{
    int rows = prSDLScreen->h;
    if (!view_h)                         /* before any picture: the usual PAL/NTSC area */
        set_view(44 - minfirstline, (mainMenu_ntsc ? 244 : 300) - minfirstline);
    if (amigaxbox_frame_first < 0) return;        /* blank frame: keep the view */
    int p0 = amigaxbox_frame_first - minfirstline, p1 = amigaxbox_frame_last - minfirstline + 1;
    if (p0 < 0) p0 = 0;
    if (p1 > rows) p1 = rows;
    if (p1 - p0 < 16) return;
    if (p0 >= view_raw0 && p1 <= view_raw1) {
        /* inside what the view was made for: if a closer view would do,
         * zoom in after two seconds */
        int t, h;
        ideal_view(p0, p1, &t, &h);
        if (t == view_top && h == view_h) { smaller_frames = 0; return; }
        if (++smaller_frames < 100) return;
        set_view(p0, p1);
    } else {
        /* bigger or moved: grow at once, keeping what was shown before */
        set_view(p0 < view_raw0 ? p0 : view_raw0, p1 > view_raw1 ? p1 : view_raw1);
    }
}

static const uint16_t *view_pixels(void)
{
    return (const uint16_t *)((const uint8_t *)prSDLScreen->pixels + view_top * prSDLScreen->pitch);
}

static void switch_tv_signal(int to);
static unsigned long frames_shown;

/* ---- short messages over the game ("Saved to slot 1") */
static char toast_msg[40];
static int toast_frames;
static void refresh_overlay(void);

static void toast(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(toast_msg, sizeof toast_msg, fmt, ap);
    va_end(ap);
    toast_frames = 120;
    plat_log("toast: %s", toast_msg);
    refresh_overlay();
}

/* ---- on-screen keyboard (vkbd.c draws it): left stick click or the game
 * menu opens it. D-pad/left stick move, A presses the key (held while A
 * is), Shift/Ctrl/Alt/Amiga stay down until the next key, Caps Lock stays
 * until pressed again, Black moves it to the top/bottom, B closes it. The
 * mouse still works; the pad's joystick doesn't reach the game meanwhile. */
static int kb_open, kb_pressing = -1, kb_dirx, kb_diry, kb_held;
static int pad0_mute;                    /* until A and B are let go */
static unsigned char kb_down[128];

static void kb_key(int code, int up)
{
    record_key((code << 1) | (up ? 1 : 0));
    kb_down[code] = !up;
}

static void kb_release_modifiers(void)
{
    for (int c = 0x60; c <= 0x67; c++)
        if (kb_down[c] && c != VK_CAPS) kb_key(c, 1);
}

static void keyboard_show(int open)
{
    if (kb_open == open) return;
    kb_open = open;
    if (!open) {
        if (kb_pressing >= 0) kb_key(kb_pressing, 1);
        kb_pressing = -1;
        kb_release_modifiers();
        pad0_mute = 1;
    }
    kb_dirx = kb_diry = kb_held = 0;
    refresh_overlay();
    plat_log("keyboard: %s", open ? "open" : "closed");
}

static void keyboard_input(uint32_t b, uint32_t prev, int lx, int ly)
{
    int changed = 0;
    int dx = ((b & PAD_RIGHT) || lx > 16000) - ((b & PAD_LEFT) || lx < -16000);
    int dy = ((b & PAD_DOWN) || ly > 16000) - ((b & PAD_UP) || ly < -16000);
    if (dx != kb_dirx || dy != kb_diry) {          /* a new direction: move now */
        kb_dirx = dx;
        kb_diry = dy;
        kb_held = 0;
        if (dx || dy) { vkbd_move(dx, dy); changed = 1; }
    } else if ((dx || dy) && ++kb_held >= 18 && (kb_held - 18) % 4 == 0) {   /* held: repeat */
        vkbd_move(dx, dy);
        changed = 1;
    }
    if ((b & PAD_A) && !(prev & PAD_A)) {
        int code = vkbd_key();
        if (code == VK_PAGE) vkbd_page();
        else if (vkbd_is_modifier(code)) kb_key(code, kb_down[code]);   /* down / up again */
        else { kb_key(code, 0); kb_pressing = code; }
        changed = 1;
    }
    if (!(b & PAD_A) && kb_pressing >= 0) {
        kb_key(kb_pressing, 1);
        kb_pressing = -1;
        kb_release_modifiers();
        changed = 1;
    }
    if ((b & PAD_BLACK) && !(prev & PAD_BLACK)) { vkbd_flip_side(); changed = 1; }
    if ((b & PAD_B) && !(prev & PAD_B)) keyboard_show(0);
    else if (changed) refresh_overlay();
}

/* Draws what goes over the game again: called when any of it changes. */
static void refresh_overlay(void)
{
    osd_ovl_clear();
    if (kb_open) vkbd_draw(kb_down, kb_pressing >= 0, plat_screen_lines());
    if (toast_frames > 0) osd_ovl_toast(toast_msg);
}

static void present(void)
{
    update_view();
    if (toast_frames > 0 && --toast_frames == 0) refresh_overlay();
    int top, rows;
    const uint16_t *o = osd_ovl_rows(&top, &rows);
    screen_set_overlay(o, top, rows);
    plat_present(view_pixels(), prSDLScreen->w, view_h, prSDLScreen->pitch, tv_lines());
    screen_set_overlay(NULL, 0, 0);
    /* PAL 50 Hz chosen in the Settings screen, or PAL from before 576 lines
     * were there: try it a second in, and ask */
    if ((cfg.video_pal == 2 || (cfg.video_pal == 1 && !cfg.pal_lines)) && frames_shown >= 50) {
        switch_tv_signal(cfg.pal_lines ? cfg.pal_lines : 576);
        refresh_overlay();
    }
}

/* Shows a menu window over the (paused) game: drawn into the overlay, so
 * its text is sharp whatever the picture's size, and changes to the
 * picture show behind it straight away. refresh_overlay() afterwards puts
 * back what was over the game. */
static void show_menu(const char *title, const char *const *items, int n, int sel, const char *hint)
{
    if (!view_h) update_view();
    osd_ovl_clear();
    osd_ovl_menu(title, items, n, sel, hint, plat_screen_lines());
    int top, rows;
    const uint16_t *o = osd_ovl_rows(&top, &rows);
    screen_set_overlay(o, top, rows);
    plat_present(view_pixels(), prSDLScreen->w, view_h, prSDLScreen->pitch, tv_lines());
    screen_set_overlay(NULL, 0, 0);
}

void black_screen_now(void)
{
    if (!prSDLScreen) return;
    memset(prSDLScreen->pixels, 0, prSDLScreen->h * prSDLScreen->pitch);
    present();
}

static unsigned long next_synctime;
static bool timing_reset = true;

/* Called by the core when a frame has been drawn: wait for its time slot,
 * then show it. Same pacing as the core's original SDL code. */
void flush_block(void)
{
    if (drawfinished) {
        drawfinished = 0;
        unsigned long start = read_processor_time();
        if (timing_reset) { next_synctime = start; timing_reset = false; }
        if (start < next_synctime && next_synctime - start > time_per_frame - 1000)
            plat_sleep_us((uint32_t)((next_synctime - start) - 1000));
        present();
        frames_shown++;
        if (frames_shown == 1 || frames_shown == 50 || frames_shown == 500 || frames_shown == 3000) {
            static uint64_t t0;
            uint64_t now = plat_time_us();
            if (frames_shown == 1) t0 = now;
            plat_log("frame %lu after %lu ms", frames_shown, (unsigned long)((now - t0) / 1000));
        }
        last_synctime = read_processor_time();

        if (last_synctime - next_synctime > time_per_frame - 1000)
            adjust_idletime(0);
        else
            adjust_idletime(next_synctime - start);

        if (last_synctime - next_synctime > time_per_frame - 5000)
            next_synctime = last_synctime + time_per_frame * (1 + prefs_gfx_framerate);
        else
            next_synctime = next_synctime + time_per_frame * (1 + prefs_gfx_framerate);
    }
    init_row_map();
}

/* ---- pictures of the game
 * Saved beside each save state (<game>.tn1..4) and when quitting
 * (<game>.shot, for the game list). RGB565, 320 wide (hires is halved), the
 * lines shown on the TV, after a 16-byte header that also has the memory
 * the Amiga had, so a state isn't loaded into a different machine:
 *   "AXT1", u16 width, u16 height, u16 chip KB, u16 slow KB, u16 fast KB, u16 cpu */
struct pic_header {
    char magic[4];
    uint16_t w, h, chip_kb, slow_kb, fast_kb, cpu;
};

static void machine_header(pic_header *hd)
{
    memcpy(hd->magic, "AXT1", 4);
    hd->chip_kb = (uint16_t)(allocated_chipmem / 1024);
    hd->slow_kb = (uint16_t)(allocated_bogomem / 1024);
    hd->fast_kb = (uint16_t)(allocated_fastmem / 1024);
    hd->cpu = (uint16_t)currprefs.cpu_level;
}

static int write_picture(const char *path)
{
    if (!path || !path[0] || !prSDLScreen || !view_h) return 0;
    FILE *f = fopen(path, "wb");
    if (!f) { plat_log("picture: can't write %s", path); return 0; }
    pic_header hd;
    machine_header(&hd);
    hd.w = 320;
    hd.h = (uint16_t)view_h;
    fwrite(&hd, sizeof hd, 1, f);
    static uint16_t line[320];
    int hires = prSDLScreen->w >= 640;
    for (int y = 0; y < view_h; y++) {
        const uint16_t *src = view_pixels() + y * (prSDLScreen->pitch / 2);
        for (int x = 0; x < 320; x++) {
            if (!hires) { line[x] = src[x]; continue; }
            uint16_t a = src[2 * x], b = src[2 * x + 1];
            line[x] = (uint16_t)((a & b) + (((a ^ b) & 0xF7DE) >> 1));
        }
        fwrite(line, 2, 320, f);
    }
    fclose(f);
    return 1;
}

/* The core calls this just before writing a save state. */
int save_thumb(int code, char *path) { (void)code; return write_picture(path); }

/* ------------------------------------------------------------ input */

static plat_pad pads[4];
static int npads;
static uint32_t prev_buttons;

int needmousehack(void) { return 1; }
void init_joystick(void) {}
void close_joystick(void) {}

void read_joystick(int nr, unsigned int *dir, int *button)
{
    /* nr 0 is the Amiga joystick port (port 2 on the case), nr 1 the mouse port */
    *dir = 0;
    *button = 0;
    /* the first pad goes in port 2 (joystick), or port 1 if the game's
     * options say so; a second pad takes the other port */
    int first = cfg.joy_port ? 1 : 0;
    const plat_pad *p = nr == first ? &pads[0] : &pads[1];
    if (!p->connected) return;
    if (p == &pads[0] && (kb_open || pad0_mute)) return;   /* the pad is on the keyboard */
    const int dead = 12000;
    int left = (p->buttons & PAD_LEFT) || p->lx < -dead;
    int right = (p->buttons & PAD_RIGHT) || p->lx > dead;
    int top = (p->buttons & PAD_UP) || p->ly < -dead;
    int bot = (p->buttons & PAD_DOWN) || p->ly > dead;
    if (left && right) left = right = 0;
    if (top && bot) top = bot = 0;
    if (left) top = !top;
    if (right) bot = !bot;
    *dir = bot | (right << 1) | (top << 8) | (left << 9);
    if (p->buttons & PAD_A) *button |= 1;
    if (p->buttons & PAD_B) *button |= 2;
}

static void key_edge(uint32_t now, uint32_t before, uint32_t mask, int amiga_key)
{
    if ((now & mask) && !(before & mask)) record_key(amiga_key << 1);
    if (!(now & mask) && (before & mask)) record_key((amiga_key << 1) | 1);
}

static void ingame_menu(void);

/* ---- mouse on the right stick
 * Worn Xbox sticks often don't come back to the middle, which made the
 * pointer creep. So the mouse works from where the stick rests: taken when
 * the Amiga starts, and nudged when the stick has sat still near that for
 * three seconds. Past a round dead zone (mouse_deadzone) the speed
 * rises with the square of the push: fine control near the middle, fast at
 * the edge (mouse_speed, in percent). */
static void stick_mouse(int rx, int ry)
{
    int near_mid = rx > -14000 && rx < 14000 && ry > -14000 && ry < 14000;
    if (!rest_known && near_mid) {
        rest_rx = rx; rest_ry = ry; rest_known = 1;
        plat_log("mouse: right stick rests at %d, %d (dead zone %d)", rx, ry, cfg.mouse_deadzone);
    }
    int moved = abs(rx - last_rx) > 600 || abs(ry - last_ry) > 600;
    last_rx = rx; last_ry = ry;
    still_frames = (near_mid && !moved) ? still_frames + 1 : 0;
    /* only small corrections, inside the dead zone: holding the stick still
     * on purpose for a slow move must not become the new middle */
    if (still_frames >= 150 && (abs(rx - rest_rx) > 300 || abs(ry - rest_ry) > 300) &&
        abs(rx - rest_rx) < cfg.mouse_deadzone * 3 / 4 && abs(ry - rest_ry) < cfg.mouse_deadzone * 3 / 4) {
        static int logged;
        if (logged++ < 10) plat_log("mouse: right stick now rests at %d, %d", rx, ry);
        rest_rx = rx; rest_ry = ry;
    }
    if (still_frames >= 150) still_frames = 0;

    float dx = (float)(rx - rest_rx), dy = (float)(ry - rest_ry);
    float m = sqrtf(dx * dx + dy * dy), dead = (float)cfg.mouse_deadzone;
    if (m <= dead) return;
    float t = (m - dead) / (32767.0f - dead);
    if (t > 1.0f) t = 1.0f;
    /* lastmx/lastmy count 1/16 Amiga pixels: full push is 10 pixels a frame */
    float speed = t * t * 160.0f * (float)cfg.mouse_speed / 100.0f;
    lastmx += (int)(dx / m * speed);
    lastmy += (int)(dy / m * speed);
}

/* Called by the core once per frame. */
void handle_events(void)
{
    npads = plat_read_pads(pads);
    uint32_t b = pads[0].connected ? pads[0].buttons : 0;

    /* mouse on the right stick, buttons on the triggers */
    if (pads[0].connected) stick_mouse(pads[0].rx, pads[0].ry);
    buttonstate[0] = pads[0].rt > 12000 || (b & PAD_RSTICK);
    buttonstate[2] = pads[0].lt > 12000;

    key_edge(b, prev_buttons, PAD_X, AK_SPC);
    key_edge(b, prev_buttons, PAD_Y, AK_RET);
    key_edge(b, prev_buttons, PAD_BACK, AK_ESC);
    if (!kb_open) key_edge(b, prev_buttons, PAD_BLACK, AK_F1);   /* moves the keyboard */
    key_edge(b, prev_buttons, PAD_WHITE, AK_F2);

    if (pad0_mute && !(b & (PAD_A | PAD_B))) pad0_mute = 0;
    if ((b & PAD_LSTICK) && !(prev_buttons & PAD_LSTICK)) keyboard_show(!kb_open);
    else if (kb_open) keyboard_input(b, prev_buttons, pads[0].lx, pads[0].ly);

    bool open_menu = (b & PAD_START) && !(prev_buttons & PAD_START);
    prev_buttons = b;
    if (open_menu) ingame_menu();
}

void gui_purge_events(void) { npads = plat_read_pads(pads); prev_buttons = pads[0].buttons; }

/* ------------------------------------------------------------ gui hooks */

int gui_init(void)
{
    uae4all_init_sound();
    if (uae4all_init_rom(romfile)) {
        plat_log("Kickstart could not be loaded: %s", romfile);
    } else {
        plat_log("Kickstart loaded: %s", romfile);
    }
    sound_default_evtime();
    check_all_prefs();
    return 0;
}

int gui_update(void)
{
    extern char *screenshot_filename;
    strcpy(changed_df[0], uae4all_image_file0);
    strcpy(changed_df[1], uae4all_image_file1);
    strcpy(changed_df[2], uae4all_image_file2);
    strcpy(changed_df[3], uae4all_image_file3);
    make_savestate_filenames(savestate_filename, screenshot_filename);
    for (int i = 0; i < 4; i++) real_changed_df[i] = 1;
    return 0;
}

/* Save states: D:\saves\<game>.st1 to .st4, a picture of each in .tn1-4
 * (cfg.state_base comes from the game list). Without one (the PC test
 * without AMIGA_STATE), next to the first disk. */
static int state_slot = 1;

void make_savestate_filenames(char *save, char *thumb)
{
    char base[EMU_PATH];
    if (cfg.state_base[0]) {
        snprintf(base, sizeof base, "%s", cfg.state_base);
    } else {
        const char *from = uae4all_image_file0[0] ? uae4all_image_file0 : cfg.nhard ? cfg.hard[0] : "";
        snprintf(base, sizeof base, "%s", from);
        char *dot = strrchr(base, '.');
        if (dot && !strchr(dot, '\\') && !strchr(dot, '/')) *dot = 0;
    }
    save[0] = 0;
    if (thumb) thumb[0] = 0;
    if (!base[0]) return;
    snprintf(save, 255, "%s.st%d", base, state_slot);
    if (thumb) snprintf(thumb, 255, "%s.tn%d", base, state_slot);
}

/* A finished save state ends with an empty "END " chunk. */
static int state_complete(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    char tail[8] = {0};
    int ok = fseek(f, -8, SEEK_END) == 0 && fread(tail, 1, 8, f) == 8 && !memcmp(tail, "END \0\0\0\0", 8);
    fclose(f);
    return ok;
}

/* 1: the slot's picture says it was saved with this memory, 0: different
 * memory, -1: no picture to tell */
static int state_same_machine(void)
{
    extern char *screenshot_filename;
    FILE *f = fopen(screenshot_filename, "rb");
    if (!f) return -1;
    pic_header was, now;
    int got = fread(&was, sizeof was, 1, f) == 1 && !memcmp(was.magic, "AXT1", 4);
    fclose(f);
    if (!got) return -1;
    machine_header(&now);
    return was.chip_kb == now.chip_kb && was.slow_kb == now.slow_kb && was.fast_kb == now.fast_kb &&
           was.cpu == now.cpu;
}

void gui_set_message(const char *msg, int t)
{
    (void)t;
    plat_log("message: %s", msg);
    if (!strcmp(msg, "Saved")) {
        if (state_complete(savestate_filename)) toast("Saved to slot %d", state_slot);
        else toast("Could not save to slot %d", state_slot);
    } else if (!strcmp(msg, "Restored")) {
        toast("Loaded slot %d", state_slot);
    }
}
void gui_show_window_bar(int per, int max, int case_title) { (void)per; (void)max; (void)case_title; }

/* ------------------------------------------------------------ in-game menu */

static void insert_disk(int k)
{
    cur_disk = k % cfg.ndisks;
    set_floppies();
    for (int i = 0; i < mainMenu_drives; i++) {
        const char *img = i == 0 ? uae4all_image_file0 : uae4all_image_file1;
        if (strcmp(changed_df[i], img)) {
            strcpy(changed_df[i], img);
            real_changed_df[i] = 1;
        }
    }
    plat_log("disk change: DF0 = %s", uae4all_image_file0);
}

/* the TV signal now: 0 the console's own, or PAL 50 Hz's 576 / 480 lines */
static int tv_signal(void) { return !plat_video_is_pal() ? 0 : plat_screen_lines() == 288 ? 576 : 480; }

static void set_tv_signal(int to)
{
    if (to) plat_video_set_pal_lines(to);
    plat_video_set_pal(to != 0);
    if (view_h) set_view(view_raw0, view_raw1);     /* frame the picture for the new lines */
    refresh_overlay();
}

/* Switches the TV signal (0: the console's own, 576 or 480: PAL 50 Hz with
 * that many lines) and asks to keep a PAL one: if A isn't pressed within
 * ten seconds (say the TV shows nothing), it goes back on its own. */
static void switch_tv_signal(int to)
{
    int was = tv_signal();
    set_tv_signal(to);
    if (!to) {
        if (cfg.save_setting) cfg.save_setting("video", "own");
        return;
    }
    int held = 1;                        /* the A that chose this: wait for a new press */
    for (uint64_t start = plat_time_us(), now = start; now - start < 10000000u; now = plat_time_us()) {
        char line[48];
        snprintf(line, sizeof line, "Press A to keep it (%d)", 10 - (int)((now - start) / 1000000u));
        const char *items[2] = {"Can you see this?", line};
        show_menu(to == 576 ? "PAL 50 Hz, 576 lines" : "PAL 50 Hz, 480 lines", items, 2, -1, "B: go back");
        plat_sleep_us(30000);
        plat_read_pads(pads);
        if (!(pads[0].buttons & PAD_A)) held = 0;
        else if (!held) {
            if (cfg.save_setting) {
                cfg.save_setting("video", "pal50");
                cfg.save_setting("pal_lines", to == 576 ? "576" : "480");
            }
            cfg.video_pal = 1;
            cfg.pal_lines = to;
            plat_log("tv: PAL 50 Hz, %d lines kept", to);
            return;
        }
        if (pads[0].buttons & PAD_B) break;
    }
    plat_log("tv: PAL 50 Hz, %d lines not confirmed, going back", to);
    set_tv_signal(was);
    if (cfg.video_pal == 2 && cfg.save_setting) cfg.save_setting("video", "own");   /* tried from Settings */
    if (!cfg.pal_lines) {                /* 576 tried on its own: stay at 480, don't ask again */
        cfg.pal_lines = 480;
        if (cfg.save_setting) cfg.save_setting("pal_lines", "480");
    }
    cfg.video_pal = was != 0;
}

static void save_menu_settings(int mouse_changed, int picture_changed)
{
    if (!cfg.save_setting) return;
    char v[16];
    if (mouse_changed) {
        snprintf(v, sizeof v, "%d", cfg.mouse_speed);
        cfg.save_setting("mouse_speed", v);
    }
    if (picture_changed) {
        cfg.save_setting("picture", screen_sharp ? "sharp" : "fit");
        snprintf(v, sizeof v, "%d", screen_shift);
        cfg.save_setting("picture_shift", v);
        snprintf(v, sizeof v, "%d", screen_lines);
        cfg.save_setting("picture_lines", v);
    }
}

static void ingame_menu(void)
{
    enum { M_RESUME, M_SAVE, M_LOAD, M_KEYS, M_DISK, M_MOUSE, M_SCREEN, M_SIZE, M_TV, M_RESET, M_QUIT, M_COUNT };
    extern char *screenshot_filename;
    int sel = 0;
    pause_sound();
    if (!view_h) update_view();

    uint32_t prev = pads[0].buttons, held_since = 0;
    int mouse_changed = 0, picture_changed = 0;
    for (;;) {
        char disk_line[64];
        if (cfg.ndisks > 1) {
            int next = (cur_disk + 1) % cfg.ndisks;
            snprintf(disk_line, sizeof disk_line, "Insert disk %d of %d", next + 1, cfg.ndisks);
        } else {
            snprintf(disk_line, sizeof disk_line, cfg.ndisks ? "Only one disk" : "No floppy disk");
        }
        char screen_line[48], size_line[48];
        const char *mode = screen_sharp ? "sharp" : "fit";
        if (!screen_shift) snprintf(screen_line, sizeof screen_line, "Picture: %s  <up  down>", mode);
        else snprintf(screen_line, sizeof screen_line, "Picture: %s, %s %d <up down>", mode,
                      screen_shift > 0 ? "up" : "down", screen_shift > 0 ? screen_shift : -screen_shift);
        if (screen_sharp) snprintf(size_line, sizeof size_line, "Picture height: %d (sharp)", tv_lines());
        else snprintf(size_line, sizeof size_line, "Picture height  <- +>  %d", tv_lines());
        const char *tv_line = tv_signal() == 576 ? "TV signal: PAL 50 Hz, 576 lines"
                            : tv_signal() == 480 ? "TV signal: PAL 50 Hz, 480 lines" : "TV signal: console's own";
        /* mouse speed as a slider: 10-400%, ten steps of the bar */
        char mouse_line[48], bar[11];
        int fill = (cfg.mouse_speed - 10) * 10 / 390;
        for (int i = 0; i < 10; i++) bar[i] = i < fill ? '=' : '-';
        bar[10] = 0;
        snprintf(mouse_line, sizeof mouse_line, "Mouse speed <%s> %d%%", bar, cfg.mouse_speed);
        /* save states: one slot number for both lines, left/right to change */
        make_savestate_filenames(savestate_filename, screenshot_filename);
        int slot_used = state_complete(savestate_filename);
        char save_line[48], load_line[48];
        snprintf(save_line, sizeof save_line, "Save state   <- slot %d ->", state_slot);
        snprintf(load_line, sizeof load_line, "Load state   <- slot %d ->%s", state_slot, slot_used ? "" : "  empty");
        const char *keys_line = kb_open ? "Hide the keyboard" : "Keyboard (or click left stick)";
        const char *items[M_COUNT] = {"Back to the game", save_line, load_line, keys_line, disk_line, mouse_line,
                                      screen_line, size_line, tv_line, "Reset the Amiga", "Quit to the game list"};
        show_menu(cfg.name, items, M_COUNT, sel, "A choose   B back");

        plat_sleep_us(16000);
        plat_read_pads(pads);
        uint32_t b = pads[0].buttons;
        int ly = pads[0].ly, lx = pads[0].lx;
        if (ly < -16000) b |= PAD_UP;
        if (ly > 16000) b |= PAD_DOWN;
        if (lx < -16000) b |= PAD_LEFT;
        if (lx > 16000) b |= PAD_RIGHT;
        uint32_t pressed = b & ~prev;
        uint64_t now = plat_time_us();
        const uint32_t rep = PAD_UP | PAD_DOWN |
                             (sel == M_MOUSE || sel == M_SCREEN || sel == M_SIZE ? PAD_LEFT | PAD_RIGHT : 0);
        if ((sel == M_SAVE || sel == M_LOAD) && (pressed & (PAD_LEFT | PAD_RIGHT)))
            state_slot = (pressed & PAD_RIGHT) ? state_slot % 4 + 1 : (state_slot + 2) % 4 + 1;
        if (b & rep) {                               /* key repeat while held */
            if (!(prev & rep)) held_since = (uint32_t)(now / 1000);
            else if ((uint32_t)(now / 1000) - held_since > 350) { pressed |= b & rep; held_since += 90; }
        }
        prev = b;
        if (sel == M_MOUSE && (pressed & (PAD_LEFT | PAD_RIGHT))) {
            cfg.mouse_speed += (pressed & PAD_RIGHT) ? 10 : -10;
            if (cfg.mouse_speed < 10) cfg.mouse_speed = 10;
            if (cfg.mouse_speed > 400) cfg.mouse_speed = 400;
            mouse_changed = 1;
        }
        if (sel == M_SCREEN && (pressed & (PAD_LEFT | PAD_RIGHT))) {
            /* move the picture: left = up, right = down (sharp: which lines
             * are cut; fit: where it sits in its border) */
            int lim = screen_sharp ? 40 : (plat_screen_lines() - tv_lines()) / 2;
            screen_shift += (pressed & PAD_LEFT) ? 2 : -2;
            if (screen_shift > lim) screen_shift = lim;
            if (screen_shift < -lim) screen_shift = -lim;
            screen_set_offset(screen_sharp ? 0 : screen_shift);
            set_view(view_raw0, view_raw1);
            picture_changed = 1;
        }
        if (sel == M_SIZE && !screen_sharp && (pressed & (PAD_LEFT | PAD_RIGHT))) {
            screen_lines += (pressed & PAD_RIGHT) ? 2 : -2;
            if (screen_lines < 160) screen_lines = 160;
            if (screen_lines > 240) screen_lines = 240;
            int lim = (plat_screen_lines() - tv_lines()) / 2;   /* less room to move a bigger picture */
            if (screen_shift > lim) screen_shift = lim;
            if (screen_shift < -lim) screen_shift = -lim;
            screen_set_offset(screen_shift);
            set_view(view_raw0, view_raw1);
            picture_changed = 1;
        }
        if (pressed & PAD_UP)   sel = (sel + M_COUNT - 1) % M_COUNT;
        if (pressed & PAD_DOWN) sel = (sel + 1) % M_COUNT;
        if (pressed & (PAD_B | PAD_START)) break;
        if (pressed & PAD_A) {
            if (sel == M_RESUME) break;
            if (sel == M_KEYS) { keyboard_show(!kb_open); break; }
            if (sel == M_SAVE && savestate_filename[0]) {
                /* saved at the end of the frame (drawing.cpp), then
                 * gui_set_message says how it went */
                plat_log("save state: %s", savestate_filename);
                savestate_state = STATE_DOSAVE;
                break;
            }
            if (sel == M_LOAD) {
                if (!slot_used) continue;
                if (!state_same_machine()) {
                    toast("Slot %d is from other memory settings", state_slot);
                    break;
                }
                plat_log("load state: %s", savestate_filename);
                savestate_state = STATE_DORESTORE;   /* the core resets and loads it */
                break;
            }
            if (sel == M_DISK && cfg.ndisks > 1) { insert_disk(cur_disk + 1); break; }
            if (sel == M_SCREEN) {
                screen_sharp = !screen_sharp;
                screen_shift = 0;
                screen_set_offset(0);
                picture_changed = 1;
                view_h = 0;                  /* frame the picture again */
                plat_log("picture: %s", screen_sharp ? "sharp" : "fit");
                break;
            }
            if (sel == M_TV && plat_video_pal_possible()) {
                /* the console's own -> PAL 576 lines -> PAL 480 lines -> ... */
                switch_tv_signal(tv_signal() == 0 ? 576 : tv_signal() == 576 ? 480 : 0);
                continue;                    /* back to the menu, in the new mode */
            }
            if (sel == M_RESET) { uae_reset(); break; }
            if (sel == M_QUIT) {
                save_menu_settings(mouse_changed, picture_changed);
                if (cfg.state_base[0]) {             /* a picture for the game list */
                    char shot[EMU_PATH + 8];
                    snprintf(shot, sizeof shot, "%s.shot", cfg.state_base);
                    write_picture(shot);
                }
                plat_log("quit");
                plat_video_stop();
                plat_back_to_menu();
            }
        }
    }
    save_menu_settings(mouse_changed, picture_changed);
    /* wait for buttons to be let go so they don't reach the game */
    while (plat_read_pads(pads) && (pads[0].buttons & (PAD_A | PAD_B | PAD_START))) plat_sleep_us(10000);
    prev_buttons = pads[0].buttons;
    notice_screen_contents_lost();
    timing_reset = true;
    refresh_overlay();                   /* the keyboard or a message again */
    resume_sound();
}

/* ------------------------------------------------------------ logging */

/* The core's write_log: the first few hundred messages, without line ends,
 * so the log shows how far start-up got without filling up. */
extern "C" void core_log(const char *fmt, ...)
{
    static int count;
    if (count > 300) return;
    char buf[256];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    size_t n = strlen(buf);
    while (n && (buf[n - 1] == '\n' || buf[n - 1] == '\r')) buf[--n] = 0;
    if (!n) return;
    if (!strncmp(buf, "TRAP: exter_int_helper", 22)) return;   /* every frame */
    plat_log("core: %s", buf);
    if (++count == 300) plat_log("core: (no more core messages)");
}

/* ------------------------------------------------------------ watchdog */

extern volatile const char *amigaxbox_last_trap;
extern volatile unsigned long amigaxbox_trap_count;
extern volatile unsigned long amigaxbox_sound_callbacks;
unsigned m68k_get_pc(void);

/* Logs progress once a second for the first minute, then every ten seconds
 * up to five minutes, from its own thread, so a freeze shows whether the
 * Amiga is still running. */
static int watchdog(void *arg)
{
    (void)arg;
    for (int t = 0; t < 300;) {
        int step = t < 60 ? 1 : 10;
        SDL_Delay(step * 1000);
        t += step;
        plat_log("watch %3ds: frames %lu, traps %lu (last %s), cpu pc %08X, sound callbacks %lu",
                 t, frames_shown, amigaxbox_trap_count, (const char *)amigaxbox_last_trap,
                 m68k_get_pc(), amigaxbox_sound_callbacks);
    }
    return 0;
}

/* Added to a crash report: what the Amiga was doing. Only reads values that
 * are already in memory, nothing that could crash again. */
static void crash_info(void)
{
    plat_log("  amiga: frame %lu, trap %lu (last %s), pc %08X sr %04X", frames_shown,
             amigaxbox_trap_count, (const char *)amigaxbox_last_trap, m68k_get_pc(),
             (unsigned)_68k_sreg);
    plat_log("  amiga: d0 %08X d1 %08X d2 %08X a0 %08X a1 %08X a5 %08X a6 %08X a7 %08X",
             _68k_dreg(0), _68k_dreg(1), _68k_dreg(2), _68k_areg(0), _68k_areg(1),
             _68k_areg(5), _68k_areg(6), _68k_areg(7));
}

/* Shown after the emulator crashed: stays up until A or Back is pressed. */
static void crash_screen(void)
{
    static const char *const lines[] = {
        "Details: end of amiga-xbox.log",
        "in the Amiga Xbox folder.",
    };
    if (!prSDLScreen) return;
    show_menu("The emulator crashed", lines, 2, -1, "A: back to the game list");
    plat_pad pads[4];
    for (int held = 1;;) {      /* wait for the buttons to be let go first */
        plat_read_pads(pads);
        int down = 0;
        for (int i = 0; i < 4; i++) down |= pads[i].buttons & (PAD_A | PAD_BACK);
        if (!down) held = 0;
        else if (!held) break;
        plat_sleep_us(20000);
    }
}

static void run_core(void *arg)
{
    (void)arg;
    char arg0[] = "amiga-xbox";
    char *argv[] = {arg0, NULL};
    real_main(1, argv);
}

/* ------------------------------------------------------------ entry */

extern "C" void emu_run(const emu_config *c)
{
    cfg = *c;
    cur_disk = 0;
    plat_log("emu_run: %s", cfg.name);
    plat_log("starting the core");
    SDL_CreateThread(watchdog, "watchdog", NULL);
    if (plat_guarded("emulator", run_core, NULL, crash_info) != 0) {
        crash_screen();
        plat_back_to_menu();
    }
    plat_log("emu_run: core returned after %lu frames", frames_shown);
}

extern "C" unsigned long emu_frames_shown(void) { return frames_shown; }
