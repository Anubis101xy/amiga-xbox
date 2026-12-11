#include "library.h"
#include "../port/emu.h"
#define EMU_SET_MAX EMU_MAX_DISKS
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

settings_t settings;
game_t     games[MAX_GAMES];
int        ngames;
rom_t      roms[MAX_ROMS];
int        nroms;

/* ------------------------------------------------------------ settings */

static const char default_settings[] =
    "; Amiga Xbox settings\r\n"
    ";\r\n"
    "; games_dir = a folder to look for games in (up to 8 lines).\r\n"
    ";   Sub-folders are searched too, three levels deep.\r\n"
    ";   D: is the folder this program is in. E: and F: work as usual.\r\n"
    "; hdf_dir   = a folder with hard disk images (.hdf), up to 8 lines. They are\r\n"
    ";   listed apart from the games (Black: Hard drives), and X there picks\r\n"
    ";   which ones the hard drive Amiga loads as DH0: to DH3:.\r\n"
    "; rom_dir   = the folder with your Kickstart ROM files (.rom).\r\n"
    "; refresh   = auto, 50 or 60. auto uses 50 Hz on PAL consoles.\r\n"
    "; picture   = fit: the whole Amiga picture, shrunk a little if it is tall.\r\n"
    ";             sharp: every line exactly doubled, the edges may be cut off.\r\n"
    "; picture_lines = fit: how much of the TV to use, 160-240 (240 = all of it).\r\n"
    ";             Lower it if your TV cuts off the top and bottom.\r\n"
    "; picture_shift = move the picture up (+) or down (-), in lines.\r\n"
    "; video     = own: the console's own TV mode. pal50: PAL 50 Hz while a game\r\n"
    ";             runs, also on an NTSC console (nothing is changed in the\r\n"
    ";             EEPROM). Set it from the game menu, which checks you can see it.\r\n"
    "; pal_lines = 576: PAL 50 Hz as 576 lines, every Amiga line exactly two TV\r\n"
    ";             lines. 480: the console's usual PAL mode, fitted to the TV.\r\n"
    "; mouse_deadzone = how far the right stick must move before the pointer\r\n"
    ";             does, 1000-24000 (8000). Raise it if the pointer creeps.\r\n"
    "; mouse_speed = pointer speed in percent, 10-400 (100).\r\n"
    "; kick_a500 / kick_a1200 = the Kickstart file (in rom_dir) to use for A500\r\n"
    ";             and A1200 games; empty = the newest suitable one.\r\n"
    "; floppy_speed = 100 (like a real drive), 200, 400 or 800 (faster loading,\r\n"
    ";             a few games don't like it).\r\n"
    "; sound     = on or off.\r\n"
    "; sound_filter = on: the Amiga's own sound filters (A500 low-pass and the\r\n"
    ";             power-light filter games switch), off: brighter sound.\r\n"
    "; sandbox   = on or off: a folder on the Xbox that shows on the Workbench\r\n"
    ";             as the drive Sandbox:, to move files in and out of the Amiga.\r\n"
    "; sandbox_dir = that folder; empty = 'sandbox' in your ADF folder.\r\n"
    "; trace     = on: a detailed log of the Amiga's start-up (slower; for\r\n"
    ";             finding problems).\r\n"
    ";\r\n"
    "; Most of this can be changed with Y (Settings) in the game list, and each\r\n"
    "; game's own options with X. Those are kept in the configs folder.\r\n"
    "\r\n"
    "games_dir=D:\\games\r\n"
    "games_dir=D:\\amigadisks\r\n"
    "hdf_dir=D:\\hdf\r\n"
    "rom_dir=D:\\roms\r\n"
    "refresh=auto\r\n"
    "picture=fit\r\n"
    "picture_lines=228\r\n"
    "picture_shift=0\r\n"
    "video=own\r\n"
    "mouse_deadzone=8000\r\n"
    "mouse_speed=100\r\n"
    "kick_a500=\r\n"
    "kick_a1200=\r\n"
    "floppy_speed=100\r\n"
    "sound=on\r\n"
    "sound_filter=on\r\n"
    "sandbox=on\r\n";

static const char *settings_path_used;

