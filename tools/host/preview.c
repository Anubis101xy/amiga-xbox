/* Renders the stage 1 menu to a PPM image on the host, using the real
 * drawing and scanning code. usage: preview GAMES_DIR ROM_DIR OUT.ppm [request]
 * env: SEL=n, VIEW=0/1/2/3 (all/favourites/recent/hard drives), JUMP=1/-1,
 *      SCREEN=settings/options/hd, HDF_DIR=folder of .hdf files */
#include "../../port/emu.h"
void emu_run(const emu_config *c) { (void)c; }
#define main app_main
#include "../../src/main.c"
#undef main
int main(int argc, char **argv)
{
    snprintf(video_info, sizeof video_info, "PAL 50Hz");
    settings.ngame_dirs = 1;
    str_copy(settings.game_dirs[0], MAX_PATH, argv[1]);
    str_copy(settings.rom_dir, MAX_PATH, argv[2]);
    if (getenv("HDF_DIR")) { settings.nhdf_dirs = 1; str_copy(settings.hdf_dirs[0], MAX_PATH, getenv("HDF_DIR")); }
    settings.mouse_speed = 100; settings.mouse_deadzone = 8000; settings.picture_lines = 228;
    settings.floppy_speed = 100;
    pads[0] = &host_pad;
    rescan();
    if (getenv("VIEW")) { view_mode = atoi(getenv("VIEW")); build_view(); }
    move_sel(getenv("SEL") ? atoi(getenv("SEL")) : 3);
    if (getenv("JUMP")) jump_to_letter(atoi(getenv("JUMP")), 0);
    show_request = argc > 4 && !getenv("SCREEN");
    bool dirty = false;
    picture_update(1000, &dirty);
    draw_all();
    if (getenv("SCREEN")) {             /* settings or options, drawn once */
        preview_once = 1;
        int boot;
        if (!strcmp(getenv("SCREEN"), "settings")) settings_screen();
        else if (!strcmp(getenv("SCREEN"), "hd")) hd_setup_screen(cur_game(), &boot);
        else game_options_screen(&games[cur_game()]);
    }
    FILE *f = fopen(argv[3], "wb");
    fprintf(f, "P6\n%d %d\n255\n", SCREEN_W, SCREEN_H);
    for (int i = 0; i < SCREEN_W * SCREEN_H; i++) {
        uint32_t c = gfx_fb[i];
        unsigned char rgb[3] = { c >> 16, c >> 8, c };
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
    return 0;
}
