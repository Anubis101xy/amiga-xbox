/* WHDLoad games straight from .lha archives (see whd.c). */
#pragma once
#include "library.h"

typedef void (*whd_progress)(int percent, void *data);

/* The user's WHDLoad boot disk (_whdload.hdf or whdload.hdf next to
 * default.xbe, in the ROM folder or a game folder). False if there's none. */
bool whd_boot_disk(char *path, size_t n);
/* Where a game's archive is unpacked: D:\whdload\<game> */
void whd_game_dir(const game_t *g, char *path, size_t n);
/* Unpacks the archive into root (once - kept for later) and writes the
 * menu.script the boot disk runs. False with a reason if it can't. */
bool whd_prepare(const game_t *g, const char *root, char *problem, size_t prob_n, whd_progress progress,
                 void *data);