static void strip_slash(char *p)
{
    if (p[0] && p[1] == ':') p[0] = (char)toupper((unsigned char)p[0]);
    size_t n = strlen(p);
    while (n > 3 && (p[n - 1] == '\\' || p[n - 1] == '/')) p[--n] = 0;
}

void settings_load(const char *path)
{
    memset(&settings, 0, sizeof settings);
    settings_path_used = path;
    FILE *f = fopen(path, "rb");
    if (!f) {
        log_printf("settings: %s not found, writing defaults", path);
        FILE *w = fopen(path, "wb");
        if (w) { fwrite(default_settings, 1, sizeof default_settings - 1, w); fclose(w); }
        f = fopen(path, "rb");
    }
    char line[512];
    while (f && fgets(line, sizeof line, f)) {
        trim(line);
        if (!line[0] || line[0] == ';' || line[0] == '#') continue;
        char *eq = strchr(line, '=');
        if (!eq) continue;
        *eq = 0;
        char *key = line, *val = eq + 1;
        trim(key); trim(val);
        if (!str_icmp(key, "hdf_dir") && settings.nhdf_dirs < MAX_GAME_DIRS) {
            str_copy(settings.hdf_dirs[settings.nhdf_dirs], MAX_PATH, val);
            strip_slash(settings.hdf_dirs[settings.nhdf_dirs++]);
        } else if (!str_icmp(key, "games_dir") && settings.ngame_dirs < MAX_GAME_DIRS) {
            str_copy(settings.game_dirs[settings.ngame_dirs], MAX_PATH, val);
            strip_slash(settings.game_dirs[settings.ngame_dirs++]);
        } else if (!str_icmp(key, "refresh")) {
            settings.refresh = atoi(val) == 50 ? 50 : atoi(val) == 60 ? 60 : 0;
        } else if (!str_icmp(key, "picture")) {
            settings.picture_sharp = !str_icmp(val, "sharp");
        } else if (!str_icmp(key, "picture_lines")) {
            settings.picture_lines = atoi(val);
        } else if (!str_icmp(key, "picture_shift")) {
            settings.picture_shift = atoi(val);
        } else if (!str_icmp(key, "pal_lines")) {
            settings.pal_lines = atoi(val) == 480 ? 480 : 576;
        } else if (!str_icmp(key, "video")) {
            settings.video_pal = !str_icmp(val, "pal50try") ? 2 : (!str_icmp(val, "pal50") || !str_icmp(val, "pal"));
        } else if (!str_icmp(key, "kick_a500")) {
            str_copy(settings.kick_a500, sizeof settings.kick_a500, val);
        } else if (!str_icmp(key, "kick_a1200")) {
            str_copy(settings.kick_a1200, sizeof settings.kick_a1200, val);
        } else if (!str_icmp(key, "floppy_speed")) {
            settings.floppy_speed = atoi(val);
        } else if (!str_icmp(key, "sound")) {
            settings.sound_off = !str_icmp(val, "off");
        } else if (!str_icmp(key, "sound_filter")) {
            settings.sound_filter_off = !str_icmp(val, "off");
        } else if (!str_icmp(key, "sandbox")) {
            settings.sandbox_off = !str_icmp(val, "off");
        } else if (!str_icmp(key, "sandbox_dir")) {
            str_copy(settings.sandbox_dir, MAX_PATH, val);
            strip_slash(settings.sandbox_dir);
        } else if (!str_icmp(key, "trace")) {
            settings.trace = !str_icmp(val, "on");
        } else if (!str_icmp(key, "mouse_deadzone")) {
            settings.mouse_deadzone = atoi(val);
        } else if (!str_icmp(key, "mouse_speed")) {
            settings.mouse_speed = atoi(val);
        } else if (!str_icmp(key, "rom_dir")) {
            str_copy(settings.rom_dir, MAX_PATH, val);
            strip_slash(settings.rom_dir);
        }
    }
    if (f) fclose(f);
    if (!settings.ngame_dirs) {
        str_copy(settings.game_dirs[0], MAX_PATH, "D:\\games");
        str_copy(settings.game_dirs[1], MAX_PATH, "D:\\amigadisks");
        settings.ngame_dirs = 2;
    }
    if (!settings.rom_dir[0]) str_copy(settings.rom_dir, MAX_PATH, "D:\\roms");
    if (!settings.nhdf_dirs) {               /* settings from before 0.9: add the line */
        str_copy(settings.hdf_dirs[0], MAX_PATH, "D:\\hdf");
        settings.nhdf_dirs = 1;
        settings_save_value("hdf_dir", settings.hdf_dirs[0]);
    }
    for (int i = 0; i < settings.ngame_dirs; i++) log_printf("settings: games_dir=%s", settings.game_dirs[i]);
    for (int i = 0; i < settings.nhdf_dirs; i++) log_printf("settings: hdf_dir=%s", settings.hdf_dirs[i]);
    if (settings.picture_lines < 160 || settings.picture_lines > 240) settings.picture_lines = 228;
    if (settings.mouse_deadzone < 1000 || settings.mouse_deadzone > 24000) settings.mouse_deadzone = 8000;
    if (settings.mouse_speed < 10 || settings.mouse_speed > 400) settings.mouse_speed = 100;
    if (settings.floppy_speed != 200 && settings.floppy_speed != 400 && settings.floppy_speed != 800)
        settings.floppy_speed = 100;
    if (settings.picture_shift < -40 || settings.picture_shift > 40) settings.picture_shift = 0;
    log_printf("settings: rom_dir=%s refresh=%d", settings.rom_dir, settings.refresh);
    log_printf("settings: picture=%s picture_lines=%d picture_shift=%d video=%s pal_lines=%d", settings.picture_sharp ? "sharp" : "fit",
               settings.picture_lines, settings.picture_shift, settings.video_pal ? "pal50" : "own", settings.pal_lines);
}

