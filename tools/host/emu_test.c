/* Runs the emulator on a PC without a window, for testing.
 * usage: emu_test a500|a1200 KICKSTART [disk.adf ...] [image.hdf ...] */
#include "../../port/emu.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

static int ends_with(const char *s, const char *x)
{
    size_t a = strlen(s), b = strlen(x);
    return a >= b && !strcmp(s + a - b, x);
}

int main(int argc, char **argv)
{
    if (argc < 3) {
        fprintf(stderr, "usage: %s a500|a1200 KICKSTART [disk.adf ...] [image.hdf ...]\n", argv[0]);
        return 1;
    }
    emu_config c;
    memset(&c, 0, sizeof c);
    c.machine = !strcmp(argv[1], "a1200") ? MACHINE_A1200 : MACHINE_A500;
    strncpy(c.kickstart, argv[2], EMU_PATH - 1);
    for (int i = 3; i < argc; i++) {
        if (ends_with(argv[i], ".hdf") && c.nhard < 4) strncpy(c.hard[c.nhard++], argv[i], EMU_PATH - 1);
        else if (c.ndisks < EMU_MAX_DISKS) strncpy(c.disks[c.ndisks++], argv[i], EMU_PATH - 1);
    }
    c.hires = c.machine == MACHINE_A1200 && c.nhard;
    c.fast_mb = c.machine == MACHINE_A1200 ? 8 : 0;
    c.no_sound = getenv("AMIGA_NOSOUND") != NULL;
    if (getenv("AMIGA_CPU_SPEED")) c.cpu_speed = atoi(getenv("AMIGA_CPU_SPEED"));
    if (getenv("AMIGA_HIRES")) c.hires = atoi(getenv("AMIGA_HIRES"));
    if (getenv("AMIGA_DIR")) { strncpy(c.shared_dir, getenv("AMIGA_DIR"), EMU_PATH - 1); strcpy(c.shared_name, "Sandbox"); }
    c.sound_filter_off = getenv("AMIGA_NOFILTER") != NULL;
    c.picture_lines = getenv("AMIGA_LINES") ? atoi(getenv("AMIGA_LINES")) : 228;
    c.picture_sharp = getenv("AMIGA_SHARP") != NULL;
    c.picture_shift = getenv("AMIGA_SHIFT") ? atoi(getenv("AMIGA_SHIFT")) : 0;
    c.trace = getenv("AMIGA_TRACE") != NULL;
    if (getenv("AMIGA_PAL")) { c.video_pal = 1; c.pal_lines = atoi(getenv("AMIGA_PAL")); }   /* 576 or 480 */
    if (getenv("AMIGA_GAMEDIR")) strncpy(c.game_dir, getenv("AMIGA_GAMEDIR"), EMU_PATH - 1);
    if (getenv("AMIGA_WHDGAMES")) strncpy(c.whd_games_dir, getenv("AMIGA_WHDGAMES"), EMU_PATH - 1);
    if (getenv("AMIGA_STATE")) strncpy(c.state_base, getenv("AMIGA_STATE"), EMU_PATH - 1);
    strcpy(c.name, "host test");
    emu_run(&c);
    return 0;
}
