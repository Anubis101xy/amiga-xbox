#include "osd.h"
#include "screen.h"
#include "../src/font_topaz.h"
#include <string.h>

#define RGB565(r, g, b) (uint16_t)((((r) >> 3) << 11) | (((g) >> 2) << 5) | ((b) >> 3))
static const uint16_t C_BLUE = RGB565(0x00, 0x55, 0xAA), C_WHITE = RGB565(0xFF, 0xFF, 0xFF),
                      C_BLACK = RGB565(0x00, 0x00, 0x22), C_ORANGE = RGB565(0xFF, 0x88, 0x00);

/* ---- the overlay over the running game (see screen_set_overlay):
 * 640 wide, a row per TV line; text is the 8x8 font at hires size */
#define OVL_H 288                      /* TV lines: 240, or 288 on PAL 576 */
static uint16_t ovl[640 * OVL_H];
static int ovl_lo = OVL_H, ovl_hi = 0;         /* rows drawn on */

void osd_ovl_clear(void)
{
    static int first = 1;
    int from = first ? 0 : ovl_lo, to = first ? OVL_H : ovl_hi;   /* only what was drawn on */
    for (int i = from * 640; i < to * 640; i++) ovl[i] = SCREEN_CLEAR;
    first = 0;
    ovl_lo = OVL_H;
    ovl_hi = 0;
}

void osd_ovl_fill(int x, int y, int w, int h, uint16_t c)
{
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > 640) w = 640 - x;
    if (y + h > OVL_H) h = OVL_H - y;
    if (w <= 0 || h <= 0) return;
    for (int j = y; j < y + h; j++)
        for (int i = x; i < x + w; i++) ovl[j * 640 + i] = c;
    if (y < ovl_lo) ovl_lo = y;
    if (y + h > ovl_hi) ovl_hi = y + h;
}

/* The screen is shown line-doubled, so text uses every other font row
 * (8x8 cells here look like the 8x16 menu font on the TV); sx 2 draws it
 * twice as wide, like the game list's text. */
static int text_sx(int x, int y, const char *s, uint16_t c, int max_chars, int sx)
{
    int n = 0;
    for (; *s && (max_chars <= 0 || n < max_chars); s++, n++) {
        unsigned ch = (unsigned char)*s;
        if (ch < FONT_FIRST) ch = '?';
        const uint8_t *g = font_topaz[ch - FONT_FIRST];
        for (int row = 0; row < 8; row++) {
            uint8_t bits = g[row * 2];
            for (int b = 0; b < 8; b++)
                if (bits & (0x80 >> b)) osd_ovl_fill(x + (n * 8 + b) * sx, y + row, sx, 1, c);
        }
    }
    return n * 8 * sx;
}

int osd_ovl_text(int x, int y, const char *s, uint16_t c) { return text_sx(x, y, s, c, 0, 1); }

void osd_ovl_menu(const char *title, const char *const *items, int count, int sel, const char *hint, int lines)
{
    osd_ovl_fill(0, 0, 640, lines, SCREEN_DIM);          /* the game, darker */
    const int sx = 2, cols = 34;
    int w = (cols * 8 + 16) * sx, h = 12 + 14 + count * 12 + 20;
    int x0 = (640 - w) / 2, y0 = (lines - h) / 2;
    osd_ovl_fill(x0, y0, w, h, C_WHITE);                   /* window */
    osd_ovl_fill(x0 + 2 * sx, y0 + 11, w - 4 * sx, h - 13, C_BLACK);
    osd_ovl_fill(x0 + 3 * sx, y0 + 12, w - 6 * sx, h - 15, C_BLUE);
    text_sx(x0 + 6 * sx, y0 + 2, title, C_BLUE, cols, sx);
    int y = y0 + 18;
    for (int i = 0; i < count; i++, y += 12) {
        if (i == sel) osd_ovl_fill(x0 + 6 * sx, y - 2, w - 12 * sx, 11, C_ORANGE);
        text_sx(x0 + 10 * sx, y, items[i], i == sel ? C_BLACK : C_WHITE, cols - 1, sx);
    }
    text_sx(x0 + 10 * sx, y + 4, hint, C_WHITE, cols - 1, sx);
}

void osd_ovl_toast(const char *msg)
{
    int n = (int)strlen(msg);
    int w = n * 8 + 16, h = 14, x0 = 56, y0 = 18;   /* inside what TVs show */
    osd_ovl_fill(x0, y0, w, h, C_WHITE);
    osd_ovl_fill(x0 + 2, y0 + 1, w - 4, h - 2, C_BLUE);
    osd_ovl_text(x0 + 8, y0 + 3, msg, C_WHITE);
}

const uint16_t *osd_ovl_rows(int *top, int *rows)
{
    *top = ovl_lo;
    *rows = ovl_hi > ovl_lo ? ovl_hi - ovl_lo : 0;
    return *rows ? ovl + ovl_lo * 640 : 0;
}