void settings_save_value(const char *key, const char *value)
{
    const char *path = settings_path_used;
    if (!path) return;
    static char text[16384], out[16384 + 256];
    size_t n = 0, o = 0;
    FILE *f = fopen(path, "rb");
    if (f) { n = fread(text, 1, sizeof text - 1, f); fclose(f); }
    text[n] = 0;
    bool done = false;
    size_t klen = strlen(key);
    for (char *line = text; *line;) {
        char *end = strchr(line, '\n');
        size_t len = end ? (size_t)(end - line + 1) : strlen(line);
        char *p = line;
        while (*p == ' ' || *p == '\t') p++;
        char *q = p + klen;
        while (*q == ' ' || *q == '\t') q++;
        if (!done && !str_icmp_n(p, key, klen) && *q == '=') {
            o += snprintf(out + o, sizeof out - o, "%s=%s\r\n", key, value);
            done = true;
        } else if (o + len < sizeof out) {
            memcpy(out + o, line, len);
            o += len;
        }
        line += len;
    }
    if (!done) {
        if (o && out[o - 1] != '\n') o += snprintf(out + o, sizeof out - o, "\r\n");
        o += snprintf(out + o, sizeof out - o, "%s=%s\r\n", key, value);
    }
    f = fopen(path, "wb");
    if (f) { fwrite(out, 1, o, f); fclose(f); }
    log_printf("settings: saved %s=%s", key, value);
}

void settings_save_all(void)
{
    char v[32];
    settings_save_value("picture", settings.picture_sharp ? "sharp" : "fit");
    snprintf(v, sizeof v, "%d", settings.picture_lines); settings_save_value("picture_lines", v);
    snprintf(v, sizeof v, "%d", settings.picture_shift); settings_save_value("picture_shift", v);
    settings_save_value("video", settings.video_pal == 2 ? "pal50try" : settings.video_pal ? "pal50" : "own");
    if (settings.pal_lines) settings_save_value("pal_lines", settings.pal_lines == 480 ? "480" : "576");
    snprintf(v, sizeof v, "%d", settings.mouse_deadzone); settings_save_value("mouse_deadzone", v);
    snprintf(v, sizeof v, "%d", settings.mouse_speed); settings_save_value("mouse_speed", v);
    settings_save_value("kick_a500", settings.kick_a500);
    settings_save_value("kick_a1200", settings.kick_a1200);
    snprintf(v, sizeof v, "%d", settings.floppy_speed); settings_save_value("floppy_speed", v);
    settings_save_value("sound", settings.sound_off ? "off" : "on");
    settings_save_value("sound_filter", settings.sound_filter_off ? "off" : "on");
    settings_save_value("sandbox", settings.sandbox_off ? "off" : "on");
}

