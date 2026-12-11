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
#include "gamecfg.h"
#include "options.h"
#include "picture.h"
#include "lists.h"
#include "whd.h"

#define APP_NAME    "Amiga Xbox"
#define APP_VERSION "0.9 test"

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

static SDL_Window *win;
static SDL_Surface *screen, *canvas;

static void flip(void)
{
    SDL_BlitSurface(canvas, NULL, screen, NULL);
    SDL_UpdateWindowSurface(win);
}

static int sel, top;                    /* in view[] */

/* What the list shows: the games, the favourites, the recently played, or
 * the hard disk images (Black switches). Hard disks are only in the last:
 * they're drives for the hard drive Amiga, not games. view[] holds
 * indexes into games[]. */
enum { VIEW_ALL, VIEW_FAV, VIEW_RECENT, VIEW_HD, VIEW_COUNT };
static int view_mode;
static int view[MAX_GAMES], nview;

static void build_view(void)
{
    if (view_mode == VIEW_FAV) nview = lists_favourites(view, MAX_GAMES);
    else if (view_mode == VIEW_RECENT) nview = lists_recent(view, MAX_GAMES);
    else for (nview = 0; nview < ngames; nview++) view[nview] = nview;
    int k = 0;
    for (int i = 0; i < nview; i++)
        if ((games[view[i]].type == GAME_HARDDISK) == (view_mode == VIEW_HD)) view[k++] = view[i];
    nview = k;
    if (sel >= nview) sel = nview ? nview - 1 : 0;
    if (top > sel) top = sel;
}

/* The hard drive Amiga: one set of drives and machine options for every
 * hard disk image, kept like a game's options (configs\Hard drive Amiga_*.cfg).
 * hd[0] is the drive it last booted from. */
static game_t hd_amiga = {.path = "hard drive amiga", .name = "Hard drive Amiga", .type = GAME_HARDDISK, .ndisks = 1};
static game_cfg_t hd_setup;

static int hdf_count(void)
{
    int n = 0;
    for (int i = 0; i < ngames; i++) n += games[i].type == GAME_HARDDISK;
    return n;
}

/* the selected game's index in games[], or -1 */
static int cur_game(void) { return nview ? view[sel] : -1; }

/* the selected game's own options, read once per selection */
static game_cfg_t sel_cfg;
static int sel_cfg_for = -1;

static const game_cfg_t *selected_cfg(void)
{
    if (cur_game() < 0) return NULL;
    if (games[cur_game()].type == GAME_HARDDISK) return &hd_setup;
    if (sel_cfg_for != cur_game()) {
        gamecfg_load(&games[cur_game()], &sel_cfg);
        sel_cfg_for = cur_game();
    }
    return &sel_cfg;
}

/* the selected game's picture, loaded once the selection has stayed put
 * for a moment (so scrolling stays quick) */
#define PIC_BOX_W 180
#define PIC_BOX_H 156
static picture_t pic;
static int pic_for = -1;                 /* game it was looked for, -1 none yet */
static uint32_t pic_due;

static void picture_update(uint32_t now, bool *dirty)
{
    int g = cur_game();
    if (g == pic_for || now < pic_due) return;
    char path[MAX_PATH];
    pic.w = pic.h = 0;
    if (g >= 0 && picture_find(&games[g], path, sizeof path) && !picture_load(path, &pic, PIC_BOX_W, PIC_BOX_H))
        log_printf("picture: can't read %s", path);
    pic_for = g;
    *dirty = true;
}

/* a big letter over the list for a moment after jumping to it */
static char jump_letter[2];
static uint32_t jump_until;

