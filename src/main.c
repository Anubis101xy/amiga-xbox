/* Amiga Xbox - stage 1: menu, controller and file scan test build.
 *
 * Shows a Workbench 1.3-style game list built from the folders in
 * D:\amiga-xbox.ini, checks which Kickstart ROMs are present, and reads
 * any controller in any port. The emulator core comes in stage 2. */
#include <hal/video.h>
#include <hal/xbox.h>
#include <nxdk/mount.h>
#include <windows.h>
#include <SDL.h>
#include <stdio.h>
#include <string.h>

#include "gfx.h"
#include "library.h"
#include "launch.h"

#define APP_NAME    "Amiga Xbox"
#define APP_VERSION "0.2.3 test"

#define SETTINGS_PATH "D:\\amiga-xbox.ini"
#define LOG_PATH      "D:\\amiga-xbox.log"

/* Layout. TVs hide some of the edge, so keep clear of the outer ~16 px. */
#define BAR_Y      16
#define LIST_X0    32
#define LIST_X1    396
#define LIST_Y0    48
#define LIST_Y1    428
#define ROW_H      18
#define LIST_ROWS  ((LIST_Y1 - 4 - (LIST_Y0 + 20) - 4) / ROW_H)
#define SIDE_X0    408
#define SIDE_X1    596

/* ------------------------------------------------------------ input */

enum { IN_UP, IN_DOWN, IN_LEFT, IN_RIGHT, IN_PGUP, IN_PGDN, IN_COUNT };

#define MAX_PADS 4
static SDL_GameController *pads[MAX_PADS];
static uint32_t held_since[IN_COUNT], next_repeat[IN_COUNT];

static void pad_added(int index)
{
    SDL_GameController *c = SDL_GameControllerOpen(index);
    if (!c) return;
    for (int i = 0; i < MAX_PADS; i++)
        if (!pads[i]) { pads[i] = c; break; }
    log_printf("pad: added, port %d, '%s'", SDL_GameControllerGetPlayerIndex(c),
               SDL_GameControllerName(c) ? SDL_GameControllerName(c) : "?");
}

static void pad_removed(SDL_JoystickID id)
{
    for (int i = 0; i < MAX_PADS; i++) {
        if (pads[i] && SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(pads[i])) == id) {
            SDL_GameControllerClose(pads[i]);
            pads[i] = NULL;
            log_printf("pad: removed");
        }
    }
}

/* Is this direction held on any pad (d-pad, left stick or triggers)? */
static bool dir_held(int d)
{
    const int dead = 16000;
    for (int i = 0; i < MAX_PADS; i++) {
        SDL_GameController *c = pads[i];
        if (!c) continue;
        int lx = SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_LEFTX);
        int ly = SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_LEFTY);
        switch (d) {
        case IN_UP:    if (SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_DPAD_UP) || ly < -dead) return true; break;
        case IN_DOWN:  if (SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_DPAD_DOWN) || ly > dead) return true; break;
        case IN_LEFT:  if (SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_DPAD_LEFT) || lx < -dead) return true; break;
        case IN_RIGHT: if (SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_DPAD_RIGHT) || lx > dead) return true; break;
        case IN_PGUP:  if (SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_TRIGGERLEFT) > dead) return true; break;
        case IN_PGDN:  if (SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_TRIGGERRIGHT) > dead) return true; break;
        }
    }
    return false;
}

static bool button_held(SDL_GameControllerButton b)
{
    for (int i = 0; i < MAX_PADS; i++)
        if (pads[i] && SDL_GameControllerGetButton(pads[i], b)) return true;
    return false;
}

/* Returns true once when a direction is pressed, then repeats while held. */
static bool dir_pressed(int d, uint32_t now)
{
    if (!dir_held(d)) { held_since[d] = 0; return false; }
    if (!held_since[d]) {
        held_since[d] = now;
        next_repeat[d] = now + 350;
        return true;
    }
    if (now >= next_repeat[d]) {
        next_repeat[d] = now + 60;
        return true;
    }
    return false;
}