const char *library_sandbox_dir(void)
{
    static char dir[MAX_PATH];
    if (settings.sandbox_dir[0]) {
        str_copy(dir, sizeof dir, settings.sandbox_dir);
    } else {
        /* 'sandbox' in the ADF folder: the games folder called amigadisks,
         * else the first one that has games in it, else the first */
        int pick = -1;
        for (int i = 0; i < settings.ngame_dirs && pick < 0; i++) {
            const char *n = strrchr(settings.game_dirs[i], '\\');
            if (!str_icmp(n ? n + 1 : settings.game_dirs[i], "amigadisks")) pick = i;
        }
        for (int g = 0; g < ngames && pick < 0; g++)
            for (int i = 0; i < settings.ngame_dirs && pick < 0; i++)
                if (!str_icmp_n(games[g].path, settings.game_dirs[i], strlen(settings.game_dirs[i]))) pick = i;
        if (pick < 0) pick = 0;
        if (!settings.ngame_dirs) return NULL;
        snprintf(dir, sizeof dir, "%s\\sandbox", settings.game_dirs[pick]);
    }
#ifdef NXDK
    CreateDirectoryA(dir, NULL);        /* make it the first time */
#endif
    return dir;
}

const rom_t *library_rom_by_file(const char *file)
{
    if (!file || !*file) return NULL;
    for (int i = 0; i < nroms; i++)
        if (!str_icmp(roms[i].file, file)) return &roms[i];
    return NULL;
}

/* ------------------------------------------------------------ games */

static int type_from_name(const char *n)
{
    static const struct { const char *ext; game_type t; } map[] = {
        {".adf", GAME_FLOPPY}, {".adz", GAME_FLOPPY}, {".dms", GAME_FLOPPY}, {".ipf", GAME_FLOPPY},
        {".hdf", GAME_HARDDISK}, {".hdz", GAME_HARDDISK},
        {".lha", GAME_WHDLOAD}, {".lzh", GAME_WHDLOAD},
        {".zip", GAME_ARCHIVE}, {".7z", GAME_ARCHIVE},
    };
    for (size_t i = 0; i < sizeof map / sizeof map[0]; i++)
        if (ends_with_i(n, map[i].ext)) return map[i].t;
    return -1;
}

const char *game_type_name(game_type t)
{
    switch (t) {
    case GAME_FLOPPY:   return "Floppy disk";
    case GAME_HARDDISK: return "Hard disk";
    case GAME_WHDLOAD:  return "WHDLoad";
    case GAME_ARCHIVE:  return "Archive";
    }
    return "?";
}

static game_t found[MAX_GAMES];   /* every file, before multi-disk sets are joined */
static int    nfound;
static char   disk_pool[MAX_GAMES][MAX_PATH];
static int    ndisk_pool;

static void scan_dir(const char *dir, int depth, bool hdf_only)
{
    char pattern[MAX_PATH];
    snprintf(pattern, sizeof pattern, "%s\\*", dir);
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pattern, &fd);
    if (h == INVALID_HANDLE_VALUE) {
        if (depth == 0) log_printf("scan: cannot open %s", dir);
        return;
    }
    do {
        if (fd.cFileName[0] == '.') continue;
        char full[MAX_PATH];
        snprintf(full, sizeof full, "%s\\%s", dir, fd.cFileName);
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            /* the sandbox is the Amiga's own drive, not a games folder */
            if (depth < 3 && str_icmp(fd.cFileName, "sandbox")) scan_dir(full, depth + 1, hdf_only);
            continue;
        }
        int t = type_from_name(fd.cFileName);
        if (t < 0 || nfound >= MAX_GAMES) continue;
        if (hdf_only && t != GAME_HARDDISK) continue;   /* hdf_dir: hard disks only */
        /* WHDLoad's boot disk (_whdload.hdf, whdload.hdf) isn't a game */
        if (t == GAME_HARDDISK && (fd.cFileName[0] == '_' || !str_icmp(fd.cFileName, "whdload.hdf"))) continue;
        game_t *g = &found[nfound++];
        memset(g, 0, sizeof *g);
        str_copy(g->path, sizeof g->path, full);
        str_copy(g->name, sizeof g->name, fd.cFileName);
        char *dot = strrchr(g->name, '.');
        if (dot) *dot = 0;
        g->size = fd.nFileSizeLow;
        g->type = (game_type)t;
        g->ndisks = 1;
    } while (FindNextFileA(h, &fd));
    FindClose(h);
}

