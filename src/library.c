#include "library.h"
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
    "; rom_dir   = the folder with your Kickstart ROM files (.rom).\r\n"
    "; refresh   = auto, 50 or 60. auto uses 50 Hz on PAL consoles.\r\n"
    "\r\n"
    "games_dir=D:\\games\r\n"
    "games_dir=D:\\amigadisks\r\n"
    "rom_dir=D:\\roms\r\n"
    "refresh=auto\r\n";

static void strip_slash(char *p)
{
    if (p[0] && p[1] == ':') p[0] = (char)toupper((unsigned char)p[0]);
    size_t n = strlen(p);
    while (n > 3 && (p[n - 1] == '\\' || p[n - 1] == '/')) p[--n] = 0;
}

void settings_load(const char *path)
{
    memset(&settings, 0, sizeof settings);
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
        if (!str_icmp(key, "games_dir") && settings.ngame_dirs < MAX_GAME_DIRS) {
            str_copy(settings.game_dirs[settings.ngame_dirs], MAX_PATH, val);
            strip_slash(settings.game_dirs[settings.ngame_dirs++]);
        } else if (!str_icmp(key, "refresh")) {
            settings.refresh = atoi(val) == 50 ? 50 : atoi(val) == 60 ? 60 : 0;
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
    for (int i = 0; i < settings.ngame_dirs; i++) log_printf("settings: games_dir=%s", settings.game_dirs[i]);
    log_printf("settings: rom_dir=%s refresh=%d", settings.rom_dir, settings.refresh);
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

static void scan_dir(const char *dir, int depth)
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
            if (depth < 3) scan_dir(full, depth + 1);
            continue;
        }
        int t = type_from_name(fd.cFileName);
        if (t < 0 || ngames >= MAX_GAMES) continue;
        game_t *g = &games[ngames++];
        str_copy(g->path, sizeof g->path, full);
        str_copy(g->name, sizeof g->name, fd.cFileName);
        char *dot = strrchr(g->name, '.');
        if (dot) *dot = 0;
        g->size = fd.nFileSizeLow;
        g->type = (game_type)t;
    } while (FindNextFileA(h, &fd));
    FindClose(h);
}

static int cmp_game(const void *a, const void *b)
{
    return str_icmp(((const game_t *)a)->name, ((const game_t *)b)->name);
}

int library_scan_games(void)
{
    ngames = 0;
    for (int i = 0; i < settings.ngame_dirs; i++) {
        int before = ngames;
        scan_dir(settings.game_dirs[i], 0);
        log_printf("scan: %s -> %d games", settings.game_dirs[i], ngames - before);
    }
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

static int cmp_rom(const void *a, const void *b)
{
    return str_icmp(((const rom_t *)a)->file, ((const rom_t *)b)->file);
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
