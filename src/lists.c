/* Favourites and recently played games, kept as lists of game paths in
 * D:\favourites.txt and D:\recent.txt (newest first). */
#include "lists.h"
#include <stdio.h>
#include <string.h>

#ifdef NXDK
#define FAV_PATH    "D:\\favourites.txt"
#define RECENT_PATH "D:\\recent.txt"
#else
#define FAV_PATH    "favourites.txt"
#define RECENT_PATH "recent.txt"
#endif

#define MAX_FAV 500

static char fav[MAX_FAV][MAX_PATH];
static int nfav;
static char recent[MAX_RECENT][MAX_PATH];
static int nrecent;
static unsigned char is_fav[MAX_GAMES];

static int read_list(const char *path, char (*out)[MAX_PATH], int max)
{
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    int n = 0;
    char line[MAX_PATH + 8];
    while (n < max && fgets(line, sizeof line, f)) {
        trim(line);
        if (line[0]) str_copy(out[n++], MAX_PATH, line);
    }
    fclose(f);
    return n;
}

static void write_list(const char *path, char (*list)[MAX_PATH], int n)
{
    FILE *f = fopen(path, "w");
    if (!f) { log_printf("lists: can't write %s", path); return; }
    for (int i = 0; i < n; i++) fprintf(f, "%s\n", list[i]);
    fclose(f);
}

static int find_game(const char *path)
{
    for (int i = 0; i < ngames; i++)
        if (!str_icmp(games[i].path, path)) return i;
    return -1;
}

static void mark_favourites(void)
{
    memset(is_fav, 0, sizeof is_fav);
    for (int k = 0; k < nfav; k++) {
        int i = find_game(fav[k]);
        if (i >= 0) is_fav[i] = 1;
    }
}

void lists_load(void)
{
    nfav = read_list(FAV_PATH, fav, MAX_FAV);
    nrecent = read_list(RECENT_PATH, recent, MAX_RECENT);
    mark_favourites();
    log_printf("lists: %d favourites, %d recently played", nfav, nrecent);
}

bool lists_is_fav(int game) { return game >= 0 && game < ngames && is_fav[game]; }

bool lists_toggle_fav(int game)
{
    if (game < 0 || game >= ngames) return false;
    const char *path = games[game].path;
    int k = 0;
    while (k < nfav && str_icmp(fav[k], path)) k++;
    if (k < nfav) {                           /* remove */
        memmove(fav[k], fav[k + 1], (size_t)(nfav - k - 1) * MAX_PATH);
        nfav--;
    } else if (nfav < MAX_FAV) {
        str_copy(fav[nfav++], MAX_PATH, path);
    }
    write_list(FAV_PATH, fav, nfav);
    mark_favourites();
    return is_fav[game];
}

void lists_played(int game)
{
    if (game < 0 || game >= ngames) return;
    const char *path = games[game].path;
    int k = 0;
    while (k < nrecent && str_icmp(recent[k], path)) k++;
    if (k == nrecent && nrecent < MAX_RECENT) nrecent++;
    if (k >= nrecent) k = nrecent - 1;       /* full: the oldest drops off */
    memmove(recent[1], recent[0], (size_t)k * MAX_PATH);
    str_copy(recent[0], MAX_PATH, path);
    write_list(RECENT_PATH, recent, nrecent);
}

int lists_favourites(int *out, int max)
{
    int n = 0;
    for (int i = 0; i < ngames && n < max; i++)
        if (is_fav[i]) out[n++] = i;
    return n;
}

int lists_recent(int *out, int max)
{
    int n = 0;
    for (int k = 0; k < nrecent && n < max; k++) {
        int i = find_game(recent[k]);
        if (i >= 0) out[n++] = i;
    }
    return n;
}