static int cmp_game(const void *a, const void *b)
{
    return str_icmp(((const game_t *)a)->name, ((const game_t *)b)->name);
}

/* Finds a disk number in a file name and returns it (0 if there is none),
 * with the rest of the name in base:
 *   kind 1: "Lemmings3 AGA Disk01", "Game (Disk 2 of 3)"
 *   kind 2: "Lemmings2_3", "OutRunEuropa-1", "Game 2"
 *   kind 3: "lemm1" (a short number straight after a letter) */
static int disk_number(const char *name, char *base, size_t base_size, int *kind)
{
    size_t n = strlen(name);
    *kind = 0;
    str_copy(base, base_size, name);
    for (size_t i = 0; i + 4 <= n; i++) {          /* kind 1 */
        if (tolower((unsigned char)name[i]) != 'd' || str_icmp_n(name + i, "disk", 4)) continue;
        size_t j = i + 4;
        while (j < n && (name[j] == ' ' || name[j] == '_' || name[j] == '-')) j++;
        if (j >= n || !isdigit((unsigned char)name[j])) continue;
        int num = atoi(name + j);
        size_t cut = i;
        while (cut > 0 && strchr(" _-([", name[cut - 1])) cut--;
        if (cut == 0) continue;
        if (cut < base_size) base[cut] = 0;
        *kind = 1;
        return num;
    }
    size_t d = n;                                    /* kinds 2 and 3 */
    while (d > 0 && isdigit((unsigned char)name[d - 1])) d--;
    if (d == n || n - d > 2 || d == 0) return 0;
    int num = atoi(name + d);
    if (strchr(" _-", name[d - 1])) {
        size_t cut = d - 1;
        while (cut > 0 && strchr(" _-", name[cut - 1])) cut--;
        if (cut == 0) return 0;
        base[cut] = 0;
        *kind = 2;
        return num;
    }
    if (isalpha((unsigned char)name[d - 1])) {
        base[d] = 0;
        *kind = 3;
        return num;
    }
    return 0;
}

static void folder_of(const char *path, char *out, size_t n)
{
    str_copy(out, n, path);
    char *s = strrchr(out, '\\');
    if (s) *s = 0;
}

