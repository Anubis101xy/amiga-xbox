/* WHDLoad games straight from .lha archives (see whd.c). */
#pragma once
#include "library.h"

typedef void (*whd_progress)(int percent, void *data);

/* The user's WHDLoad boot disk (_whdload.hdf or whdload.hdf next to
 * default.xbe, in the ROM folder or a game folder). False if there's none. */
bool whd_boot_disk(char *path, size_t n);
/* The game's start folder, shown as Game: (D:\whdload\Start\<game>) */
void whd_game_dir(const game_t *g, char *path, size_t n);
/* The folder every archive is unpacked into, shown as WHDGames: */
const char *whd_games_dir(void);
/* Unpacks the game's archive (once - kept for later) and writes the
 * menu.script the boot disk runs. False with a reason if it can't. */
bool whd_prepare(const game_t *g, char *problem, size_t prob_n, whd_progress progress, void *data);
/* Unpacks every .lha game not unpacked yet (for WHDGames: on Workbench);
 * progress gets each game's name. Returns how many are ready. */
int  whd_prepare_all(whd_progress progress, void *data);
/* Writes the script that copies WHDLoad from the boot disk onto DH1:;
 * dir: the folder to show as Game: */
bool whd_prepare_install(char *dir, size_t n, char *problem, size_t prob_n);
/* True once that script has finished copying */
bool whd_installed_ok(void);
