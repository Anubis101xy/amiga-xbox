/* Software drawing into a 640x480 ARGB buffer, Workbench 1.3 style. */
#pragma once
#include <stdint.h>
#include <stdbool.h>

#define SCREEN_W 640
#define SCREEN_H 480

/* Workbench 1.3 palette */
#define COL_BLUE   0xFF0055AAu
#define COL_WHITE  0xFFFFFFFFu
#define COL_BLACK  0xFF000022u
#define COL_ORANGE 0xFFFF8800u

extern uint32_t gfx_fb[SCREEN_W * SCREEN_H];

void gfx_fill(int x, int y, int w, int h, uint32_t col);
/* Draws text with a transparent background. Stops at max_w pixels
 * (max_w <= 0: no limit). Returns the width drawn. */
int  gfx_text(int x, int y, const char *s, uint32_t col, int max_w);
int  gfx_text_width(const char *s);
/* Text drawn scale times bigger; returns the width. */
int  gfx_text_big(int x, int y, const char *s, uint32_t col, int scale);
/* Copies w x h ARGB pixels to x, y. */
void gfx_blit(int x, int y, const uint32_t *px, int w, int h);
/* Text centred between x0 and x1 */
void gfx_text_centred(int x0, int x1, int y, const char *s, uint32_t col);

/* A blue screen with a white title bar (top edge at y). */
void gfx_screen(int y, const char *title, const char *right);
/* A white-framed window. The blue interior is x0+4..x1-4, y0+20..y1-4. */
void gfx_window(int x0, int y0, int x1, int y1, const char *title, bool close_gadget, bool depth_gadgets);
/* A requester button: white box with a black outline and centred text. */
void gfx_button(int x0, int y0, int x1, int y1, const char *label, bool selected);