/* Joins numbered floppy images in the same folder into one entry. */
static void group_disks(void)
{
    static char base[MAX_GAMES][96];
    static int num[MAX_GAMES], kind[MAX_GAMES], used[MAX_GAMES];
    for (int i = 0; i < nfound; i++) {
        used[i] = 0;
        num[i] = found[i].type == GAME_FLOPPY ? disk_number(found[i].name, base[i], sizeof base[i], &kind[i]) : 0;
        if (!num[i]) { kind[i] = 0; str_copy(base[i], sizeof base[i], found[i].name); }
    }
    ngames = ndisk_pool = 0;
    /* numbered files first, so an un-numbered first disk ("Lotus" next to
     * "Lotus_2") can still join its set */
    for (int pass = 0; pass < 2; pass++)
    for (int i = 0; i < nfound && ngames < MAX_GAMES; i++) {
        if (used[i] || (pass == 0 && !num[i])) continue;
        int member[EMU_SET_MAX], nm = 0;
        if (num[i]) {
            char fi[MAX_PATH], fj[MAX_PATH];
            folder_of(found[i].path, fi, sizeof fi);
            for (int j = 0; j < nfound && nm < EMU_SET_MAX; j++) {
                if (used[j] || found[j].type != GAME_FLOPPY) continue;
                folder_of(found[j].path, fj, sizeof fj);
                if (str_icmp(fi, fj) || str_icmp(base[i], base[j])) continue;
                /* same kind of numbering, or the un-numbered first disk of a "_2" set */
                if ((num[j] && kind[j] == kind[i]) || (!num[j] && kind[i] == 2)) member[nm++] = j;
            }
            /* sort by disk number; an un-numbered file counts as disk 1 */
            for (int a = 0; a < nm; a++)
                for (int b = a + 1; b < nm; b++) {
                    int na = num[member[a]] ? num[member[a]] : 1, nb = num[member[b]] ? num[member[b]] : 1;
                    if (nb < na) { int t = member[a]; member[a] = member[b]; member[b] = t; }
                }
            bool ok = nm >= 2;
            for (int a = 0; ok && a + 1 < nm; a++) {
                int na = num[member[a]] ? num[member[a]] : 1, nb = num[member[a + 1]] ? num[member[a + 1]] : 1;
                if (na == nb) ok = false;
            }
            if (ok && kind[i] == 3 && num[member[0]] != 1) ok = false;
            if (!ok) nm = 0;
        }
        game_t *g = &games[ngames++];
        if (nm < 2) {                                  /* a single game */
            *g = found[i];
            used[i] = 1;
            g->disk0 = ndisk_pool;
            str_copy(disk_pool[ndisk_pool++], MAX_PATH, g->path);
            continue;
        }
        *g = found[member[0]];
        str_copy(g->name, sizeof g->name, base[i]);
        g->ndisks = nm;
        g->disk0 = ndisk_pool;
        g->size = 0;
        for (int a = 0; a < nm && ndisk_pool < MAX_GAMES; a++) {
            used[member[a]] = 1;
            g->size += found[member[a]].size;
            str_copy(disk_pool[ndisk_pool++], MAX_PATH, found[member[a]].path);
        }
        log_printf("scan: %s = %d disks", g->name, nm);
    }
}

const char *library_disk_path(const game_t *g, int k)
{
    if (k < 0 || k >= g->ndisks) k = 0;
    return disk_pool[g->disk0 + k];
}

int library_scan_games(void)
{
    nfound = 0;
    for (int i = 0; i < settings.ngame_dirs; i++) {
        int before = nfound;
        scan_dir(settings.game_dirs[i], 0, false);
        log_printf("scan: %s -> %d files", settings.game_dirs[i], nfound - before);
    }
    /* hard disk images: their own folders (made if missing, so it's there
     * to copy into), unless one is also a games folder */
    for (int i = 0; i < settings.nhdf_dirs; i++) {
        bool also_games = false;
        for (int k = 0; k < settings.ngame_dirs; k++) also_games |= !str_icmp(settings.hdf_dirs[i], settings.game_dirs[k]);
        if (also_games) continue;
#ifdef NXDK
        CreateDirectoryA(settings.hdf_dirs[i], NULL);
#endif
        int before = nfound;
        scan_dir(settings.hdf_dirs[i], 0, true);
        log_printf("scan: %s -> %d hard disks", settings.hdf_dirs[i], nfound - before);
    }
    qsort(found, nfound, sizeof found[0], cmp_game);
    group_disks();
    qsort(games, ngames, sizeof games[0], cmp_game);
    return ngames;
}

/* ------------------------------------------------------------ ROMs */

static const struct { uint32_t crc; const char *desc; } known_roms[] = {
    {0x299790FF, "1.0 A1000"},
    {0x9ED783D0, "1.2 (33.166) A1000"},
    {0xA6CE1636, "1.2 (33.180) A500"},
    {0xC4F0F55F, "1.3 (34.5) A500"},
    {0xE40A5DFB, "1.3 (34.5) A3000"},
    {0xC3BDB240, "2.04 (37.175) A500+"},
    {0x83028FB5, "2.05 (37.299) A600"},
    {0x64466C2A, "2.05 (37.300) A600"},
    {0x43B0DF7B, "2.05 (37.350) A600"},
    {0x6C9B07D2, "3.0 (39.106) A1200"},
    {0x9E6AC152, "3.0 (39.106) A4000"},
    {0x1483A091, "3.1 (40.68) A1200"},
    {0xD6BAE334, "3.1 (40.68) A4000"},
    {0xEFB239CC, "3.1 (40.68) A3000"},
    {0xFC24AE0D, "3.1 (40.63) A500"},
    {0x1E62D4A5, "3.1 (40.60) CD32"},
    {0x87746BE2, "CD32 extended"},
    {0x30B54232, "CDTV extended"},
    {0x8173D7B6, "3.2 (47.96) A500"},
    {0xBD1FF75E, "3.2 (47.96) A1200"},
    {0xF3AF46CC, "3.2 (47.96) A3000"},
    {0x9BB8FC93, "3.2 (47.96) A4000"},
    {0x9188A509, "3.2 (47.96) A4000T"},
};

