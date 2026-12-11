/* Picks the Amiga model, Kickstart and settings for a game. */
#include "launch.h"
#include "whd.h"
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

/* The newest suitable ROM for a model, unless the Settings name one. */
const rom_t *launch_auto_rom(int model)
{
    const rom_t *chosen = library_rom_by_file(model == 0 ? settings.kick_a500 : settings.kick_a1200);
    if (chosen && !chosen->encrypted) return chosen;
    static const struct { int ver; const char *model; } a500[] = {
        {34, NULL}, {33, "A500"}, {37, NULL}, {40, "A500"}};
    /* 3.2 first: Workbench 3.2 images need it, and WHDLoad runs on it too */
    static const struct { int ver; const char *model; } a1200[] = {
        {47, "A1200"}, {46, "A1200"}, {45, "A1200"}, {40, "A1200"}, {39, "A1200"}};
    if (model == 0) {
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

int launch_auto_model(const game_t *g)
{
    if (g->type == GAME_HARDDISK || g->type == GAME_WHDLOAD) return 1;
    return name_says_aga(g->name) ? 1 : 0;
}

bool launch_plan(const game_t *g, const game_cfg_t *gc, emu_config *c, char *runs_as, size_t runs_n,
                 char *problem, size_t prob_n)
{
    game_cfg_t none;
    if (!gc) { gamecfg_defaults(&none); gc = &none; }
    memset(c, 0, sizeof *c);
    if (runs_as && runs_n) runs_as[0] = 0;
    if (problem && prob_n) problem[0] = 0;
    str_copy(c->name, sizeof c->name, g->name);
    c->picture_sharp = settings.picture_sharp;
    c->picture_lines = settings.picture_lines ? settings.picture_lines : 228;
    c->picture_shift = settings.picture_shift;
    c->video_pal = settings.video_pal;
    c->pal_lines = settings.pal_lines;
    c->mouse_deadzone = settings.mouse_deadzone;
    c->mouse_speed = settings.mouse_speed;
    c->floppy_speed = settings.floppy_speed;
    c->no_sound = settings.sound_off;
    c->trace = settings.trace;
    c->sound_filter_off = settings.sound_filter_off;
    c->save_setting = settings_save_value;
    c->slow_kb = -1;

    char boot[MAX_PATH];
    if (g->type == GAME_WHDLOAD && !whd_boot_disk(boot, sizeof boot)) {
        snprintf(problem, prob_n, "Needs WinUAEX's _whdload.hdf");
        return false;
    }
    if (ends_with_i(g->path, ".ipf") || ends_with_i(g->path, ".7z")) {
        snprintf(problem, prob_n, "%s files not supported yet", ends_with_i(g->path, ".ipf") ? ".ipf" : ".7z");
        return false;
    }

    /* automatic choices */
    int model = launch_auto_model(g);
    if (g->type == GAME_HARDDISK) {            /* "enhanced" A1200 */
        c->fast_mb = 8;
        c->cpu_speed = 1;
        c->hires = 1;
        str_copy(c->hard[c->nhard++], EMU_PATH, g->path);
        /* the WHDLoad games, for Workbench (unpacked before it starts) */
        for (int i = 0; i < ngames && gc->whdgames != 0; i++)
            if (games[i].type == GAME_WHDLOAD) { str_copy(c->whd_games_dir, EMU_PATH, whd_games_dir()); break; }
    } else if (g->type == GAME_WHDLOAD) {      /* A1200 with fast RAM to preload into */
        c->fast_mb = 8;
        c->cpu_speed = 1;
        str_copy(c->hard[c->nhard++], EMU_PATH, boot);
        whd_game_dir(g, c->game_dir, sizeof c->game_dir);
        str_copy(c->whd_games_dir, EMU_PATH, whd_games_dir());
    } else {
        c->ndisks = g->ndisks > EMU_MAX_DISKS ? EMU_MAX_DISKS : g->ndisks;
        for (int k = 0; k < c->ndisks; k++) str_copy(c->disks[k], EMU_PATH, library_disk_path(g, k));
    }

    /* the game's own options */
    if (gc->model != GC_AUTO && gc->model != model) {
        model = gc->model;
        if (g->type != GAME_HARDDISK && g->type != GAME_WHDLOAD) c->fast_mb = 0;
    }
    if (gc->cpu_speed != GC_AUTO) c->cpu_speed = gc->cpu_speed;
    if (gc->chip_kb != GC_AUTO) c->chip_kb = gc->chip_kb;
    if (gc->slow_kb != GC_AUTO) c->slow_kb = gc->slow_kb;
    if (gc->fast_mb != GC_AUTO) c->fast_mb = gc->fast_mb;
    if (gc->hires != GC_AUTO) c->hires = gc->hires;
    if (gc->ntsc != GC_AUTO) c->ntsc = gc->ntsc;
    if (gc->drives != GC_AUTO) c->drives = gc->drives;
    c->joy_port = gc->joy_port;
    /* DH0: is the game itself (or WHDLoad's boot disk); the options add DH1: on */
    bool own_dh0 = g->type == GAME_HARDDISK || g->type == GAME_WHDLOAD;
    for (int i = own_dh0 ? 1 : 0; i < 4 && c->nhard < 4; i++) {
        if (!gc->hd[i][0]) continue;
        bool dup = false;                      /* an image can only be opened once */
        for (int j = 0; j < c->nhard && !dup; j++) dup = !str_icmp(c->hard[j], gc->hd[i]);
        if (!dup) str_copy(c->hard[c->nhard++], EMU_PATH, gc->hd[i]);
    }
    c->machine = model == 1 ? MACHINE_A1200 : MACHINE_A500;

    /* Sandbox: on for hard disk games unless switched off; floppy games only
     * if their options say so (it adds an expansion board some don't like) */
    int sandbox = gc->sandbox != GC_AUTO ? gc->sandbox : (!settings.sandbox_off && c->nhard > 0);
    const char *sb = sandbox ? library_sandbox_dir() : NULL;
    if (sb) {
        str_copy(c->shared_dir, EMU_PATH, sb);
        str_copy(c->shared_name, sizeof c->shared_name, "Sandbox");
    }

    const rom_t *r = library_rom_by_file(gc->kick);
    /* WinUAEX's WHDLoad boot disk is made for 3.1: on 3.2 it asks for
     * workbench.library, which 3.2 keeps on disk */
    if ((!r || r->encrypted) && g->type == GAME_WHDLOAD && model == 1 && !library_rom_by_file(settings.kick_a1200)) {
        r = find_rom(40, "A1200");
        if (!r) r = find_rom(39, "A1200");
    }
    if (!r || r->encrypted) r = launch_auto_rom(model);
    if (!r) {
        snprintf(problem, prob_n, "Needs a %s Kickstart", model == 0 ? "1.3" : "3.x A1200");
        return false;
    }
    str_copy(c->kickstart, EMU_PATH, r->path);
    gamecfg_state_base(g, c->state_base, sizeof c->state_base);

    if (runs_as) {
        char ks[16];
        str_copy(ks, sizeof ks, r->desc);
        char *sp = strchr(ks, ' ');
        if (sp) *sp = 0;                       /* "3.2 (47.96) A1200" -> "3.2" */
        snprintf(runs_as, runs_n, "%s, Kickstart %s%s%s", model == 0 ? "A500" : "A1200", ks,
                 g->type == GAME_WHDLOAD ? ", WHDLoad" : "", gamecfg_is_auto(gc) ? "" : " *");
    }
    return true;
}

bool launch_whdload_install(const game_t *g, emu_config *c, char *problem, size_t prob_n)
{
    char boot[MAX_PATH], dir[MAX_PATH];
    if (!whd_boot_disk(boot, sizeof boot)) {
        snprintf(problem, prob_n, "Needs WinUAEX's _whdload.hdf");
        return false;
    }
    if (!launch_plan(g, NULL, c, NULL, 0, problem, prob_n)) return false;
    if (!whd_prepare_install(dir, sizeof dir, problem, prob_n)) return false;
    /* the WHDLoad boot disk starts, with the Workbench disk as DH1: */
    c->nhard = 0;
    str_copy(c->hard[c->nhard++], EMU_PATH, boot);
    str_copy(c->hard[c->nhard++], EMU_PATH, g->path);
    str_copy(c->game_dir, EMU_PATH, dir);
    c->whd_games_dir[0] = c->shared_dir[0] = c->state_base[0] = 0;
    c->hires = 0;
    const rom_t *r = find_rom(40, "A1200");
    if (!r) r = find_rom(39, "A1200");
    if (r) str_copy(c->kickstart, EMU_PATH, r->path);
    snprintf(c->name, sizeof c->name, "Installing WHDLoad");
    return true;
}
