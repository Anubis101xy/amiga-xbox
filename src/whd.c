/* WHDLoad games straight from .lha archives.
 *
 * Archives are unpacked once (kept, so saved positions and high scores
 * stay) into one folder, D:\whdload\Games, the way WHDLoad games sit in a
 * Games drawer on a real Amiga: the Amiga sees it as the drive WHDGames:,
 * also on Workbench, where the games' own icons start them.
 *
 * Started from the game list, the Amiga boots the user's own WHDLoad boot
 * disk, _whdload.hdf from WinUAEX. Its startup-sequence runs Game:menu.script,
 * where Game: is the game's small folder D:\whdload\Start\<game>: the script
 * goes into the game's drawer on WHDGames: and starts WHDLoad. (With more
 * than one " C:WHDLoad " in it, the boot disk runs the whole script rather
 * than just that line.)
 *
 * The same boot disk with an install script as Game: copies WHDLoad and its
 * Kickstart files onto a Workbench hard disk (DH1:).
 *
 * Amiga names the Xbox's FATX can't store (too long, or characters it
 * doesn't allow) get a short name on the Xbox and an entry in that folder's
 * _UAEFSDB.___, which the emulator's folder drive reads to show the Amiga
 * name again. */
#include "whd.h"
#include "gamecfg.h"
#include "../ext/lhasa/public/lhasa.h"
#include "../ext/lhasa/crc16.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>

#ifdef NXDK
#include <windows.h>
#define WHD_DIR "D:\\whdload"
#define SEP "\\"
#else
#include <sys/stat.h>
#define WHD_DIR "whdload"
#define SEP "/"
#endif
#define GAMES_DIR WHD_DIR SEP "Games"
#define START_DIR WHD_DIR SEP "Start"
#define INSTALL_DIR WHD_DIR SEP "Install"

#define MARKER "_amigaxbox.txt"
#define FSDB_FILE "_UAEFSDB.___"

static bool exists(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (f) fclose(f);
    return f != NULL;
}

static void make_dir(const char *path)
{
#ifdef NXDK
    CreateDirectoryA(path, NULL);
#else
    mkdir(path, 0755);
#endif
}

bool whd_boot_disk(char *out, size_t n)
{
    static const char *const names[] = {"_whdload.hdf", "whdload.hdf"};
    const char *dirs[2 + MAX_GAME_DIRS];
    int nd = 0;
#ifdef NXDK
    dirs[nd++] = "D:";
#else
    dirs[nd++] = ".";
#endif
    dirs[nd++] = settings.rom_dir;
    for (int i = 0; i < settings.ngame_dirs; i++) dirs[nd++] = settings.game_dirs[i];
    for (int d = 0; d < nd; d++)
        for (int k = 0; k < 2; k++) {
            snprintf(out, n, "%s" SEP "%s", dirs[d], names[k]);
            if (exists(out)) return true;
        }
    out[0] = 0;
    return false;
}

void whd_game_dir(const game_t *g, char *out, size_t n)
{
    char stem[48];
    gamecfg_stem(g, stem, sizeof stem);
    snprintf(out, n, "%s" SEP "%s", START_DIR, stem);
}

const char *whd_games_dir(void) { return GAMES_DIR; }

/* ---- names on the Xbox */

/* FATX: up to 42 characters: letters, digits, space and !#$%&'()-.@[]^_`{}~ */
static bool fatx_ok(const char *s)
{
    size_t len = strlen(s);
    if (!len || len > 42 || s[len - 1] == '.' || s[len - 1] == ' ') return false;
    if (!strcmp(s, ".") || !strcmp(s, "..") || !str_icmp(s, FSDB_FILE) || !str_icmp(s, MARKER)) return false;
    for (; *s; s++) {
        unsigned char c = (unsigned char)*s;
        if (isalnum(c) || c == ' ') continue;
        if (!strchr("!#$%&'()-.@[]^_`{}~", c) || c >= 0x80) return false;
    }
    return true;
}