static int pad_ports(char *out, size_t n)
{
    int count = 0;
    out[0] = 0;
    for (int i = 0; i < MAX_PADS; i++) {
        if (!pads[i]) continue;
        char tmp[16];
        int port = SDL_GameControllerGetPlayerIndex(pads[i]);   /* 1-4 on nxdk */
        if (port >= 1 && port <= 4) snprintf(tmp, sizeof tmp, "%s%d", count ? "," : "", port);
        else                        snprintf(tmp, sizeof tmp, "%s?", count ? "," : "");
        strncat(out, tmp, n - strlen(out) - 1);
        count++;
    }
    return count;
}

/* ------------------------------------------------------------ screens */

static int sel, top;
static bool show_request;
static char req_lines[4][48];

static void request(const char *a, const char *b, const char *c)
{
    str_copy(req_lines[0], sizeof req_lines[0], a ? a : "");
    str_copy(req_lines[1], sizeof req_lines[1], b ? b : "");
    str_copy(req_lines[2], sizeof req_lines[2], c ? c : "");
    show_request = true;
}
static char video_info[32];
static char drives_found[16];

static void format_size(char *out, size_t n, uint32_t size)
{
    if (size >= 1024 * 1024) snprintf(out, n, "%u.%u MB", size / 1048576, (size % 1048576) * 10 / 1048576);
    else                     snprintf(out, n, "%u KB", (size + 1023) / 1024);
}

/* Word-wraps s into lines of at most cols characters. */
static int wrap_text(int x, int y, int cols, int max_lines, const char *s, uint32_t col)
{
    char line[96];
    int lines = 0;
    while (*s && lines < max_lines) {
        int len = (int)strlen(s);
        int take = len < cols ? len : cols;
        if (take < len) {
            int sp = take;
            while (sp > 0 && !strchr(" _-([", s[sp])) sp--;
            if (sp > cols / 3) take = (s[sp] == ' ' || s[sp] == '(' || s[sp] == '[') ? sp : sp + 1;
        }
        memcpy(line, s, take);
        line[take] = 0;
        gfx_text(x, y + lines * 18, line, col, cols * 8);
        lines++;
        s += take;
        while (*s == ' ') s++;
    }
    return lines;
}

static void draw_list(void)
{
    char title[48];
    snprintf(title, sizeof title, "Games (%d)", ngames);
    gfx_window(LIST_X0, LIST_Y0, LIST_X1, LIST_Y1, title, true, true);
    int ix0 = LIST_X0 + 8, iy0 = LIST_Y0 + 24, iw = LIST_X1 - LIST_X0 - 16;

    if (!ngames) {
        int y = iy0 + 8;
        gfx_text(ix0, y, "No games found.", COL_WHITE, iw); y += 36;
        gfx_text(ix0, y, "Put .adf .hdf .lha files in:", COL_WHITE, iw); y += 20;
        for (int i = 0; i < settings.ngame_dirs; i++, y += 18)
            gfx_text(ix0 + 16, y, settings.game_dirs[i], COL_ORANGE, iw - 16);
        y += 18;
        gfx_text(ix0, y, "or edit D:\\amiga-xbox.ini,", COL_WHITE, iw); y += 18;
        gfx_text(ix0, y, "then press Y to look again.", COL_WHITE, iw); y += 36;
        char d[48];
        snprintf(d, sizeof d, "Drives found: %s", drives_found);
        gfx_text(ix0, y, d, COL_WHITE, iw);
        return;
    }
    for (int r = 0; r < LIST_ROWS && top + r < ngames; r++) {
        int i = top + r, y = iy0 + r * ROW_H;
        bool is_sel = i == sel;
        if (is_sel) gfx_fill(LIST_X0 + 4, y, LIST_X1 - LIST_X0 - 7 - 14, ROW_H, COL_ORANGE);
        gfx_text(ix0, y + 1, games[i].name, is_sel ? COL_BLACK : COL_WHITE, iw - 16);
    }
    /* scroll bar */
    int bx = LIST_X1 - 16, by0 = iy0, bh = LIST_ROWS * ROW_H;
    gfx_fill(bx, by0, 10, bh, COL_WHITE);
    if (ngames > LIST_ROWS) {
        int kh = bh * LIST_ROWS / ngames;
        if (kh < 12) kh = 12;
        int ky = by0 + (bh - kh) * top / (ngames - LIST_ROWS);
        gfx_fill(bx + 2, ky, 6, kh, COL_BLUE);
    } else {
        gfx_fill(bx + 2, by0, 6, bh, COL_BLUE);
    }
}

