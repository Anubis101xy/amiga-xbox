#pragma once
#include "library.h"
#include "../port/emu.h"

/* Fills c with the machine and files to run g. Returns false (with a short
 * reason in problem) if it can't run. runs_as gets e.g. "A500, Kickstart 1.3". */
bool launch_plan(const game_t *g, emu_config *c, char *runs_as, size_t runs_n, char *problem, size_t prob_n);