static char letter_of(int game)
{
    char c = games[game].name[0];
    if (c >= 'a' && c <= 'z') c -= 32;
    return c >= 'A' && c <= 'Z' ? c : '#';
}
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
    static const char *const names[VIEW_COUNT] = {"Games", "Favourites", "Recently played", "Hard drives"};
    snprintf(title, sizeof title, "%s (%d)", names[view_mode], nview);
    gfx_window(LIST_X0, LIST_Y0, LIST_X1, LIST_Y1, title, true, true);
    int ix0 = LIST_X0 + 8, iy0 = LIST_Y0 + 24, iw = LIST_X1 - LIST_X0 - 16;

    if (!nview && view_mode == VIEW_HD) {
        int y = iy0 + 8;
        gfx_text(ix0, y, "No hard disk images (.hdf).", COL_WHITE, iw); y += 36;
        gfx_text(ix0, y, "Put them in:", COL_WHITE, iw); y += 20;
        for (int i = 0; i < settings.nhdf_dirs; i++, y += 18)
            gfx_text(ix0 + 16, y, settings.hdf_dirs[i], COL_ORANGE, iw - 16);
        y += 18;
        gfx_text(ix0, y, "then press Y and look again.", COL_WHITE, iw); y += 36;
        gfx_text(ix0, y, "Black: back to the games.", COL_WHITE, iw);
        return;
    }
    if (ngames > hdf_count() && !nview) {
        int y = iy0 + 8;
        if (view_mode == VIEW_FAV) {
            gfx_text(ix0, y, "No favourites yet.", COL_WHITE, iw); y += 36;
            gfx_text(ix0, y, "In the full list, White makes", COL_WHITE, iw); y += 18;
            gfx_text(ix0, y, "the selected game a favourite.", COL_WHITE, iw); y += 36;
        } else {
            gfx_text(ix0, y, "Nothing played yet.", COL_WHITE, iw); y += 36;
        }
        gfx_text(ix0, y, "Black: back to all the games.", COL_WHITE, iw);
        return;
    }
    if (!nview) {
        int y = iy0 + 8;
        gfx_text(ix0, y, "No games found.", COL_WHITE, iw); y += 36;
        gfx_text(ix0, y, "Put .adf .lha .zip files in:", COL_WHITE, iw); y += 20;
        for (int i = 0; i < settings.ngame_dirs; i++, y += 18)
            gfx_text(ix0 + 16, y, settings.game_dirs[i], COL_ORANGE, iw - 16);
        y += 18;
        gfx_text(ix0, y, "or edit D:\\amiga-xbox.ini,", COL_WHITE, iw); y += 18;
        gfx_text(ix0, y, "then press Y to look again.", COL_WHITE, iw); y += 36;
        char d[48];
        snprintf(d, sizeof d, "Drives found: %s", drives_found);
        gfx_text(ix0, y, d, COL_WHITE, iw); y += 36;
        if (hdf_count()) gfx_text(ix0, y, "Black: hard drives.", COL_WHITE, iw);
        return;
    }
    for (int r = 0; r < LIST_ROWS && top + r < nview; r++) {
        int i = top + r, g = view[i], y = iy0 + r * ROW_H;
        bool is_sel = i == sel;
        if (is_sel) gfx_fill(LIST_X0 + 4, y, LIST_X1 - LIST_X0 - 7 - 14, ROW_H, COL_ORANGE);
        if (lists_is_fav(g)) {                  /* a small diamond */
            uint32_t c = is_sel ? COL_BLACK : COL_ORANGE;
            for (int k = 0; k < 4; k++) gfx_fill(ix0 + 3 - k, y + 5 + k, 1 + 2 * k, 1, c);
            for (int k = 0; k < 3; k++) gfx_fill(ix0 + 1 + k, y + 9 + k, 5 - 2 * k, 1, c);
        }
        gfx_text(ix0 + 12, y + 1, games[g].name, is_sel ? COL_BLACK : COL_WHITE, iw - 28);
    }
    if (jump_letter[0]) {                       /* the letter just jumped to */
        int bw = 8 * 4 + 32, bh = 16 * 4 + 24, bx0 = (LIST_X0 + LIST_X1) / 2 - bw / 2, by = (LIST_Y0 + LIST_Y1) / 2 - bh / 2;
        gfx_fill(bx0, by, bw, bh, COL_WHITE);
        gfx_fill(bx0 + 3, by + 3, bw - 6, bh - 6, COL_BLUE);
        gfx_text_big(bx0 + 16, by + 12, jump_letter, COL_WHITE, 4);
    }
    /* scroll bar */
    int bx = LIST_X1 - 16, by0 = iy0, bh = LIST_ROWS * ROW_H;
    gfx_fill(bx, by0, 10, bh, COL_WHITE);
    if (nview > LIST_ROWS) {
        int kh = bh * LIST_ROWS / nview;
        if (kh < 12) kh = 12;
        int ky = by0 + (bh - kh) * top / (nview - LIST_ROWS);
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
    if (cur_game() >= 0) {
        const game_t *g = &games[cur_game()];
        int n = wrap_text(x, y, cols, 4, g->name, COL_ORANGE);
        y += n * 18 + 8;
        char sz[24], line[64], runs[48], problem[48];
        emu_config c;
        format_size(sz, sizeof sz, g->size);
        if (g->ndisks > 1) snprintf(line, sizeof line, "%d floppy disks", g->ndisks);
        else               snprintf(line, sizeof line, "%s", game_type_name(g->type));
        gfx_text(x, y, line, COL_WHITE, cols * 8); y += 18;
        gfx_text(x, y, sz, COL_WHITE, cols * 8); y += 18;
        if (launch_plan(g, selected_cfg(), &c, runs, sizeof runs, problem, sizeof problem))
            y += 18 * wrap_text(x, y, cols, 2, runs, COL_WHITE);
        else
            y += 18 * wrap_text(x, y, cols, 2, problem, COL_ORANGE);
        const char *slash = strrchr(g->path, '\\');
        char folder[MAX_PATH];
        str_copy(folder, sizeof folder, g->path);
        if (slash) folder[slash - g->path] = 0;
        wrap_text(x, y, cols, (y1 - 8 - y) / 18, folder, COL_WHITE);
    }

    y0 = 244; y1 = LIST_Y1;
    if (view_mode == VIEW_HD && cur_game() >= 0) {
        /* what A starts: the selected image as DH0:, the rest as set up with X */
        gfx_window(SIDE_X0, y0, SIDE_X1, y1, "Hard drive Amiga", false, false);
        y = y0 + 26;
        for (int d = 0; d < 4; d++, y += 18) {
            const char *p = d == 0 ? games[cur_game()].path : hd_setup.hd[d];
            if (d && !str_icmp(p, games[cur_game()].path)) p = "";      /* already DH0: */
            const char *slash = strrchr(p, '\\');
            char line[64];
            snprintf(line, sizeof line, "DH%d: %s", d, p[0] ? (slash ? slash + 1 : p) : "-");
            gfx_text(x, y, line, d == 0 ? COL_ORANGE : COL_WHITE, cols * 8);
        }
        int nwhd = 0;
        for (int i = 0; i < ngames; i++) nwhd += games[i].type == GAME_WHDLOAD;
        char line[64];
        if (!nwhd) snprintf(line, sizeof line, "WHDGames: no .lha games");
        else snprintf(line, sizeof line, "WHDGames: %s (%d)", hd_setup.whdgames == 0 ? "off" : "on", nwhd);
        gfx_text(x, y + 6, line, COL_WHITE, cols * 8);
        y += 40;
        gfx_text(x, y, "A: start from it", COL_WHITE, cols * 8);
        gfx_text(x, y + 18, "X: drives, options", COL_WHITE, cols * 8);
        return;
    }

    /* the game's picture - or the Kickstarts while one is missing */
    struct { int ver; const char *model; const char *label; } need[] = {
        {34, NULL, "1.3  (A500 games)"},
        {40, "A1200", "3.x  A1200 (AGA)"},
    };
    bool all_kicks = true;
    for (size_t k = 0; k < sizeof need / sizeof need[0]; k++)
        if (!library_have_kick(need[k].ver, need[k].model) &&
            !(need[k].ver == 40 && (library_have_kick(47, "A1200") || library_have_kick(39, "A1200"))))
            all_kicks = false;
    if (all_kicks && cur_game() >= 0) {
        gfx_window(SIDE_X0, y0, SIDE_X1, y1, "Picture", false, false);
        int bx0 = SIDE_X0 + 4, bx1 = SIDE_X1 - 4, by0 = y0 + 20, by1 = y1 - 4;
        if (pic_for == cur_game() && pic.w) {
            gfx_blit((bx0 + bx1 - pic.w) / 2, (by0 + by1 - pic.h) / 2, pic.px, pic.w, pic.h);
        } else if (pic_for == cur_game()) {
            y = y0 + 30;
            y += 18 * wrap_text(x, y, cols, 2, "Shown after you play it.", COL_WHITE) + 10;
            wrap_text(x, y, cols, 5, "Box art: a .png or .jpg named like the game, next to it or in the boxart folder.", COL_WHITE);
        }
        return;
    }
    gfx_window(SIDE_X0, y0, SIDE_X1, y1, "Kickstarts", false, false);
    y = y0 + 26;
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
    gfx_text(LIST_X0, 438, view_mode == VIEW_HD ? "A Start  X Drives  Y Settings  Black List"
                                                : "A Start  X Options  Y Settings  White Fav  Black List", COL_WHITE, 0);
    if (n) snprintf(line, sizeof line, "Pad: port %s", ports);
    else   snprintf(line, sizeof line, "No pad found");
    gfx_text(SIDE_X1 - gfx_text_width(line), 438, line, n ? COL_WHITE : COL_ORANGE, 0);
}

