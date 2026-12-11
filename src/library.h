/* Settings file, game list and Kickstart ROM check. */
#pragma once
#include "util.h"

#define MAX_GAME_DIRS 8
#define MAX_GAMES     4000
#define MAX_ROMS      24

typedef enum {
    GAME_FLOPPY,     /* .adf .adz .dms .ipf */
    GAME_HARDDISK,   /* .hdf .hdz */
    GAME_WHDLOAD,    /* .lha .lzh */
    GAME_ARCHIVE,    /* .zip .7z */
} game_type;

typedef struct {
    char      path[MAX_PATH];    /* first (or only) file */
    char      name[96];          /* file name without extension, or the set name */
    uint32_t  size;              /* bytes, all disks together */
    game_type type;
    int       ndisks;            /* > 1 for a multi-disk set */
    int       disk0;             /* index of its first disk, see library_disk_path */
} game_t;

typedef struct {
    char     path[MAX_PATH];
    char     file[64];
    char     desc[48];           /* e.g. "1.3 (34.5) A500" */
    uint32_t crc;
    uint32_t size;
    int      ver, rev;
    bool     known;
    bool     encrypted;
} rom_t;

typedef struct {
    int  ngame_dirs;
    char game_dirs[MAX_GAME_DIRS][MAX_PATH];
    int  nhdf_dirs;             /* hdf_dir= folders with hard disk images */
    char hdf_dirs[MAX_GAME_DIRS][MAX_PATH];
    char rom_dir[MAX_PATH];
    int  refresh;               /* 0 = automatic, 50 or 60 */
    int  picture_sharp;         /* picture=sharp */
    int  picture_lines;         /* picture_lines= (fit mode) */
    int  picture_shift;         /* picture_shift= (sharp mode) */
    int  video_pal;             /* video=pal50 */
    int  pal_lines;             /* pal_lines=576 or 480; 0: not chosen yet (576 is tried and asked) */
    int  mouse_deadzone;        /* mouse_deadzone= */
    int  mouse_speed;           /* mouse_speed= (percent) */
    char kick_a500[64];         /* kick_a500= ROM file for A500 games, "" = automatic */
    char kick_a1200[64];        /* kick_a1200= ROM file for A1200 games and .hdf */
    int  floppy_speed;          /* floppy_speed= 100 (real), 200, 400, 800 */
    int  sound_off;             /* sound=off */
    int  sound_filter_off;      /* sound_filter=off */
    int  trace;                 /* trace=on: detailed start-up log */
    int  sandbox_off;           /* sandbox=off */
    char sandbox_dir[MAX_PATH]; /* sandbox_dir=, "" = 'sandbox' in the ADF folder */
} settings_t;

/* Sets key=value in amiga-xbox.ini, replacing the key's line or adding one. */
void settings_save_value(const char *key, const char *value);
/* Saves every setting the Settings screen can change. */
void settings_save_all(void);
/* The folder shown in the Amiga as Sandbox: (made if missing), or NULL. */
const char *library_sandbox_dir(void);
/* The ROM with this file name, or NULL. */
const rom_t *library_rom_by_file(const char *file);

extern settings_t settings;
extern game_t     games[MAX_GAMES];
extern int        ngames;
extern rom_t      roms[MAX_ROMS];
extern int        nroms;

/* Reads the settings file, writing a default one if it is missing. */
void settings_load(const char *path);
/* Rescans the game folders; returns the number of games. */
int  library_scan_games(void);
/* Rescans the ROM folder; returns the number of ROM files. */
int  library_scan_roms(void);
/* True if a ROM with this Kickstart version (e.g. 34 for 1.3) is present.
 * model may be NULL or a substring of the description, e.g. "A1200". */
bool library_have_kick(int ver, const char *model);

const char *game_type_name(game_type t);
/* Path of disk k (0-based) of a game. */
const char *library_disk_path(const game_t *g, int k);