static void draw_side(void)
{
    /* selected game */
    int y0 = LIST_Y0, y1 = 232;
    gfx_window(SIDE_X0, y0, SIDE_X1, y1, "Selected", false, false);
    int x = SIDE_X0 + 8, cols = (SIDE_X1 - SIDE_X0 - 16) / 8, y = y0 + 26;
    if (ngames) {
        const game_t *g = &games[sel];
        int n = wrap_text(x, y, cols, 4, g->name, COL_ORANGE);
        y += n * 18 + 8;
        char sz[24], line[64], runs[48], problem[48];
        emu_config c;
        format_size(sz, sizeof sz, g->size);
        if (g->ndisks > 1) snprintf(line, sizeof line, "%d floppy disks", g->ndisks);
        else               snprintf(line, sizeof line, "%s", game_type_name(g->type));
        gfx_text(x, y, line, COL_WHITE, cols * 8); y += 18;
        gfx_text(x, y, sz, COL_WHITE, cols * 8); y += 18;
        if (launch_plan(g, &c, runs, sizeof runs, problem, sizeof problem))
            y += 18 * wrap_text(x, y, cols, 2, runs, COL_WHITE);
        else
            y += 18 * wrap_text(x, y, cols, 2, problem, COL_ORANGE);
        const char *slash = strrchr(g->path, '\\');
        char folder[MAX_PATH];
        str_copy(folder, sizeof folder, g->path);
        if (slash) folder[slash - g->path] = 0;
        wrap_text(x, y, cols, (y1 - 8 - y) / 18, folder, COL_WHITE);
    }

    /* Kickstarts */
    y0 = 244; y1 = LIST_Y1;
    gfx_window(SIDE_X0, y0, SIDE_X1, y1, "Kickstarts", false, false);
    y = y0 + 26;
    struct { int ver; const char *model; const char *label; } need[] = {
        {34, NULL, "1.3  (A500 games)"},
        {40, "A1200", "3.x  A1200 (AGA)"},
    };
    for (size_t k = 0; k < sizeof need / sizeof need[0]; k++) {
        bool ok = library_have_kick(need[k].ver, need[k].model);
        if (need[k].ver == 40) ok = ok || library_have_kick(47, "A1200") || library_have_kick(39, "A1200");
        gfx_text(x, y, ok ? "Yes" : "No ", ok ? COL_WHITE : COL_ORANGE, 0);
        gfx_text(x + 32, y, need[k].label, ok ? COL_WHITE : COL_ORANGE, cols * 8 - 32);
        y += 18;
    }
    y += 6;
    gfx_fill(SIDE_X0 + 4, y, SIDE_X1 - SIDE_X0 - 7, 2, COL_WHITE);
    y += 8;
    int room = (y1 - 8 - y) / 16;
    if (!nroms) {
        gfx_text(x, y, "No .rom files in", COL_ORANGE, cols * 8);
        gfx_text(x, y + 16, settings.rom_dir, COL_ORANGE, cols * 8);
    }
    for (int i = 0; i < nroms && i < room; i++, y += 16)
        gfx_text(x, y, roms[i].desc, roms[i].known ? COL_WHITE : COL_ORANGE, cols * 8);
}

static void draw_footer(void)
{
    char ports[16], line[80];
    int n = pad_ports(ports, sizeof ports);
    gfx_text(LIST_X0, 438, "A Start   Y Look again   Back+Start Exit", COL_WHITE, 0);
    if (n) snprintf(line, sizeof line, "Pad: port %s", ports);
    else   snprintf(line, sizeof line, "No pad found");
    gfx_text(SIDE_X1 - gfx_text_width(line), 438, line, n ? COL_WHITE : COL_ORANGE, 0);
}

static void draw_request(void)
{
    int x0 = 104, x1 = 536, y0 = 150, y1 = 330;
    gfx_window(x0, y0, x1, y1, "Amiga Xbox Request", false, false);
    int x = x0 + 16, y = y0 + 32, cols = (x1 - x0 - 32) / 8;
    y += 18 * wrap_text(x, y, cols, 2, ngames ? games[sel].name : "", COL_ORANGE) + 10;
    for (int i = 0; i < 3; i++, y += 18) gfx_text(x, y, req_lines[i], COL_WHITE, cols * 8);
    gfx_button((x0 + x1) / 2 - 40, y1 - 40, (x0 + x1) / 2 + 40, y1 - 14, "OK", true);
}