static void draw_request(void)
{
    int x0 = 104, x1 = 536, y0 = 150, y1 = 330;
    gfx_window(x0, y0, x1, y1, "Amiga Xbox Request", false, false);
    int x = x0 + 16, y = y0 + 32, cols = (x1 - x0 - 32) / 8;
    y += 18 * wrap_text(x, y, cols, 2, cur_game() >= 0 ? games[cur_game()].name : "", COL_ORANGE) + 10;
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

/* ------------------------------------------------------------ option screens */

/* Kickstarts and hard drive images that can be picked in a choice row */
static int kick_list[MAX_ROMS], nkick;
static int hdf_list[256], nhdf;
static const game_t *opt_game;          /* the game whose options are shown */
static int opt_model = -1;              /* its model as currently chosen (-1 auto) */

static void build_lists(void)
{
    nkick = 0;
    for (int i = 0; i < nroms && nkick < MAX_ROMS; i++)
        if (roms[i].known && !roms[i].encrypted && roms[i].ver > 0) kick_list[nkick++] = i;
    nhdf = 0;
    for (int i = 0; i < ngames && nhdf < 256; i++)
        if (games[i].type == GAME_HARDDISK) hdf_list[nhdf++] = i;
}

static int kick_index(const char *file)
{
    for (int i = 0; i < nkick; i++)
        if (!str_icmp(roms[kick_list[i]].file, file)) return i + 1;
    return 0;
}

static int hdf_index(const char *path)
{
    for (int i = 0; i < nhdf; i++)
        if (!str_icmp(games[hdf_list[i]].path, path)) return i + 1;
    return 0;
}

enum {
    S_MOUSE_SPEED = 1, S_DEADZONE, S_PICTURE, S_LINES, S_SHIFT, S_TV, S_KICK500, S_KICK1200, S_FLOPPY,
    S_SOUND, S_FILTER, S_SANDBOX, S_RESCAN,
    G_MODEL = 40, G_KICK, G_CPU, G_CHIP, G_SLOW, G_FAST, G_SCREEN, G_NTSC, G_DRIVES, G_JOY,
    G_DH0, G_DH1, G_DH2, G_DH3, G_SANDBOX, G_WHDINSTALL, G_AUTO, G_START,
    H_BOOT, H_WHDGAMES,
};

static const char *opt_name(const opt_t *o, int i, char *buf, size_t n)
{
    static const char *picture[] = {"Fit the whole picture", "Sharp (may cut edges)"};
    static const char *tv[] = {"The console's own", "PAL 50 Hz, 576 lines", "PAL 50 Hz, 480 lines"};
    static const char *floppy[] = {"Like a real drive", "2x faster", "4x faster", "8x faster"};
    static const char *onoff[] = {"On", "Off"};
    static const char *model[] = {"A500", "A1200"};
    static const char *cpu[] = {"Normal", "2x faster", "4x faster"};
    static const char *chip[] = {"512K", "1 MB", "2 MB"};
    static const char *slow[] = {"None", "512K"};
    static const char *fast[] = {"None", "1 MB", "2 MB", "4 MB", "8 MB"};
    static const char *scr[] = {"Low res (games)", "High res (Workbench)"};
    static const char *std[] = {"PAL 50 Hz", "NTSC 60 Hz"};
    static const char *joy[] = {"Port 2 (normal)", "Port 1 (mouse port)"};
    const game_t *g = opt_game;
    int hd = g && (g->type == GAME_HARDDISK || g->type == GAME_WHDLOAD);
    int m = opt_model >= 0 ? opt_model : g ? launch_auto_model(g) : 0;
    switch (o->id) {
    case S_MOUSE_SPEED: snprintf(buf, n, "%d%%", i); return buf;
    case S_DEADZONE:    snprintf(buf, n, "%d%% of a push", i * 100 / 32767); return buf;
    case S_LINES:       snprintf(buf, n, "%d lines", i); return buf;
    case S_SHIFT:
        if (!i) return "middle";
        snprintf(buf, n, "%s %d", i > 0 ? "up" : "down", i > 0 ? i : -i);
        return buf;
    case S_PICTURE: return picture[i];
    case S_TV:      return tv[i];
    case S_FLOPPY:  return floppy[i];
    case S_SOUND:   return onoff[i];
    case S_SANDBOX: return i ? "Off" : "On (hard disk games)";
    case S_FILTER:  return i ? "Off (brighter)" : "Like a real Amiga";
    case G_SANDBOX: {
        static const char *sb[] = {"Off", "On"};
        if (!i) { snprintf(buf, n, "Automatic (%s)", hd && !settings.sandbox_off ? "On" : "Off"); return buf; }
        return sb[i - 1];
    }
    case S_KICK500: case S_KICK1200: case G_KICK: {
        if (i > 0) {
            const rom_t *r = &roms[kick_list[i - 1]];
            snprintf(buf, n, "%s  %s", r->desc, r->file);
            return buf;
        }
        int km = o->id == S_KICK500 ? 0 : o->id == S_KICK1200 ? 1 : m;
        const rom_t *r = o->id == G_KICK ? launch_auto_rom(km) : NULL;
        if (o->id != G_KICK) {   /* Settings: automatic ignores the setting itself */
            char keep[64];
            char *setting = km == 0 ? settings.kick_a500 : settings.kick_a1200;
            str_copy(keep, sizeof keep, setting);
            setting[0] = 0;
            r = launch_auto_rom(km);
            str_copy(setting, 64, keep);
        }
        snprintf(buf, n, "Automatic (%s)", r ? r->desc : "none found");
        return buf;
    }
    case G_MODEL:
        if (!i) { snprintf(buf, n, "Automatic (%s)", model[launch_auto_model(g)]); return buf; }
        return model[i - 1];
    case G_CPU:
        if (!i) { snprintf(buf, n, "Automatic (%s)", cpu[hd ? 1 : 0]); return buf; }
        return cpu[i - 1];
    case G_CHIP:
        if (!i) { snprintf(buf, n, "Automatic (%s)", m == 1 ? "2 MB" : "512K"); return buf; }
        return chip[i - 1];
    case G_SLOW:
        if (!i) { snprintf(buf, n, "Automatic (%s)", m == 1 ? "None" : "512K"); return buf; }
        return slow[i - 1];
    case G_FAST:
        if (!i) { snprintf(buf, n, "Automatic (%s)", hd ? "8 MB" : "None"); return buf; }
        return fast[i - 1];
    case G_SCREEN:
        if (!i) { snprintf(buf, n, "Automatic (%s)", hd ? "High res" : "Low res"); return buf; }
        return scr[i - 1];
    case G_NTSC:
        if (!i) return "Automatic (PAL 50 Hz)";
        return std[i - 1];
    case G_DRIVES:
        if (!i) { snprintf(buf, n, "Automatic (%d)", g && g->ndisks > 1 ? 2 : 1); return buf; }
        snprintf(buf, n, "%d", i);
        return buf;
    case G_JOY: return joy[i];
    case H_BOOT: {                     /* every image, no "none": it boots from it */
        const char *path = nhdf ? games[hdf_list[i]].path : "", *slash = strrchr(path, '\\');
        return slash ? slash + 1 : path;
    }
    case H_WHDGAMES: {
        int nwhd = 0;
        for (int k = 0; k < ngames; k++) nwhd += games[k].type == GAME_WHDLOAD;
        if (i) return "Off";
        snprintf(buf, n, nwhd ? "On (%d .lha games)" : "On (no .lha games yet)", nwhd);
        return buf;
    }
    case G_DH0: case G_DH1: case G_DH2: case G_DH3:
        if (o->kind == OPT_TEXT) return g && g->type == GAME_WHDLOAD ? "WHDLoad boot disk" : "This game";
        if (!i) return "None";
        {
            const char *path = games[hdf_list[i - 1]].path, *slash = strrchr(path, '\\');
            return slash ? slash + 1 : path;
        }
    }
    return "";
}

/* Runs an options window until B (returns -1) or an action row is chosen
 * (returns its id). sel is kept between calls. */
static int preview_once;                 /* PC preview: draw once and return */

static int run_options(const char *title, opt_t *opts, int n, int *sel_io, void (*changed)(opt_t *o))
{
    int osel = *sel_io;
    bool was_a = true, was_b = true;     /* the press that opened it doesn't count */
    for (;;) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_CONTROLLERDEVICEADDED)   pad_added(e.cdevice.which);
            if (e.type == SDL_CONTROLLERDEVICEREMOVED) pad_removed(e.cdevice.which);
        }
        SDL_GameControllerUpdate();
        uint32_t now = SDL_GetTicks();
        bool a = button_held(SDL_CONTROLLER_BUTTON_A);
        bool b = button_held(SDL_CONTROLLER_BUTTON_B);
        bool up = dir_pressed(IN_UP, now), down = dir_pressed(IN_DOWN, now);
        bool left = dir_pressed(IN_LEFT, now), right = dir_pressed(IN_RIGHT, now);
        if (up) osel = (osel + n - 1) % n;
        if (down) osel = (osel + 1) % n;
        if ((left || right) && options_change(&opts[osel], left ? -1 : 1) && changed) changed(&opts[osel]);
        if (a && !was_a) {
            if (opts[osel].kind == OPT_ACTION) { *sel_io = osel; return opts[osel].id; }
            if (opts[osel].kind == OPT_CHOICE && options_change(&opts[osel], 1) && changed) changed(&opts[osel]);
        }
        if (b && !was_b) { *sel_io = osel; return -1; }
        was_a = a;
        was_b = b;

        gfx_screen(BAR_Y, APP_NAME "  " APP_VERSION, video_info);
        options_draw(title, opts, n, osel);
        gfx_text(LIST_X0, 438, "Left/Right change   A choose   B save and close", COL_WHITE, 0);
        flip();
        if (preview_once) { *sel_io = osel; return -1; }
        SDL_Delay(15);
    }
}

