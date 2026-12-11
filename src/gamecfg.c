/* Per-game options: D:\configs\<name>_<crc>.cfg, key=value lines.
 * The Xbox file system allows 42-character names, so the file name is the
 * start of the game's name plus a checksum of its path. */
#include "gamecfg.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#ifdef NXDK
#include <windows.h>
#define CONFIG_DIR "D:\\configs"
#define SAVES_DIR "D:\\saves"
#else
#include <sys/stat.h>
#define CONFIG_DIR "configs"
#define SAVES_DIR "saves"
#endif

void gamecfg_defaults(game_cfg_t *c)
{
    memset(c, 0, sizeof *c);
    c->model = c->cpu_speed = c->chip_kb = c->slow_kb = c->fast_mb = GC_AUTO;
    c->hires = c->ntsc = c->drives = c->sandbox = c->whdgames = GC_AUTO;
}

bool gamecfg_is_auto(const game_cfg_t *c)
{
    game_cfg_t d;
    gamecfg_defaults(&d);
    return !memcmp(&d, c, sizeof d);
}

/* "<start of the name>_<crc of the path>": short enough for the Xbox's
 * 42-character file names with an extension added */
void gamecfg_stem(const game_t *g, char *out, size_t n)
{
    char base[32];
    size_t k = 0;
    for (const char *s = g->name; *s && k < 26; s++)
        base[k++] = isalnum((unsigned char)*s) ? *s : '_';
    base[k] = 0;
    uint32_t crc = crc32_update(0, g->path, strlen(g->path));
    snprintf(out, n, "%s_%08X", base, (unsigned)crc);
}

static void cfg_path(const game_t *g, char *out, size_t n)
{
    char stem[48];
    gamecfg_stem(g, stem, sizeof stem);
    snprintf(out, n, "%s\\%s.cfg", CONFIG_DIR, stem);
}

void gamecfg_state_base(const game_t *g, char *out, size_t n)
{
    char stem[48];
    gamecfg_stem(g, stem, sizeof stem);
    static int made;                 /* the folder, once a run */
    if (!made++) {
#ifdef NXDK
        CreateDirectoryA(SAVES_DIR, NULL);
#else
        mkdir(SAVES_DIR, 0755);
#endif
    }
    snprintf(out, n, "%s\\%s", SAVES_DIR, stem);
}

void gamecfg_load(const game_t *g, game_cfg_t *c)
{
    gamecfg_defaults(c);
    char path[MAX_PATH], line[400];
    cfg_path(g, path, sizeof path);
    FILE *f = fopen(path, "rb");
    if (!f) return;
    while (fgets(line, sizeof line, f)) {
        char *eq = strchr(line, '=');
        if (!eq) continue;
        *eq = 0;
        char *key = line, *val = eq + 1;
        trim(key);
        trim(val);
        int n = atoi(val);
        if (!str_icmp(key, "model")) c->model = n;
        else if (!str_icmp(key, "kickstart")) str_copy(c->kick, sizeof c->kick, val);
        else if (!str_icmp(key, "cpu_speed")) c->cpu_speed = n;
        else if (!str_icmp(key, "chip_kb")) c->chip_kb = n;
        else if (!str_icmp(key, "slow_kb")) c->slow_kb = n;
        else if (!str_icmp(key, "fast_mb")) c->fast_mb = n;
        else if (!str_icmp(key, "hires")) c->hires = n;
        else if (!str_icmp(key, "ntsc")) c->ntsc = n;
        else if (!str_icmp(key, "drives")) c->drives = n;
        else if (!str_icmp(key, "joy_port")) c->joy_port = n;
        else if (!str_icmp(key, "sandbox")) c->sandbox = n;
        else if (!str_icmp(key, "whdgames")) c->whdgames = n;
        else if (!str_icmp_n(key, "dh", 2) && key[2] >= '0' && key[2] <= '3' && !key[3])
            str_copy(c->hd[key[2] - '0'], MAX_PATH, val);
    }
    fclose(f);
}

void gamecfg_save(const game_t *g, const game_cfg_t *c)
{
    char path[MAX_PATH];
    cfg_path(g, path, sizeof path);
    if (gamecfg_is_auto(c)) {
        remove(path);
        log_printf("game options: %s back to automatic", g->name);
        return;
    }
#ifdef NXDK
    CreateDirectoryA(CONFIG_DIR, NULL);
#else
    mkdir(CONFIG_DIR, 0755);
#endif
    FILE *f = fopen(path, "wb");
    if (!f) { log_printf("game options: can't write %s", path); return; }
    fprintf(f, "; Amiga Xbox options for %s\r\n; %s\r\n", g->name, g->path);
    fprintf(f, "model=%d\r\nkickstart=%s\r\ncpu_speed=%d\r\nchip_kb=%d\r\nslow_kb=%d\r\nfast_mb=%d\r\n",
            c->model, c->kick, c->cpu_speed, c->chip_kb, c->slow_kb, c->fast_mb);
    fprintf(f, "hires=%d\r\nntsc=%d\r\ndrives=%d\r\njoy_port=%d\r\nsandbox=%d\r\nwhdgames=%d\r\n", c->hires, c->ntsc,
            c->drives, c->joy_port, c->sandbox, c->whdgames);
    for (int i = 0; i < 4; i++)
        if (c->hd[i][0]) fprintf(f, "dh%d=%s\r\n", i, c->hd[i]);
    fclose(f);
    log_printf("game options: saved %s", path);
}
