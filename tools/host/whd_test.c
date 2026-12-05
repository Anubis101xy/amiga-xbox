/* Unpacks a WHDLoad .lha the way the Xbox does, on the PC.
 * usage: whd_test ARCHIVE OUT_DIR */
#include "../../src/whd.h"
#include <stdio.h>
#include <string.h>

static void progress(int pct, void *d) { (void)d; fprintf(stderr, "\r%3d%%", pct); }

int main(int argc, char **argv)
{
    if (argc < 3) { fprintf(stderr, "usage: %s ARCHIVE OUT_DIR\n", argv[0]); return 1; }
    log_open("/dev/stderr");
    game_t g;
    memset(&g, 0, sizeof g);
    str_copy(g.path, sizeof g.path, argv[1]);
    const char *slash = strrchr(argv[1], '/');
    str_copy(g.name, sizeof g.name, slash ? slash + 1 : argv[1]);
    FILE *f = fopen(argv[1], "rb");
    if (f) { fseek(f, 0, SEEK_END); g.size = (uint32_t)ftell(f); fclose(f); }
    char problem[128];
    bool ok = whd_prepare(&g, argv[2], problem, sizeof problem, progress, NULL);
    fprintf(stderr, "\n%s %s\n", ok ? "OK" : "FAILED:", ok ? "" : problem);
    return ok ? 0 : 2;
}
