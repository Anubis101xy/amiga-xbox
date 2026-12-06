/* Interface between the launcher menu and the UAE4All2 core. */
#pragma once
#ifdef __cplusplus
extern "C" {
#endif

#define EMU_PATH     260
#define EMU_MAX_DISKS 16

typedef enum {
    MACHINE_A500,    /* 68000, OCS/ECS, 512K chip + 512K slow, Kickstart 1.3 */
    MACHINE_A1200,   /* 68020, AGA, 2 MB chip + 8 MB fast, Kickstart 3.x     */
} emu_machine;

typedef struct {
    emu_machine machine;
    char kickstart[EMU_PATH];

    /* Floppy disks. disks[0] goes in DF0:, the rest can be swapped in
     * from the in-game menu (multi-disk games). */
    int  ndisks;
    char disks[EMU_MAX_DISKS][EMU_PATH];

    /* Hard disk images, DH0: first (that one boots). */
    int  nhard;
    char hard[4][EMU_PATH];

    int  ntsc;        /* 1: run the Amiga at 60 Hz (NTSC) instead of 50 Hz */
    int  cpu_speed;   /* 0 normal, 1 twice as fast, 2 four times */
    int  chip_kb;     /* chip RAM: 512, 1024 or 2048 (0: the machine's own) */
    int  slow_kb;     /* slow (trapdoor) RAM: 0 or 512 (-1: the machine's own) */
    int  fast_mb;     /* fast RAM in MB (0, 1, 2, 4 or 8) */
    int  drives;      /* floppy drives, 1-4 (0: one, two for multi-disk games) */
    int  floppy_speed;/* 100 like a real drive, 200/400/800 faster */
    int  joy_port;    /* 1: pad in the mouse port (port 1) instead of port 2 */
    int  hires;       /* 1: 640-pixel display (Workbench), 0: 320 (games) */
    int  no_sound;    /* 1: no sound (speed tests) */

    /* Picture on the TV (amiga-xbox.ini, can be changed in the game menu) */
    int  picture_sharp;   /* 1: exact line doubling, cropped to 240 lines */
    int  picture_lines;   /* fit mode: TV lines used, in Amiga lines (160-240) */
    int  picture_shift;   /* sharp mode: move the picture up (+) or down (-) */
    int  video_pal;       /* 1: PAL 50 Hz output while the emulator runs, 2: try it (asks first) */
    int  pal_lines;       /* PAL 50 Hz as 576 or 480 lines; 0: not chosen yet (PAL starts
                             at 480 and 576 is tried and asked about) */
    int  mouse_deadzone;  /* right stick: how far to push before the pointer moves (of 32767) */
    int  mouse_speed;     /* right stick: pointer speed, percent */
    int  trace;           /* 1: log the first emulator traps and hard disk reads */
    int  sound_filter_off;/* 1: no Amiga low-pass/LED filter (output still averaged) */

    /* Save states and screenshots: <state_base>.st1-4, .shot (no extension here) */
    char state_base[EMU_PATH];

    /* A WHDLoad game unpacked from its .lha, shown in the Amiga as the
     * drive Game: ("" = none) */
    char game_dir[EMU_PATH];
    /* Every unpacked WHDLoad game, shown as the drive WHDGames: ("" = none) */
    char whd_games_dir[EMU_PATH];

    /* A folder on the Xbox shown in the Amiga as a drive ("" = none) */
    char shared_dir[EMU_PATH];
    char shared_name[32];  /* its volume name, e.g. "Sandbox" */

    /* Saves a setting in amiga-xbox.ini (NULL in the PC test build) */
    void (*save_setting)(const char *key, const char *value);

    char name[96];    /* shown in the in-game menu */
} emu_config;

/* Runs the emulator; returns when the user quits from the in-game menu. */
void emu_run(const emu_config *cfg);

#ifdef __cplusplus
}
#endif
