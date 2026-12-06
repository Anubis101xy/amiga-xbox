/* Unpacks a WHDLoad .lha the way the Xbox does, on the PC, into whdload/
 * in the current folder. usage: whd_test ARCHIVE */
#include "../../src/whd.h"
#include <stdio.h>
#include <string.h>

static void progress(int pct, void *d) { (void)d; fprintf(stderr, "\r%3d%%", pct); }

int main(int argc, char **argv)
{
    if (argc < 2) { fprintf(stderr, "usage: %s ARCHIVE | --install\n", argv[0]); return 1; }
    log_open("/dev/stderr");
    if (!strcmp(argv[1], "--install")) {        /* writes whdload/Install */
        char dir[MAX_PATH], problem[96];
        bool ok = whd_prepare_install(dir, sizeof dir, problem, sizeof problem);
        fprintf(stderr, "%s %s\n", ok ? "OK" : "FAILED:", ok ? dir : problem);
        return ok ? 0 : 2;
    }
    game_t g;
    memset(&g, 0, sizeof g);
    str_copy(g.path, sizeof g.path, argv[1]);
    const char *slash = strrchr(argv[1], '/');
    str_copy(g.name, sizeof g.name, slash ? slash + 1 : argv[1]);
    FILE *f = fopen(argv[1], "rb");
    if (f) { fseek(f, 0, SEEK_END); g.size = (uint32_t)ftell(f); fclose(f); }
    char problem[128];
    bool ok = whd_prepare(&g, problem, sizeof problem, progress, NULL);
    fprintf(stderr, "\n%s %s\n", ok ? "OK" : "FAILED:", ok ? "" : problem);
    return ok ? 0 : 2;
}