#define CHOICE(id_, label_, count_, help_) {OPT_CHOICE, label_, help_, 0, count_, opt_name, 0, 0, 0, id_}
#define SLIDER(id_, label_, min_, max_, step_, help_) {OPT_SLIDER, label_, help_, 0, 0, opt_name, min_, max_, step_, id_}
#define ACTION(id_, label_, help_) {OPT_ACTION, label_, help_, 0, 0, NULL, 0, 0, 0, id_}

static void settings_screen(void)
{
    build_lists();
    /* where the Sandbox: drive's folder is, shown as its help line */
    static char sandbox_help[96];
    const char *sb = library_sandbox_dir();
    snprintf(sandbox_help, sizeof sandbox_help, "Shows on the Workbench as Sandbox: - %s", sb ? sb : "no games folder");
    opt_game = NULL;
    opt_model = -1;
    opt_t o[] = {
        SLIDER(S_MOUSE_SPEED, "Mouse speed", 10, 400, 10, "How fast the right stick moves the pointer."),
        SLIDER(S_DEADZONE, "Mouse dead zone", 1000, 24000, 500, "Raise it if the pointer moves on its own (stick drift)."),
        CHOICE(S_PICTURE, "Picture", 2, "Sharp doubles every line exactly; fit shows all of a tall screen."),
        SLIDER(S_LINES, "Picture height (fit)", 160, 240, 2, "Lower it if your TV cuts off the top and bottom."),
        SLIDER(S_SHIFT, "Picture position", -40, 40, 2, "Moves the picture up or down (also live in a game's Start menu)."),
        CHOICE(S_TV, "TV signal in games", 3, "PAL 50 Hz for PAL games; 576 lines shows every Amiga line exactly."),
        CHOICE(S_KICK500, "A500 Kickstart", nkick + 1, "Used for A500 (floppy) games, unless a game has its own."),
        CHOICE(S_KICK1200, "A1200 Kickstart", nkick + 1, "Used for AGA games and hard disk images (.hdf)."),
        CHOICE(S_FLOPPY, "Floppy speed", 4, "Faster loading; a few games need a real drive's speed."),
        CHOICE(S_SOUND, "Sound", 2, NULL),
        CHOICE(S_FILTER, "Sound filter", 2, "The Amiga's own low-pass filters; off sounds brighter but harsher."),
        CHOICE(S_SANDBOX, "Sandbox folder", 2, sandbox_help),
        ACTION(S_RESCAN, "Look for games and Kickstarts again", "Reads the game and ROM folders again."),
    };
    int n = sizeof o / sizeof o[0];
    for (int i = 0; i < n; i++) {
        switch (o[i].id) {
        case S_MOUSE_SPEED: o[i].value = settings.mouse_speed; break;
        case S_DEADZONE:    o[i].value = settings.mouse_deadzone / 500 * 500; break;
        case S_PICTURE:     o[i].value = settings.picture_sharp ? 1 : 0; break;
        case S_LINES:       o[i].value = settings.picture_lines; break;
        case S_SHIFT:       o[i].value = settings.picture_shift; break;
        case S_TV:          o[i].value = !settings.video_pal ? 0 : settings.pal_lines == 480 ? 2 : 1; break;
        case S_KICK500:     o[i].value = kick_index(settings.kick_a500); break;
        case S_KICK1200:    o[i].value = kick_index(settings.kick_a1200); break;
        case S_FLOPPY:      o[i].value = settings.floppy_speed >= 800 ? 3 : settings.floppy_speed >= 400 ? 2 :
                                         settings.floppy_speed >= 200 ? 1 : 0; break;
        case S_SOUND:       o[i].value = settings.sound_off ? 1 : 0; break;
        case S_SANDBOX:     o[i].value = settings.sandbox_off ? 1 : 0; break;
        case S_FILTER:      o[i].value = settings.sound_filter_off ? 1 : 0; break;
        }
    }
    int was_pal = settings.video_pal, was_lines = settings.pal_lines, osel = 0;
    for (;;) {
        int r = run_options("Settings", o, n, &osel, NULL);
        for (int i = 0; i < n; i++) {
            int v = o[i].value;
            switch (o[i].id) {
            case S_MOUSE_SPEED: settings.mouse_speed = v; break;
            case S_DEADZONE:    settings.mouse_deadzone = v; break;
            case S_PICTURE:     settings.picture_sharp = v; break;
            case S_LINES:       settings.picture_lines = v; break;
            case S_SHIFT:       settings.picture_shift = v; break;
            case S_TV: {
                /* PAL as before stays on; anything new is tried and asked
                 * about when the next game starts */
                int lines = v == 2 ? 480 : 576;
                settings.video_pal = !v ? 0 : was_pal == 1 && lines == was_lines ? 1 : 2;
                if (v) settings.pal_lines = lines;
                break;
            }
            case S_KICK500:     str_copy(settings.kick_a500, sizeof settings.kick_a500, v ? roms[kick_list[v - 1]].file : ""); break;
            case S_KICK1200:    str_copy(settings.kick_a1200, sizeof settings.kick_a1200, v ? roms[kick_list[v - 1]].file : ""); break;
            case S_FLOPPY:      settings.floppy_speed = 100 << v; break;
            case S_SOUND:       settings.sound_off = v; break;
            case S_SANDBOX:     settings.sandbox_off = v; break;
            case S_FILTER:      settings.sound_filter_off = v; break;
            }
        }
        settings_save_all();
        if (r != S_RESCAN) break;
        library_scan_games();
        library_scan_roms();
        lists_load();
        build_lists();
        sel = top = 0;
        build_view();
        sel_cfg_for = pic_for = -1;
        for (int i = 0; i < n; i++) {
            if (o[i].id == S_KICK500)  { o[i].count = nkick + 1; o[i].value = kick_index(settings.kick_a500); }
            if (o[i].id == S_KICK1200) { o[i].count = nkick + 1; o[i].value = kick_index(settings.kick_a1200); }
        }
    }
}