/* The Xbox name for an Amiga name: the same if it can be stored, otherwise
 * "_x" and a checksum of the name, keeping a short extension. */
static bool xbox_name(const char *aname, char *out, size_t n)
{
    if (fatx_ok(aname)) { str_copy(out, n, aname); return false; }
    uint32_t crc = crc32_update(0, aname, strlen(aname));
    const char *dot = strrchr(aname, '.');
    char ext[8] = "";
    if (dot && strlen(dot) <= 6) {
        str_copy(ext, sizeof ext, dot);
        if (!fatx_ok(ext + 1)) ext[0] = 0;
    }
    snprintf(out, n, "_x%08X%s", (unsigned)crc, ext);
    return true;
}

/* Adds "Amiga name -> Xbox name" to a folder's _UAEFSDB.___ unless it's
 * there already (folders are shared by every game unpacked into them). */
static void fsdb_add(const char *host_dir, const char *aname, const char *nname)
{
    char path[MAX_PATH];
    snprintf(path, sizeof path, "%s" SEP FSDB_FILE, host_dir);
    /* 1 valid, 4 protection bits (big endian, 0 = all allowed), 257 Amiga
     * name, 257 Xbox name, 81 comment */
    unsigned char rec[1 + 4 + 257 + 257 + 81];
    FILE *f = fopen(path, "rb");
    if (f) {
        bool have = false;
        while (!have && fread(rec, 1, sizeof rec, f) == sizeof rec)
            have = rec[0] && !strncmp((char *)rec + 5, aname, 256);
        fclose(f);
        if (have) return;
    }
    f = fopen(path, "ab");
    if (!f) { log_printf("whdload: can't write %s", path); return; }
    memset(rec, 0, sizeof rec);
    rec[0] = 1;
    strncpy((char *)rec + 5, aname, 256);
    strncpy((char *)rec + 5 + 257, nname, 256);
    fwrite(rec, 1, sizeof rec, f);
    fclose(f);
}

/* Makes the Xbox path for an Amiga path below root ("Lotus/data/" +
 * "intro"), creating the folders on the way. */
static void host_path(const char *root, const char *apath, const char *afile, char *out, size_t n)
{
    str_copy(out, n, root);
    char comp[256];
    const char *p = apath ? apath : "";
    while (*p) {
        size_t len = strcspn(p, "/");
        if (len) {
            snprintf(comp, sizeof comp, "%.*s", (int)len, p);
            char hname[64], dir[MAX_PATH];
            bool mapped = xbox_name(comp, hname, sizeof hname);
            snprintf(dir, sizeof dir, "%s" SEP "%s", out, hname);
            if (mapped && !exists(dir)) fsdb_add(out, comp, hname);
            make_dir(dir);
            str_copy(out, n, dir);
        }
        p += len;
        if (*p == '/') p++;
    }
    if (afile) {
        char hname[64];
        if (xbox_name(afile, hname, sizeof hname)) fsdb_add(out, afile, hname);
        size_t l = strlen(out);
        snprintf(out + l, n - l, SEP "%s", hname);
    }
}

static bool is_slave(const char *name)
{
    return name && ends_with_i(name, ".slave");
}

/* ---- unpacking */

