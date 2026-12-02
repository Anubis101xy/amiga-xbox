/* Picks the Amiga model, Kickstart and settings for a game. */
#include "launch.h"
#include <stdio.h>
#include <string.h>
#include <ctype.h>

/* First ROM with this Kickstart version whose description mentions model. */
static const rom_t *find_rom(int ver, const char *model)
{
    for (int i = 0; i < nroms; i++) {
        if (roms[i].ver != ver || roms[i].encrypted) continue;
        if (model && !strstr(roms[i].desc, model)) continue;
        return &roms[i];
    }
    return NULL;
}

static const rom_t *rom_for(emu_machine m)
{
    static const struct { int ver; const char *model; } a500[] = {
        {34, NULL}, {33, "A500"}, {37, NULL}, {40, "A500"}};
    /* 3.2 first: Workbench 3.2 images need it, and WHDLoad runs on it too */
    static const struct { int ver; const char *model; } a1200[] = {
        {47, "A1200"}, {46, "A1200"}, {45, "A1200"}, {40, "A1200"}, {39, "A1200"}};
    if (m == MACHINE_A500) {
        for (size_t i = 0; i < sizeof a500 / sizeof a500[0]; i++) {
            const rom_t *r = find_rom(a500[i].ver, a500[i].model);
            if (r) return r;
        }
    } else {
        for (size_t i = 0; i < sizeof a1200 / sizeof a1200[0]; i++) {
            const rom_t *r = find_rom(a1200[i].ver, a1200[i].model);
            if (r) return r;
        }
    }
    return NULL;
}

/* "AGA" as a word in the name: Lemmings3 AGA Disk01, Gloom_AGA, ... */
static bool name_says_aga(const char *s)
{
    size_t n = strlen(s);
    for (size_t i = 0; i + 3 <= n; i++) {
        if (toupper((unsigned char)s[i]) != 'A' || toupper((unsigned char)s[i + 1]) != 'G' ||
            toupper((unsigned char)s[i + 2]) != 'A') continue;
        bool before = i == 0 || !isalpha((unsigned char)s[i - 1]);
        bool after = i + 3 == n || !isalpha((unsigned char)s[i + 3]);
        if (before && after) return true;
    }
    return false;
}

bool launch_plan(const game_t *g, emu_config *c, char *runs_as, size_t runs_n, char *problem, size_t prob_n)
{
    memset(c, 0, sizeof *c);
    if (runs_as && runs_n) runs_as[0] = 0;
    if (problem && prob_n) problem[0] = 0;
    str_copy(c->name, sizeof c->name, g->name);
    c->picture_sharp = settings.picture_sharp;
    c->picture_lines = settings.picture_lines ? settings.picture_lines : 228;
    c->picture_shift = settings.picture_shift;
    c->video_pal = settings.video_pal;
    c->mouse_deadzone = settings.mouse_deadzone;
    c->mouse_speed = settings.mouse_speed;
    c->save_setting = settings_save_value;

    switch (g->type) {
    case GAME_FLOPPY:
    case GAME_ARCHIVE:
        if (ends_with_i(g->path, ".ipf") || ends_with_i(g->path, ".7z")) {
            snprintf(problem, prob_n, "%s files not supported yet", ends_with_i(g->path, ".ipf") ? ".ipf" : ".7z");
            return false;
        }
        if (name_says_aga(g->name)) {          /* stock A1200 for AGA floppies */
            c->machine = MACHINE_A1200;
            c->fast_mb = 0;
        } else {                               /* A500 with 512K expansion */
            c->machine = MACHINE_A500;
        }
        c->ndisks = g->ndisks > EMU_MAX_DISKS ? EMU_MAX_DISKS : g->ndisks;
        for (int k = 0; k < c->ndisks; k++) str_copy(c->disks[k], EMU_PATH, library_disk_path(g, k));
        break;
    case GAME_HARDDISK:                        /* "enhanced" A1200 */
        c->machine = MACHINE_A1200;
        c->fast_mb = 8;
        c->cpu_speed = 1;
        c->hires = 1;
        c->nhard = 1;
        str_copy(c->hard[0], EMU_PATH, g->path);
        break;
    case GAME_WHDLOAD:
        snprintf(problem, prob_n, "WHDLoad .lha: use a games .hdf");
        return false;
    }

    const rom_t *r = rom_for(c->machine);
    if (!r) {
        snprintf(problem, prob_n, "Needs a %s Kickstart", c->machine == MACHINE_A500 ? "1.3" : "3.x A1200");
        return false;
    }
    str_copy(c->kickstart, EMU_PATH, r->path);

    if (runs_as) {
        char ks[16];
        str_copy(ks, sizeof ks, r->desc);
        char *sp = strchr(ks, ' ');
        if (sp) *sp = 0;                       /* "3.2 (47.96) A1200" -> "3.2" */
        snprintf(runs_as, runs_n, "%s, Kickstart %s", c->machine == MACHINE_A500 ? "A500" : "A1200", ks);
    }
    return true;
}