static void draw_all(void)
{
    gfx_screen(BAR_Y, APP_NAME "  " APP_VERSION, video_info);
    draw_list();
    draw_side();
    draw_footer();
    if (show_request) draw_request();
}


/* ------------------------------------------------------------ drives, video */

static void list_drive(char letter)
{
    char pattern[8];
    snprintf(pattern, sizeof pattern, "%c:\\*", letter);
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pattern, &fd);
    if (h == INVALID_HANDLE_VALUE) { log_printf("drive %c: can't list", letter); return; }
    char line[400] = "";
    int n = 0;
    do {
        if (n++ >= 40) { strncat(line, " ...", sizeof line - strlen(line) - 1); break; }
        strncat(line, n > 1 ? ", " : "", sizeof line - strlen(line) - 1);
        strncat(line, fd.cFileName, sizeof line - strlen(line) - 1);
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) strncat(line, "\\", sizeof line - strlen(line) - 1);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    log_printf("drive %c: %s", letter, line);
}

/* Mounts the usual hard disk partitions and logs what is on them, so a
 * games_dir that finds nothing can be traced from the log. */
static void mount_drives(void)
{
    static const struct { char letter; const char *dev; } parts[] = {
        {'C', "\\Device\\Harddisk0\\Partition2\\"},
        {'E', "\\Device\\Harddisk0\\Partition1\\"},
        {'F', "\\Device\\Harddisk0\\Partition6\\"},
        {'G', "\\Device\\Harddisk0\\Partition7\\"},
    };
    drives_found[0] = 'D';
    drives_found[1] = 0;
    list_drive('D');
    for (size_t i = 0; i < sizeof parts / sizeof parts[0]; i++) {
        char letter = parts[i].letter;
        bool ok = nxIsDriveMounted(letter) || nxMountDrive(letter, parts[i].dev);
        char probe[8];
        snprintf(probe, sizeof probe, "%c:\\", letter);
        DWORD attr = ok ? GetFileAttributesA(probe) : INVALID_FILE_ATTRIBUTES;
        log_printf("drive %c: %s -> %s", letter, parts[i].dev,
                   !ok ? "mount failed" : attr == INVALID_FILE_ATTRIBUTES ? "mounted, not readable" : "ok");
        if (ok && attr != INVALID_FILE_ATTRIBUTES) {
            size_t n = strlen(drives_found);
            drives_found[n] = ' ';
            drives_found[n + 1] = letter;
            drives_found[n + 2] = 0;
            list_drive(letter);
        }
    }
}

/* PAL consoles get 50 Hz, which is what most Amiga games were made for,
 * unless amiga-xbox.ini says refresh=60. */
static void setup_video(void)
{
    static const char *std_names[] = {"?", "NTSC", "NTSC-J", "PAL", "PAL-M"};
    DWORD enc = XVideoGetEncoderSettings();
    int std = (int)((enc & VIDEO_STANDARD_MASK) >> 8);
    bool pal = std == 3;
    int want = settings.refresh ? settings.refresh : (pal ? REFRESH_50HZ : REFRESH_DEFAULT);
    BOOL ok = XVideoSetMode(SCREEN_W, SCREEN_H, 32, want);
    if (!ok && want != REFRESH_DEFAULT) ok = XVideoSetMode(SCREEN_W, SCREEN_H, 32, REFRESH_DEFAULT);
    VIDEO_MODE vm = XVideoGetMode();
    snprintf(video_info, sizeof video_info, "%s %dHz", std >= 1 && std <= 4 ? std_names[std] : "?", vm.refresh);
    log_printf("video: encoder 0x%08X, standard %s, asked %d Hz -> %s %dx%d %d bpp %d Hz", (unsigned)enc,
               std >= 1 && std <= 4 ? std_names[std] : "?", want, ok ? "ok" : "FAILED",
               vm.width, vm.height, vm.bpp, vm.refresh);
}

/* ------------------------------------------------------------ main */