/* The machine options both option screens share: config -> rows */
static void cfg_to_opts(const game_cfg_t *gc, opt_t *o, int n)
{
    for (int i = 0; i < n; i++) {
        switch (o[i].id) {
        case G_MODEL:  o[i].value = gc->model + 1; break;
        case G_KICK:   o[i].value = kick_index(gc->kick); break;
        case G_CPU:    o[i].value = gc->cpu_speed + 1; break;
        case G_CHIP:   o[i].value = gc->chip_kb == 512 ? 1 : gc->chip_kb == 1024 ? 2 : gc->chip_kb == 2048 ? 3 : 0; break;
        case G_SLOW:   o[i].value = gc->slow_kb == 0 ? 1 : gc->slow_kb == 512 ? 2 : 0; break;
        case G_FAST:   o[i].value = gc->fast_mb == GC_AUTO ? 0 : gc->fast_mb == 0 ? 1 : gc->fast_mb == 1 ? 2 :
                                    gc->fast_mb == 2 ? 3 : gc->fast_mb == 4 ? 4 : 5; break;
        case G_SCREEN: o[i].value = gc->hires + 1; break;
        case G_NTSC:   o[i].value = gc->ntsc + 1; break;
        case G_DRIVES: o[i].value = gc->drives == GC_AUTO ? 0 : gc->drives; break;
        case G_JOY:    o[i].value = gc->joy_port ? 1 : 0; break;
        case G_SANDBOX: o[i].value = gc->sandbox + 1; break;
        case H_WHDGAMES: o[i].value = gc->whdgames == 0 ? 1 : 0; break;
        case G_DH0: case G_DH1: case G_DH2: case G_DH3: o[i].value = hdf_index(gc->hd[o[i].id - G_DH0]); break;
        }
    }
}

/* ... and rows -> config (drives in G_DH0-3 rows; hd[] left alone otherwise) */
static void opts_to_cfg(const opt_t *o, int n, game_cfg_t *gc)
{
    static const int fast_mb[] = {GC_AUTO, 0, 1, 2, 4, 8};
    static const int chip_kb[] = {GC_AUTO, 512, 1024, 2048};
    static const int slow_kb[] = {GC_AUTO, 0, 512};
    for (int i = 0; i < n; i++) {
        int v = o[i].value;
        switch (o[i].id) {
        case G_MODEL:  gc->model = v - 1; break;
        case G_KICK:   str_copy(gc->kick, sizeof gc->kick, v ? roms[kick_list[v - 1]].file : ""); break;
        case G_CPU:    gc->cpu_speed = v - 1; break;
        case G_CHIP:   gc->chip_kb = chip_kb[v]; break;
        case G_SLOW:   gc->slow_kb = slow_kb[v]; break;
        case G_FAST:   gc->fast_mb = fast_mb[v]; break;
        case G_SCREEN: gc->hires = v - 1; break;
        case G_NTSC:   gc->ntsc = v - 1; break;
        case G_DRIVES: gc->drives = v ? v : GC_AUTO; break;
        case G_JOY:    gc->joy_port = v; break;
        case G_SANDBOX: gc->sandbox = v - 1; break;
        case H_WHDGAMES: gc->whdgames = v ? 0 : GC_AUTO; break;
        case G_DH0: case G_DH1: case G_DH2: case G_DH3:
            gc->hd[o[i].id - G_DH0][0] = 0;
            if (o[i].kind == OPT_CHOICE && v) str_copy(gc->hd[o[i].id - G_DH0], MAX_PATH, games[hdf_list[v - 1]].path);
            break;
        }
    }
}

