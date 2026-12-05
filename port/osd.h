/* What is drawn over the running game: the game menu, messages and the
 * on-screen keyboard, in an overlay that screen.c puts over the picture at
 * the TV's own size (screen_set_overlay). 640 wide, a row per TV line (240,
 * or 288 in the PAL 576-line mode); SCREEN_CLEAR where the game shows
 * through, SCREEN_DIM where it shows darker. RGB565. */
#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

void osd_ovl_clear(void);
void osd_ovl_fill(int x, int y, int w, int h, uint16_t c);
int  osd_ovl_text(int x, int y, const char *s, uint16_t c);   /* returns the width */
/* A menu window in the middle of `lines` TV lines, the game dimmed around
 * it; sel -1: nothing selected */
void osd_ovl_menu(const char *title, const char *const *items, int count, int sel, const char *hint, int lines);
void osd_ovl_toast(const char *msg);       /* a short message, top left */
const uint16_t *osd_ovl_rows(int *top, int *rows);           /* the rows drawn on, or NULL */

#ifdef __cplusplus
}
#endif