static void move_sel(int delta)
{
    if (!ngames) return;
    sel += delta;
    if (sel < 0) sel = 0;
    if (sel >= ngames) sel = ngames - 1;
    if (sel < top) top = sel;
    if (sel >= top + LIST_ROWS) top = sel - LIST_ROWS + 1;
}

static void rescan(void)
{
    library_scan_games();
    library_scan_roms();
    sel = top = 0;
}

int main(void)
{
    log_open(LOG_PATH);
    log_printf("%s %s", APP_NAME, APP_VERSION);

    mount_drives();
    settings_load(SETTINGS_PATH);
    setup_video();

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER) != 0) {
        log_printf("SDL_Init failed: %s", SDL_GetError());
        return 1;
    }
    SDL_Window *win = SDL_CreateWindow(APP_NAME, SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED,
                                       SCREEN_W, SCREEN_H, SDL_WINDOW_SHOWN);
    SDL_Surface *screen = win ? SDL_GetWindowSurface(win) : NULL;
    SDL_Surface *canvas = SDL_CreateRGBSurfaceWithFormatFrom(gfx_fb, SCREEN_W, SCREEN_H, 32, SCREEN_W * 4,
                                                             SDL_PIXELFORMAT_ARGB8888);
    if (!screen || !canvas) {
        log_printf("video setup failed: %s", SDL_GetError());
        return 1;
    }
    log_printf("video: window surface %s", SDL_GetPixelFormatName(screen->format->format));

    rescan();

    bool running = true, dirty = true;
    bool was_a = false, was_b = false, was_y = false;
    uint32_t exit_hold = 0;

    while (running) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_CONTROLLERDEVICEADDED)   { pad_added(e.cdevice.which); dirty = true; }
            if (e.type == SDL_CONTROLLERDEVICEREMOVED) { pad_removed(e.cdevice.which); dirty = true; }
            if (e.type == SDL_QUIT) running = false;
        }
        SDL_GameControllerUpdate();
        uint32_t now = SDL_GetTicks();

        bool a = button_held(SDL_CONTROLLER_BUTTON_A) || button_held(SDL_CONTROLLER_BUTTON_START);
        bool b = button_held(SDL_CONTROLLER_BUTTON_B);
        bool y = button_held(SDL_CONTROLLER_BUTTON_Y);

        /* Back + Start held for half a second: back to the dashboard */
        if (button_held(SDL_CONTROLLER_BUTTON_BACK) && button_held(SDL_CONTROLLER_BUTTON_START)) {
            if (!exit_hold) exit_hold = now;
            else if (now - exit_hold > 500) running = false;
            a = false;
        } else {
            exit_hold = 0;
        }

        if (show_request) {
            if ((a && !was_a) || (b && !was_b)) { show_request = false; dirty = true; }
        } else {
            if (dir_pressed(IN_UP, now))    { move_sel(-1); dirty = true; }
            if (dir_pressed(IN_DOWN, now))  { move_sel(1); dirty = true; }
            if (dir_pressed(IN_LEFT, now) || dir_pressed(IN_PGUP, now))  { move_sel(-LIST_ROWS); dirty = true; }
            if (dir_pressed(IN_RIGHT, now) || dir_pressed(IN_PGDN, now)) { move_sel(LIST_ROWS); dirty = true; }
            if (a && !was_a && ngames) {
                emu_config c;
                char runs[48], problem[48];
                if (launch_plan(&games[sel], &c, runs, sizeof runs, problem, sizeof problem)) {
                    log_printf("start: %s (%s)", games[sel].path, runs);
                    emu_run(&c);                   /* only comes back if the core stops */
                    log_printf("emulator stopped");
                    log_close();
                    XLaunchXBE("D:\\default.xbe");
                } else {
                    log_printf("start: %s - %s", games[sel].path, problem);
                    request("This can't start yet:", problem, NULL);
                }
                dirty = true;
            }
            if (y && !was_y) { rescan(); dirty = true; }
        }
        was_a = a; was_b = b; was_y = y;

        if (dirty) {
            draw_all();
            SDL_BlitSurface(canvas, NULL, screen, NULL);
            SDL_UpdateWindowSurface(win);
            dirty = false;
        }
        SDL_Delay(15);
    }

    log_printf("exit");
    log_close();
    SDL_Quit();
    return 0;
}
