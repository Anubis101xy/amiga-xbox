#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

/* Draws h picture lines (w = 320 or 640 pixels) onto a 640x480 (or
 * 640x576) RGB565 screen as `lines` Amiga lines, each doubled and centred;
 * if lines < h the picture is shrunk to fit (lines is at most 240 / 288). */
void screen_render(uint8_t *dst, int dst_pitch, const uint16_t *pixels, int w, int h, int pitch, int lines);
/* Moves the picture up (+) or down (-) by this many Amiga lines, as far as
 * the border around it allows. */
void screen_set_offset(int up);
/* The screen's height: 480, or 576 for the PAL 576-line mode. */
void screen_set_height(int lines);

/* Something drawn over the picture: `rows` rows of 640 RGB565 pixels, one
 * per TV line (each shown twice like the picture), starting at TV line
 * `top` (0-239). SCREEN_CLEAR shows the picture, SCREEN_DIM shows it at
 * half brightness. NULL: nothing. Stays until changed. */
#define SCREEN_CLEAR 0xF81F
#define SCREEN_DIM   0xF81E
void screen_set_overlay(const uint16_t *rows640, int top, int rows);

#ifdef __cplusplus
}
#endif