static void game_options_changed(opt_t *o)
{
    if (o->id == G_MODEL) opt_model = o->value - 1;
}

/* Returns true if the game should start now. */
static bool options_install;             /* the options asked to install WHDLoad */

static bool game_options_screen(const game_t *g)
{
    build_lists();
    /* a hard disk game is already DH0:, so it isn't offered for the others */
    for (int i = 0; i < nhdf; i++)
        if (&games[hdf_list[i]] == g) {
            memmove(&hdf_list[i], &hdf_list[i + 1], (nhdf - i - 1) * sizeof hdf_list[0]);
            nhdf--;
            break;
        }
    game_cfg_t gc;
    gamecfg_load(g, &gc);
    opt_game = g;
    opt_model = gc.model;
    bool hd = g->type == GAME_HARDDISK || g->type == GAME_WHDLOAD;
    opt_t o[] = {
        CHOICE(G_MODEL, "Amiga", 3, "A500: 68000, ECS. A1200: 68020, AGA."),
        CHOICE(G_KICK, "Kickstart", nkick + 1, "Which Kickstart ROM this game starts with."),
        CHOICE(G_CPU, "CPU speed", 4, "Faster helps Workbench and 3D games; some old games break."),
        CHOICE(G_CHIP, "Chip RAM", 4, "Graphics and sound memory."),
        CHOICE(G_SLOW, "Slow RAM", 3, "The A500's 512K trapdoor expansion (only beside 512K chip)."),
        CHOICE(G_FAST, "Fast RAM", 6, "Extra memory for Workbench and WHDLoad."),
        CHOICE(G_SCREEN, "Screen", 3, "High res shows Workbench's 640-pixel screens in full."),
        CHOICE(G_NTSC, "Amiga video", 3, "NTSC runs the Amiga at 60 Hz, for American games."),
        CHOICE(G_DRIVES, "Floppy drives", 5, "Some games read their second disk from DF1:."),
        CHOICE(G_JOY, "Pad plugged into", 2, "A few games read the joystick in port 1."),
        CHOICE(G_DH0, "Hard drive DH0:", nhdf + 1, "Hard disk images (.hdf) from your game folders."),
        CHOICE(G_DH1, "Hard drive DH1:", nhdf + 1, "Add a second drive, e.g. games for Workbench."),
        CHOICE(G_DH2, "Hard drive DH2:", nhdf + 1, NULL),
        CHOICE(G_DH3, "Hard drive DH3:", nhdf + 1, NULL),
        CHOICE(G_SANDBOX, "Sandbox folder", 3, "The Xbox folder shown in the Amiga as Sandbox: (see Settings)."),
        ACTION(G_WHDINSTALL, "Install WHDLoad on this disk",
               "Copies WHDLoad from _whdload.hdf, for WHDGames: on Workbench."),
        ACTION(G_AUTO, "Set everything back to automatic", NULL),
        ACTION(G_START, "Start the game", NULL),
    };
    int n = sizeof o / sizeof o[0];
    /* installing WHDLoad: for hard disks (Workbench), with the boot disk there */
    char boot[MAX_PATH];
    if (g->type != GAME_HARDDISK || !whd_boot_disk(boot, sizeof boot))
        for (int i = 0; i < n; i++)
            if (o[i].id == G_WHDINSTALL) { memmove(&o[i], &o[i + 1], (n - i - 1) * sizeof o[0]); n--; break; }
    cfg_to_opts(&gc, o, n);
    for (int i = 0; i < n; i++)
        if (o[i].id == G_DH0 && hd) {
            o[i].kind = OPT_TEXT;
            o[i].help = g->type == GAME_WHDLOAD ? "WHDLoad games start from _whdload.hdf; the game is Game:."
                                                : "A hard disk game is always DH0:.";
        }
    char title[112];
    snprintf(title, sizeof title, "Options: %s", g->name);
    int osel = 0, r;
    for (;;) {
        r = run_options(title, o, n, &osel, game_options_changed);
        if (r != G_AUTO) break;
        for (int i = 0; i < n; i++) if (o[i].kind == OPT_CHOICE) o[i].value = 0;
        opt_model = -1;
    }
    gamecfg_defaults(&gc);
    opts_to_cfg(o, n, &gc);
    /* the same image can't be opened twice: keep it in the first slot only */
    for (int i = 0; i < 4; i++) {
        if (!gc.hd[i][0]) continue;
        bool dup = hd && !str_icmp(gc.hd[i], g->path);
        for (int j = 0; j < i && !dup; j++) dup = !str_icmp(gc.hd[i], gc.hd[j]);
        if (dup) gc.hd[i][0] = 0;
    }
    gamecfg_save(g, &gc);
    sel_cfg_for = -1;
    opt_game = NULL;
    opt_model = -1;
    options_install = r == G_WHDINSTALL;
    return r == G_START;
}

/* The hard drive Amiga's drives and options (X in the Hard drives list),
 * starting from the image selected there as DH0:. Returns G_START,
 * G_WHDINSTALL or -1 (closed); *boot_out gets the DH0: image. */
