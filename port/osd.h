/* In-game menu drawn over a dimmed copy of the Amiga screen (RGB565). */
#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

void osd_capture(const uint16_t *pixels, int w, int h, int pitch_bytes);
void osd_draw_menu(const char *title, const char *const *items, int count, int sel, const char *hint);
const uint16_t *osd_pixels(void);
int osd_width(void);
int osd_height(void);
int osd_pitch(void);

#ifdef __cplusplus
}
#endif