static bool unpack(const char *archive, const char *root, char *slave, size_t slave_n, char *problem,
                   size_t prob_n, whd_progress progress, void *pdata)
{
    FILE *af = fopen(archive, "rb");
    if (!af) { snprintf(problem, prob_n, "Can't open the archive"); return false; }
    fseek(af, 0, SEEK_END);
    long total = ftell(af);
    fseek(af, 0, SEEK_SET);
    LHAInputStream *in = lha_input_stream_from_FILE(af);
    LHAReader *r = in ? lha_reader_new(in) : NULL;
    if (!r) {
        if (in) lha_input_stream_free(in);
        fclose(af);
        snprintf(problem, prob_n, "Not an LhA archive");
        return false;
    }
    slave[0] = 0;
    int slave_depth = 99, files = 0;
    bool ok = true;
    static uint8_t buf[64 * 1024];
    LHAFileHeader *h;
    while ((h = lha_reader_next_file(r)) != NULL) {
        if (lha_reader_current_is_fake(r)) continue;
        char path[MAX_PATH];
        if (!strcmp(h->compress_method, LHA_COMPRESS_TYPE_DIR) || !h->filename) {
            host_path(root, h->path, NULL, path, sizeof path);
            continue;
        }
        host_path(root, h->path, h->filename, path, sizeof path);
        FILE *f = fopen(path, "wb");
        if (!f) {
            snprintf(problem, prob_n, "Can't write %s", h->filename);
            ok = false;
            break;
        }
        size_t got;
        uint64_t written = 0;
        uint16_t crc = 0;
        while ((got = lha_reader_read(r, buf, sizeof buf)) > 0) {
            lha_crc16_buf(&crc, buf, got);
            written += got;
            if (fwrite(buf, 1, got, f) != got) { ok = false; break; }
        }
        fclose(f);
        if (!ok) { snprintf(problem, prob_n, "Xbox disk full?"); break; }
        if (written != h->length || crc != h->crc) {
            log_printf("whdload: %s%s: %lu of %lu bytes, crc %04X not %04X", h->path ? h->path : "", h->filename,
                       (unsigned long)written, (unsigned long)h->length, crc, h->crc);
            snprintf(problem, prob_n, "Archive damaged (%s)", h->filename);
            ok = false;
            break;
        }
        files++;
        /* the slave nearest the top: "Lotus/Lotus.slave" */
        if (is_slave(h->filename)) {
            int depth = 0;
            for (const char *p = h->path ? h->path : ""; *p; p++) depth += *p == '/';
            if (depth < slave_depth) {
                slave_depth = depth;
                snprintf(slave, slave_n, "%s%s", h->path ? h->path : "", h->filename);
            }
        }
        if (progress && total > 0) progress((int)(ftell(af) * 100 / total), pdata);
    }
    lha_reader_free(r);
    lha_input_stream_free(in);
    fclose(af);
    log_printf("whdload: unpacked %d files from %s, slave %s", files, archive, slave[0] ? slave : "none");
    if (ok && !files) { snprintf(problem, prob_n, "The archive is empty or damaged"); ok = false; }
    if (ok && !slave[0]) { snprintf(problem, prob_n, "No WHDLoad .slave in the archive"); ok = false; }
    return ok;
}

bool whd_prepare(const game_t *g, char *problem, size_t prob_n, whd_progress progress, void *pdata)
{
    char root[MAX_PATH], marker[MAX_PATH], line[MAX_PATH + 32], slave[MAX_PATH];
    whd_game_dir(g, root, sizeof root);
    snprintf(marker, sizeof marker, "%s" SEP MARKER, root);
    /* unpacked before from the same archive: "<size> <slave>" */
    char want[32];
    snprintf(want, sizeof want, "%lu ", (unsigned long)g->size);
    FILE *f = fopen(marker, "rb");
    if (f) {
        bool same = fgets(line, sizeof line, f) && !strncmp(line, want, strlen(want));
        fclose(f);
        if (same) {
            log_printf("whdload: %s already unpacked", root);
            return true;
        }
    }
    make_dir(WHD_DIR);
    make_dir(GAMES_DIR);
    make_dir(START_DIR);
    make_dir(root);
    if (!unpack(g->path, GAMES_DIR, slave, sizeof slave, problem, prob_n, progress, pdata)) return false;

    /* what the boot disk's startup-sequence runs: into the game's drawer
     * on WHDGames:, then WHDLoad */
    char drawer[MAX_PATH];
    str_copy(drawer, sizeof drawer, slave);
    char *slash = strrchr(drawer, '/');
    const char *slave_name = slash ? slash + 1 : slave;
    if (slash) *slash = 0; else drawer[0] = 0;
    snprintf(line, sizeof line, "%s" SEP "menu.script", root);
    f = fopen(line, "wb");
    if (!f) { snprintf(problem, prob_n, "Can't write menu.script"); return false; }
    fprintf(f, ".\nCD \"WHDGames:%s\" ; C:WHDLoad \n C:WHDLoad \"%s\" PRELOAD\n", drawer, slave_name);
    fclose(f);
    snprintf(line, sizeof line, "%s" SEP "file_id.diz", root);
    f = fopen(line, "wb");
    if (f) { fprintf(f, "%s\n", g->name); fclose(f); }
    f = fopen(marker, "wb");
    if (f) { fprintf(f, "%s%s\n", want, slave); fclose(f); }
    return true;
}

