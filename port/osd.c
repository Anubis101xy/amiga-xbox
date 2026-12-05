#include "osd.h"
#include "screen.h"
#include "../src/font_topaz.h"
#include <string.h>

#define OSD_MAX_W 640
#define OSD_MAX_H 240

static uint16_t base[OSD_MAX_W * OSD_MAX_H], buf[OSD_MAX_W * OSD_MAX_H];
static int ow = 320, oh = 240;

#define RGB565(r, g, b) (uint16_t)((((r) >> 3) << 11) | (((g) >> 2) << 5) | ((b) >> 3))
static const uint16_t C_BLUE = RGB565(0x00, 0x55, 0xAA), C_WHITE = RGB565(0xFF, 0xFF, 0xFF),
                      C_BLACK = RGB565(0x00, 0x00, 0x22), C_ORANGE = RGB565(0xFF, 0x88, 0x00);

void osd_capture(const uint16_t *pixels, int w, int h, int pitch_bytes)
{
    ow = w > OSD_MAX_W ? OSD_MAX_W : w;
    oh = h > OSD_MAX_H ? OSD_MAX_H : h;
    for (int y = 0; y < oh; y++) {
        const uint16_t *src = (const uint16_t *)((const uint8_t *)pixels + y * pitch_bytes);
        uint16_t *dst = base + y * ow;
        for (int x = 0; x < ow; x++)   /* quarter brightness */
            dst[x] = (uint16_t)((src[x] >> 2) & 0x39E7);
    }
}

static void fill(int x, int y, int w, int h, uint16_t c)
{
    for (int j = y; j < y + h; j++) {
        if (j < 0 || j >= oh) continue;
        for (int i = x; i < x + w; i++)
            if (i >= 0 && i < ow) buf[j * ow + i] = c;
    }
}

/* The screen is shown line-doubled, so text uses every other font row
 * (8x8 cells here look like the 8x16 menu font on the TV). In hires
 * (640 wide) characters are drawn twice as wide to keep them readable. */
static int text(int x, int y, const char *s, uint16_t c, int max_chars)
{
    int sx = ow >= 640 ? 2 : 1, n = 0;
    for (; *s && (max_chars <= 0 || n < max_chars); s++, n++) {
        unsigned ch = (unsigned char)*s;
        if (ch < FONT_FIRST) ch = '?';
        const uint8_t *g = font_topaz[ch - FONT_FIRST];
        for (int row = 0; row < 8; row++) {
            uint8_t bits = g[row * 2];
            for (int b = 0; b < 8; b++)
                if (bits & (0x80 >> b)) fill(x + (n * 8 + b) * sx, y + row, sx, 1, c);
        }
    }
    return n * 8 * sx;
}

void osd_draw_menu(const char *title, const char *const *items, int count, int sel, const char *hint)
{
    memcpy(buf, base, sizeof(uint16_t) * ow * oh);
    int sx = ow >= 640 ? 2 : 1;
    int cols = 34, w = (cols * 8 + 16) * sx, h = 12 + 14 + count * 12 + 20;
    int x0 = (ow - w) / 2, y0 = (oh - h) / 2;

    fill(x0, y0, w, h, C_WHITE);                         /* window */
    fill(x0 + 2 * sx, y0 + 11, w - 4 * sx, h - 13, C_BLACK);
    fill(x0 + 3 * sx, y0 + 12, w - 6 * sx, h - 15, C_BLUE);
    text(x0 + 6 * sx, y0 + 2, title, C_BLUE, cols);

    int y = y0 + 18;
    for (int i = 0; i < count; i++, y += 12) {
        if (i == sel) fill(x0 + 6 * sx, y - 2, w - 12 * sx, 11, C_ORANGE);
        text(x0 + 10 * sx, y, items[i], i == sel ? C_BLACK : C_WHITE, cols - 1);
    }
    text(x0 + 10 * sx, y + 4, hint, C_WHITE, cols - 1);
}

/* ---- the overlay over the running game (see screen_set_overlay):
 * 640 wide, a row per TV line; text is the 8x8 font at hires size */
static uint16_t ovl[640 * 240];
static int ovl_lo = 240, ovl_hi = 0;           /* rows drawn on */

void osd_ovl_clear(void)
{
    static int first = 1;
    int from = first ? 0 : ovl_lo, to = first ? 240 : ovl_hi;   /* only what was drawn on */
    for (int i = from * 640; i < to * 640; i++) ovl[i] = SCREEN_CLEAR;
    first = 0;
    ovl_lo = 240;
    ovl_hi = 0;
}

void osd_ovl_fill(int x, int y, int w, int h, uint16_t c)
{
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > 640) w = 640 - x;
    if (y + h > 240) h = 240 - y;
    if (w <= 0 || h <= 0) return;
    for (int j = y; j < y + h; j++)
        for (int i = x; i < x + w; i++) ovl[j * 640 + i] = c;
    if (y < ovl_lo) ovl_lo = y;
    if (y + h > ovl_hi) ovl_hi = y + h;
}

int osd_ovl_text(int x, int y, const char *s, uint16_t c)
{
    int n = 0;
    for (; *s; s++, n++) {
        unsigned ch = (unsigned char)*s;
        if (ch < FONT_FIRST) ch = '?';
        const uint8_t *g = font_topaz[ch - FONT_FIRST];
        for (int row = 0; row < 8; row++) {
            uint8_t bits = g[row * 2];
            for (int b = 0; b < 8; b++)
                if (bits & (0x80 >> b)) osd_ovl_fill(x + n * 8 + b, y + row, 1, 1, c);
        }
    }
    return n * 8;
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

const uint16_t *osd_pixels(void) { return buf; }
int osd_width(void) { return ow; }
int osd_height(void) { return oh; }
int osd_pitch(void) { return ow * 2; }