static const char *version_name(int ver)
{
    switch (ver) {
    case 33: return "1.2";
    case 34: return "1.3";
    case 36: return "2.0";
    case 37: return "2.0x";
    case 39: return "3.0";
    case 40: return "3.1";
    case 45: case 46: return "3.1.4";
    case 47: return "3.2";
    }
    return NULL;
}

static void identify_rom(rom_t *r)
{
    static uint8_t buf[524288 + 16];
    FILE *f = fopen(r->path, "rb");
    if (!f) { str_copy(r->desc, sizeof r->desc, "can't read"); return; }
    size_t n = fread(buf, 1, sizeof buf, f);
    fclose(f);
    r->size = (uint32_t)n;
    if (n >= 11 && !memcmp(buf, "AMIROMTYPE1", 11)) {
        r->encrypted = true;
        str_copy(r->desc, sizeof r->desc, "encrypted (Amiga Forever)");
        return;
    }
    r->crc = crc32_update(0, buf, n);
    for (size_t i = 0; i < sizeof known_roms / sizeof known_roms[0]; i++) {
        if (known_roms[i].crc == r->crc) {
            r->known = true;
            str_copy(r->desc, sizeof r->desc, known_roms[i].desc);
            break;
        }
    }
    if ((n == 262144 || n == 524288) && (buf[0] == 0x11)) {
        r->ver = buf[12] << 8 | buf[13];
        r->rev = buf[14] << 8 | buf[15];
    }
    if (!r->known) {
        const char *vn = version_name(r->ver);
        if (vn) snprintf(r->desc, sizeof r->desc, "%s (%d.%d) unknown model", vn, r->ver, r->rev);
        else    snprintf(r->desc, sizeof r->desc, "not a Kickstart (%uK)", (unsigned)(n / 1024));
    }
}

/* Newest Kickstart first; extension ROMs and unknown files last. */
static int cmp_rom(const void *a, const void *b)
{
    const rom_t *x = (const rom_t *)a, *y = (const rom_t *)b;
    int vx = x->ver > 0 && x->ver < 100 ? x->ver : 0, vy = y->ver > 0 && y->ver < 100 ? y->ver : 0;
    if (vx != vy) return vy - vx;
    return str_icmp(x->desc, y->desc);
}

int library_scan_roms(void)
{
    nroms = 0;
    char pattern[MAX_PATH];
    snprintf(pattern, sizeof pattern, "%s\\*", settings.rom_dir);
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pattern, &fd);
    if (h == INVALID_HANDLE_VALUE) {
        log_printf("roms: cannot open %s", settings.rom_dir);
        return 0;
    }
    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        if (!ends_with_i(fd.cFileName, ".rom") || nroms >= MAX_ROMS) continue;
        rom_t *r = &roms[nroms++];
        memset(r, 0, sizeof *r);
        snprintf(r->path, sizeof r->path, "%s\\%s", settings.rom_dir, fd.cFileName);
        str_copy(r->file, sizeof r->file, fd.cFileName);
        identify_rom(r);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    qsort(roms, nroms, sizeof roms[0], cmp_rom);
    for (int i = 0; i < nroms; i++)
        log_printf("roms: %-32s %7u bytes  crc %08X  %s", roms[i].file, (unsigned)roms[i].size,
                   (unsigned)roms[i].crc, roms[i].desc);
    return nroms;
}

bool library_have_kick(int ver, const char *model)
{
    for (int i = 0; i < nroms; i++) {
        if (roms[i].ver != ver) continue;
        if (model && !strstr(roms[i].desc, model)) continue;
        return true;
    }
    return false;
}