static int hd_setup_screen(int boot, int *boot_out)
{
    *boot_out = boot;
    build_lists();
    if (!nhdf) return -1;
    /* the first time, take on the options this image had on its own (0.8) */
    if (gamecfg_is_auto(&hd_setup)) {
        gamecfg_load(&games[boot], &hd_setup);
        hd_setup.hd[0][0] = 0;
    }
    opt_game = &hd_amiga;
    opt_model = hd_setup.model;
    opt_t o[] = {
        CHOICE(H_BOOT, "DH0: (starts from)", nhdf, "The hard disk the Amiga boots from, e.g. Workbench."),
        CHOICE(G_DH1, "DH1:", nhdf + 1, "More drives: a games .hdf, another Workbench..."),
        CHOICE(G_DH2, "DH2:", nhdf + 1, NULL),
        CHOICE(G_DH3, "DH3:", nhdf + 1, NULL),
        CHOICE(H_WHDGAMES, "WHDGames: drive", 2, "Your .lha games, unpacked, as a drive on Workbench."),
        CHOICE(G_SANDBOX, "Sandbox folder", 3, "The Xbox folder shown in the Amiga as Sandbox: (see Settings)."),
        CHOICE(G_MODEL, "Amiga", 3, "A500: 68000, ECS. A1200: 68020, AGA."),
        CHOICE(G_KICK, "Kickstart", nkick + 1, "Which Kickstart ROM it starts with."),
        CHOICE(G_CPU, "CPU speed", 4, "Faster helps Workbench and 3D games; some old games break."),
        CHOICE(G_CHIP, "Chip RAM", 4, "Graphics and sound memory."),
        CHOICE(G_SLOW, "Slow RAM", 3, "The A500's 512K trapdoor expansion (only beside 512K chip)."),
        CHOICE(G_FAST, "Fast RAM", 6, "Extra memory for Workbench and WHDLoad."),
        CHOICE(G_SCREEN, "Screen", 3, "High res shows Workbench's 640-pixel screens in full."),
        CHOICE(G_NTSC, "Amiga video", 3, "NTSC runs the Amiga at 60 Hz, for American games."),
        CHOICE(G_JOY, "Pad plugged into", 2, "A few games read the joystick in port 1."),
        ACTION(G_WHDINSTALL, "Install WHDLoad on DH0:", "Copies WHDLoad from _whdload.hdf, so WHDGames: works there."),
        ACTION(G_AUTO, "Machine options back to automatic", "The drives stay as they are."),
        ACTION(G_START, "Start the hard drive Amiga", NULL),
    };
    int n = sizeof o / sizeof o[0];
    char whd_boot[MAX_PATH];
    if (!whd_boot_disk(whd_boot, sizeof whd_boot))
        for (int i = 0; i < n; i++)
            if (o[i].id == G_WHDINSTALL) { memmove(&o[i], &o[i + 1], (n - i - 1) * sizeof o[0]); n--; break; }
    cfg_to_opts(&hd_setup, o, n);
    for (int i = 0; i < n; i++)
        if (o[i].id == H_BOOT)
            for (int k = 0; k < nhdf; k++)
                if (hdf_list[k] == boot) o[i].value = k;
    int osel = 0, r;
    for (;;) {
        r = run_options("Hard drive Amiga", o, n, &osel, game_options_changed);
        if (r != G_AUTO) break;
        for (int i = 0; i < n; i++)
            if (o[i].kind == OPT_CHOICE && o[i].id >= G_MODEL && o[i].id <= G_SANDBOX && o[i].id != G_DH1 &&
                o[i].id != G_DH2 && o[i].id != G_DH3)
                o[i].value = 0;
        opt_model = -1;
    }
    game_cfg_t gc;
    gamecfg_defaults(&gc);
    opts_to_cfg(o, n, &gc);
    for (int i = 0; i < n; i++)
        if (o[i].id == H_BOOT) *boot_out = hdf_list[o[i].value];
    str_copy(gc.hd[0], MAX_PATH, games[*boot_out].path);
    /* an image can only be opened once: keep it in its first slot */
    for (int i = 1; i < 4; i++)
        for (int j = 0; j < i && gc.hd[i][0]; j++)
            if (!str_icmp(gc.hd[i], gc.hd[j])) gc.hd[i][0] = 0;
    hd_setup = gc;
    gamecfg_save(&hd_amiga, &hd_setup);
    opt_game = NULL;
    opt_model = -1;
    return r;
}

/* ------------------------------------------------------------ main */

/* WHDLoad .lha: unpacked the first time, with a progress window */
static void unpack_progress(int pct, void *data)
{
    static uint32_t last;
    uint32_t now = SDL_GetTicks();
    if (now - last < 100 && pct < 100) return;
    last = now;
    char line[48];
    snprintf(line, sizeof line, "%d%%", pct);
    request("Unpacking the WHDLoad game...", line, (const char *)data);
    draw_all();
    flip();
}

static bool unpack_whdload(const game_t *g, char *problem, size_t n)
{
    unpack_progress(0, "(only the first time)");
    bool ok = whd_prepare(g, problem, n, unpack_progress, "(only the first time)");
    show_request = false;
    return ok;
}

/* Before Workbench: every .lha game unpacked for WHDGames: (the window only
 * shows if it takes a moment, i.e. there are new ones) */
static uint32_t all_since;

static void unpack_all_progress(int pct, void *name)
{
    uint32_t now = SDL_GetTicks();
    if (now - all_since < 300) return;
    char line[48];
    snprintf(line, sizeof line, "%d%%  (new games only)", pct);
    request("Unpacking WHDLoad games for WHDGames:", line, (const char *)name);
    draw_all();
    flip();
}

static void unpack_all_whdload(void)
{
    all_since = SDL_GetTicks();
    int ready = whd_prepare_all(unpack_all_progress, NULL);
    log_printf("whdload: %d games ready on WHDGames:", ready);
    show_request = false;
}

static void move_sel(int delta)
{
    if (!nview) return;
    sel += delta;
    if (sel < 0) sel = 0;
    if (sel >= nview) sel = nview - 1;
    if (sel < top) top = sel;
    if (sel >= top + LIST_ROWS) top = sel - LIST_ROWS + 1;
}

/* Right: the first game of the next letter. Left: the first game of this
 * letter, or of the one before if already there. */
static void jump_to_letter(int dir, uint32_t now)
{
    if (!nview) return;
    int i = sel;
    char here = letter_of(view[sel]);
    if (dir > 0) {
        while (i < nview - 1 && letter_of(view[i]) == here) i++;
    } else {
        if (i > 0 && letter_of(view[i - 1]) == here) {
            while (i > 0 && letter_of(view[i - 1]) == here) i--;
        } else if (i > 0) {
            char prev = letter_of(view[i - 1]);
            while (i > 0 && letter_of(view[i - 1]) == prev) i--;
        }
    }
    move_sel(i - sel);
    /* the jumped-to game near the top of the list */
    top = sel - 2 < 0 ? 0 : sel - 2;
    if (top > nview - LIST_ROWS) top = nview - LIST_ROWS > 0 ? nview - LIST_ROWS : 0;
    if (sel < top) top = sel;
    jump_letter[0] = letter_of(view[sel]);
    jump_until = now + 700;
}

/* Copies WHDLoad onto a Workbench image (boots _whdload.hdf with it as DH1:) */
static void install_whdload(int gi)
{
    emu_config c;
    char problem[64];
    if (launch_whdload_install(&games[gi], &c, problem, sizeof problem)) {
        log_printf("whdload: installing on %s", games[gi].path);
        emu_run(&c);
        log_close();
        XLaunchXBE("D:\\default.xbe");
    } else {
        request("WHDLoad can't be installed:", problem, NULL);
    }
}

