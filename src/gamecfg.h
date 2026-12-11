/* Options for one game, kept in D:\configs\ (one small file per game).
 * Every field has an "automatic" value: the game list's own choice. */
#pragma once
#include "library.h"

#define GC_AUTO (-1)

typedef struct {
    int  model;            /* GC_AUTO, 0 A500, 1 A1200 */
    char kick[64];         /* ROM file name, "" = automatic */
    int  cpu_speed;        /* GC_AUTO, 0 normal, 1 x2, 2 x4 */
    int  chip_kb;          /* GC_AUTO, 512, 1024, 2048 */
    int  slow_kb;          /* GC_AUTO, 0, 512 */
    int  fast_mb;          /* GC_AUTO, 0, 1, 2, 4, 8 */
    int  hires;            /* GC_AUTO, 0 low res, 1 high res */
    int  ntsc;             /* GC_AUTO, 0 PAL, 1 NTSC */
    int  drives;           /* GC_AUTO, 1-4 floppy drives */
    int  joy_port;         /* 0: pad in joystick port (port 2), 1: mouse port (port 1) */
    int  sandbox;          /* GC_AUTO (hard disk games), 0 off, 1 on */
    int  whdgames;         /* GC_AUTO (on with .lha games), 0 off: the WHDGames: drive on Workbench */
    char hd[4][MAX_PATH];  /* extra hard drive images, "" = none (hd[0] unused for .hdf games) */
} game_cfg_t;

void gamecfg_defaults(game_cfg_t *c);
/* Loads the game's options; automatic ones if it has none. */
void gamecfg_load(const game_t *g, game_cfg_t *c);
/* Saves them (or removes the file if everything is automatic). */
void gamecfg_save(const game_t *g, const game_cfg_t *c);
bool gamecfg_is_auto(const game_cfg_t *c);
/* Where the game's save states and screenshots go, without an extension:
 * D:\saves\<name>_<crc> (the folder is made if missing). */
void gamecfg_state_base(const game_t *g, char *out, size_t n);
/* "<start of the name>_<crc of the path>": a game's own short file name */
void gamecfg_stem(const game_t *g, char *out, size_t n);
