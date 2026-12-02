#pragma once
#include "library.h"
#include "gamecfg.h"
#include "../port/emu.h"

/* Fills c with the machine and files to run g, using the game's own options
 * gc (NULL: all automatic). Returns false (with a short reason in problem) if
 * it can't run. runs_as gets e.g. "A500, Kickstart 1.3". */
bool launch_plan(const game_t *g, const game_cfg_t *gc, emu_config *c, char *runs_as, size_t runs_n,
                 char *problem, size_t prob_n);

/* What "automatic" picks for a game: 0 A500, 1 A1200. */
int launch_auto_model(const game_t *g);
/* The ROM "automatic" picks for a model (0 A500, 1 A1200), or NULL. */
const rom_t *launch_auto_rom(int model);