static void start_game(int gi)
{
    emu_config c;
    char runs[48], problem[48];
    const game_t *g = &games[gi];
    const game_cfg_t *gc = selected_cfg();
    if (g->type == GAME_HARDDISK) {
        /* the hard drive Amiga, from this image: remembered as its DH0: */
        if (str_icmp(hd_setup.hd[0], g->path)) {
            str_copy(hd_setup.hd[0], MAX_PATH, g->path);
            gamecfg_save(&hd_amiga, &hd_setup);
        }
        gc = &hd_setup;
    }
    bool ready = launch_plan(g, gc, &c, runs, sizeof runs, problem, sizeof problem);
    if (ready && g->type == GAME_WHDLOAD) ready = unpack_whdload(g, problem, sizeof problem);
    if (ready && g->type == GAME_HARDDISK && c.whd_games_dir[0]) unpack_all_whdload();
    if (ready) {
        log_printf("start: %s (%s)", g->path, runs);
        for (int i = 0; i < c.nhard; i++) log_printf("start: DH%d: %s", i, c.hard[i]);
        lists_played(gi);
        emu_run(&c);                   /* only comes back if the core stops */
        log_printf("emulator stopped");
        log_close();
        XLaunchXBE("D:\\default.xbe");
    } else {
        log_printf("start: %s - %s", g->path, problem);
        request("This can't start yet:", problem, NULL);
    }
}

/* puts the list on this game (switching to its list if needed) */
static void select_game(int gi)
{
    for (int i = 0; i < nview; i++)
        if (view[i] == gi) { move_sel(i - sel); return; }
}

static void rescan(void)
{
    library_scan_games();
    library_scan_roms();
    lists_load();
    gamecfg_load(&hd_amiga, &hd_setup);
    sel = top = 0;
    build_view();
    sel_cfg_for = pic_for = -1;
}

int main(void)
{
    log_open(LOG_PATH);
    log_printf("%s %s", APP_NAME, APP_VERSION);
#ifdef NXDK
    log_printf("xbe: %.*s", XeImageFileName->Length, XeImageFileName->Buffer);
#endif

    mount_drives();
    settings_load(SETTINGS_PATH);
    setup_video();

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER) != 0) {
        log_printf("SDL_Init failed: %s", SDL_GetError());
        return 1;
    }
    win = SDL_CreateWindow(APP_NAME, SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED,
                           SCREEN_W, SCREEN_H, SDL_WINDOW_SHOWN);
    screen = win ? SDL_GetWindowSurface(win) : NULL;
    canvas = SDL_CreateRGBSurfaceWithFormatFrom(gfx_fb, SCREEN_W, SCREEN_H, 32, SCREEN_W * 4,
                                                SDL_PIXELFORMAT_ARGB8888);
    if (!screen || !canvas) {
        log_printf("video setup failed: %s", SDL_GetError());
        return 1;
    }
    log_printf("video: window surface %s", SDL_GetPixelFormatName(screen->format->format));

    rescan();

    bool running = true, dirty = true;
    bool was_a = false, was_b = false, was_x = false, was_y = false, was_white = false, was_black = false;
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
        bool x = button_held(SDL_CONTROLLER_BUTTON_X);
        bool y = button_held(SDL_CONTROLLER_BUTTON_Y);
        bool white = button_held(SDL_CONTROLLER_BUTTON_LEFTSHOULDER);
        bool black = button_held(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER);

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
            int before = cur_game();
            if (dir_pressed(IN_UP, now))    { move_sel(-1); dirty = true; }
            if (dir_pressed(IN_DOWN, now))  { move_sel(1); dirty = true; }
            if (dir_pressed(IN_PGUP, now))  { move_sel(-LIST_ROWS); dirty = true; }
            if (dir_pressed(IN_PGDN, now))  { move_sel(LIST_ROWS); dirty = true; }
            /* left/right: by letter (recently played: by page) */
            if (dir_pressed(IN_LEFT, now)) {
                if (view_mode == VIEW_RECENT) move_sel(-LIST_ROWS); else jump_to_letter(-1, now);
                dirty = true;
            }
            if (dir_pressed(IN_RIGHT, now)) {
                if (view_mode == VIEW_RECENT) move_sel(LIST_ROWS); else jump_to_letter(1, now);
                dirty = true;
            }
            if (white && !was_white && cur_game() >= 0 && view_mode != VIEW_HD) {
                bool on = lists_toggle_fav(cur_game());
                log_printf("favourite: %s %s", games[cur_game()].name, on ? "added" : "removed");
                if (view_mode == VIEW_FAV) build_view();
                dirty = true;
            }
            if (black && !was_black) {
                int g = cur_game();
                view_mode = (view_mode + 1) % VIEW_COUNT;
                sel = top = 0;
                build_view();
                for (int i = 0; i < nview; i++)          /* stay on the same game if it's there */
                    if (view[i] == g) { move_sel(i); break; }
                dirty = true;
            }
            if (cur_game() != before) pic_due = now + 250;
            int start = a && !was_a ? cur_game() : -1;
            if (x && !was_x && cur_game() >= 0 && games[cur_game()].type == GAME_HARDDISK) {
                int boot;
                int r = hd_setup_screen(cur_game(), &boot);
                select_game(boot);
                pic_due = now;
                if (r == G_START) start = boot;
                if (r == G_WHDINSTALL) install_whdload(boot);
                dirty = true;
            } else if (x && !was_x && cur_game() >= 0) {
                if (game_options_screen(&games[cur_game()])) start = cur_game();
                if (options_install) install_whdload(cur_game());
                dirty = true;
            }
            if (y && !was_y) {
                settings_screen();
                dirty = true;
            }
            if (start >= 0) {
                start_game(start);
                dirty = true;
            }
        }
        /* screens opened above may have been left with the button still held */
        was_a = button_held(SDL_CONTROLLER_BUTTON_A) || button_held(SDL_CONTROLLER_BUTTON_START);
        was_b = button_held(SDL_CONTROLLER_BUTTON_B);
        was_x = button_held(SDL_CONTROLLER_BUTTON_X);
        was_y = button_held(SDL_CONTROLLER_BUTTON_Y);
        was_white = white;
        was_black = black;

        picture_update(now, &dirty);
        if (jump_letter[0] && now >= jump_until) { jump_letter[0] = 0; dirty = true; }

        if (dirty) {
            draw_all();
            flip();
            dirty = false;
        }
        SDL_Delay(15);
    }

    log_printf("exit");
    log_close();
    SDL_Quit();
    return 0;
}
