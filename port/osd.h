/* In-game menu drawn over a dimmed copy of the Amiga screen (RGB565). */
#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

void osd_capture(const uint16_t *pixels, int w, int h, int pitch_bytes);
void osd_draw_menu(const char *title, const char *const *items, int count, int sel, const char *hint);
/* The overlay over the running game (screen_set_overlay): 640 x 240,
 * SCREEN_CLEAR where the game shows through. */
void osd_ovl_clear(void);
void osd_ovl_fill(int x, int y, int w, int h, uint16_t c);
int osd_ovl_text(int x, int y, const char *s, uint16_t c);   /* returns the width */
void osd_ovl_toast(const char *msg);       /* a short message, top left */
const uint16_t *osd_ovl_rows(int *top, int *rows);           /* the rows drawn on, or NULL */
const uint16_t *osd_pixels(void);
int osd_width(void);
int osd_height(void);
int osd_pitch(void);

#ifdef __cplusplus
}
#endif
