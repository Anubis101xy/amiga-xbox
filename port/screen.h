#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

/* Draws h picture lines (w = 320 or 640 pixels) onto a 640x480 RGB565
 * screen as `lines` Amiga lines, each doubled and centred; if lines < h
 * the picture is shrunk to fit (lines is at most 240). */
void screen_render(uint8_t *dst, int dst_pitch, const uint16_t *pixels, int w, int h, int pitch, int lines);
/* Moves the picture up (+) or down (-) by this many Amiga lines, as far as
 * the border around it allows. */
void screen_set_offset(int up);

#ifdef __cplusplus
}
#endif