int whd_prepare_all(whd_progress progress, void *pdata)
{
    int total = 0, done = 0, failed = 0;
    for (int i = 0; i < ngames; i++) total += games[i].type == GAME_WHDLOAD;
    for (int i = 0; i < ngames; i++) {
        if (games[i].type != GAME_WHDLOAD) continue;
        char problem[96];
        if (progress) progress(done * 100 / (total ? total : 1), (void *)games[i].name);
        if (!whd_prepare(&games[i], problem, sizeof problem, NULL, NULL)) {
            log_printf("whdload: %s: %s", games[i].path, problem);
            failed++;
        }
        done++;
    }
    return total - failed;
}

bool whd_prepare_install(char *dir, size_t n, char *problem, size_t prob_n)
{
    make_dir(WHD_DIR);
    make_dir(INSTALL_DIR);
    str_copy(dir, n, INSTALL_DIR);
    char path[MAX_PATH];
    snprintf(path, sizeof path, "%s" SEP "file_id.diz", INSTALL_DIR);
    FILE *f = fopen(path, "wb");
    if (f) { fprintf(f, "Installing WHDLoad on the hard disk DH1:\n"); fclose(f); }
    snprintf(path, sizeof path, "%s" SEP "menu.script", INSTALL_DIR);
    f = fopen(path, "wb");
    if (!f) { snprintf(problem, prob_n, "Can't write the install script"); return false; }
    /* run by _whdload.hdf (SYS:) with the Workbench disk as DH1: */
    fputs(".\n"
          "FailAt 21\n"
          "IF NOT EXISTS DH1:C\n"
          "  ECHO \"DH1: doesn't look like a Workbench disk - nothing copied.\"\n"
          "  SKIP Done\n"
          "ENDIF\n"
          "ECHO \"Copying WHDLoad to DH1:C ...\"\n"
          "Copy SYS:C/WHDLoad DH1:C/ CLONE QUIET\n"
          "IF NOT EXISTS DH1:Devs/Kickstarts\n"
          "  MakeDir DH1:Devs/Kickstarts\n"
          "ENDIF\n"
          "ECHO \"Copying the Kickstart files to DH1:Devs/Kickstarts ...\"\n"
          "Copy SYS:Devs/Kickstarts/#? DH1:Devs/Kickstarts/ CLONE QUIET\n"
          "IF EXISTS DH1:C/WHDLoad\n"
          "  ECHO \"installed\" >Game:installed.txt\n"
          "  ECHO \"*NWHDLoad is installed.\"\n"
          "  Request title=\"WHDLoad\" text=\"WHDLoad is installed on your Workbench.*N*NPress Start and quit, then start*Nthe Workbench: the WHDLoad games*Nare on the drive WHDGames:\" gads=\"OK\"\n"
          "ELSE\n"
          "  ECHO \"*NSomething went wrong: WHDLoad isn't on DH1:C.\"\n"
          "  Request title=\"WHDLoad\" text=\"Something went wrong:*NWHDLoad isn't on DH1:C.\" gads=\"OK\"\n"
          "ENDIF\n"
          "LAB Done\n", f);
    fclose(f);
    snprintf(path, sizeof path, "%s" SEP "installed.txt", INSTALL_DIR);
    remove(path);
    return true;
}

bool whd_installed_ok(void)
{
    char path[MAX_PATH];
    snprintf(path, sizeof path, "%s" SEP "installed.txt", INSTALL_DIR);
    return exists(path);
}
