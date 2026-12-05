#include "gfx.h"
#include "font_topaz.h"
#include <string.h>

uint32_t gfx_fb[SCREEN_W * SCREEN_H];

void gfx_fill(int x, int y, int w, int h, uint32_t col)
{
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > SCREEN_W) w = SCREEN_W - x;
    if (y + h > SCREEN_H) h = SCREEN_H - y;
    if (w <= 0 || h <= 0) return;
    for (int j = 0; j < h; j++) {
        uint32_t *p = gfx_fb + (y + j) * SCREEN_W + x;
        for (int i = 0; i < w; i++) p[i] = col;
    }
}

int gfx_text_width(const char *s)
{
    return (int)strlen(s) * FONT_W;
}

int gfx_text(int x, int y, const char *s, uint32_t col, int max_w)
{
    int x0 = x;
    for (; *s; s++) {
        if (max_w > 0 && x + FONT_W > x0 + max_w) break;
        unsigned c = (unsigned char)*s;
        if (c < FONT_FIRST) c = '?';
        const uint8_t *g = font_topaz[c - FONT_FIRST];
        for (int row = 0; row < FONT_H; row++) {
            int py = y + row;
            if (py < 0 || py >= SCREEN_H) continue;
            uint8_t bits = g[row];
            if (!bits) continue;
            uint32_t *p = gfx_fb + py * SCREEN_W;
            for (int b = 0; b < FONT_W; b++) {
                int px = x + b;
                if ((bits & (0x80 >> b)) && px >= 0 && px < SCREEN_W) p[px] = col;
            }
        }
        x += FONT_W;
    }
    return x - x0;
}

int gfx_text_big(int x, int y, const char *s, uint32_t col, int scale)
{
    int x0 = x;
    for (; *s; s++, x += FONT_W * scale) {
        unsigned c = (unsigned char)*s;
        if (c < FONT_FIRST) c = '?';
        const uint8_t *g = font_topaz[c - FONT_FIRST];
        for (int row = 0; row < FONT_H; row++)
            for (int b = 0; b < FONT_W; b++)
                if (g[row] & (0x80 >> b)) gfx_fill(x + b * scale, y + row * scale, scale, scale, col);
    }
    return x - x0;
}

void gfx_blit(int x, int y, const uint32_t *px, int w, int h)
{
    for (int j = 0; j < h; j++) {
        int py = y + j;
        if (py < 0 || py >= SCREEN_H) continue;
        for (int i = 0; i < w; i++) {
            int qx = x + i;
            if (qx >= 0 && qx < SCREEN_W) gfx_fb[py * SCREEN_W + qx] = px[j * w + i];
        }
    }
}

void gfx_text_centred(int x0, int x1, int y, const char *s, uint32_t col)
{
    int w = gfx_text_width(s);
    if (w > x1 - x0) w = x1 - x0;
    gfx_text(x0 + (x1 - x0 - w) / 2, y, s, col, x1 - x0);
}

/* hires look: horizontal lines 2px tall, vertical lines 2px wide */
static void box(int x0, int y0, int x1, int y1, uint32_t col)
{
    gfx_fill(x0, y0, x1 - x0 + 1, 2, col);
    gfx_fill(x0, y1 - 1, x1 - x0 + 1, 2, col);
    gfx_fill(x0, y0, 2, y1 - y0 + 1, col);
    gfx_fill(x1 - 1, y0, 2, y1 - y0 + 1, col);
}

static void depth_gadgets(int x1, int y0)
{
    int gx = x1 - 46;
    gfx_fill(gx - 2, y0, 2, 20, COL_BLACK);
    box(gx + 3, y0 + 4, gx + 14, y0 + 13, COL_BLACK);
    box(gx + 8, y0 + 8, gx + 19, y0 + 17, COL_BLACK);
    gx = x1 - 23;
    gfx_fill(gx - 2, y0, 2, 20, COL_BLACK);
    box(gx + 3, y0 + 4, gx + 14, y0 + 13, COL_BLACK);
    gfx_fill(gx + 8, y0 + 8, 12, 10, COL_ORANGE);
    box(gx + 8, y0 + 8, gx + 19, y0 + 17, COL_BLACK);
}

void gfx_screen(int y, const char *title, const char *right)
{
    gfx_fill(0, 0, SCREEN_W, SCREEN_H, COL_BLUE);
    gfx_fill(0, y, SCREEN_W, 20, COL_WHITE);
    gfx_text(32, y + 2, title, COL_BLUE, 0);
    if (right && *right)
        gfx_text(SCREEN_W - 104 - gfx_text_width(right), y + 2, right, COL_BLUE, 0);
    depth_gadgets(SCREEN_W - 50, y);   /* clear of the right edge, which TVs crop */
    gfx_fill(0, y + 20, SCREEN_W, 2, COL_BLACK);
}

void gfx_window(int x0, int y0, int x1, int y1, const char *title, bool close_gadget, bool gadgets)
{
    gfx_fill(x0, y0, x1 - x0 + 1, y1 - y0 + 1, COL_WHITE);
    box(x0 + 2, y0 + 18, x1 - 2, y1 - 2, COL_BLACK);
    gfx_fill(x0 + 4, y0 + 20, x1 - x0 - 7, y1 - y0 - 23, COL_BLUE);
    int tx = x0 + 6;
    if (close_gadget) {
        box(x0 + 3, y0 + 3, x0 + 22, y0 + 17, COL_BLACK);
        gfx_fill(x0 + 9, y0 + 7, 8, 6, COL_BLUE);
        gfx_fill(x0 + 11, y0 + 9, 4, 2, COL_WHITE);
        tx = x0 + 28;
    }
    if (gadgets && x1 - x0 > 120)
        depth_gadgets(x1 - 2, y0);
    if (title && *title) {
        int room = x1 - tx - (gadgets ? 52 : 6);
        gfx_text(tx, y0 + 2, title, COL_BLUE, room);
    }
}

void gfx_button(int x0, int y0, int x1, int y1, const char *label, bool selected)
{
    gfx_fill(x0, y0, x1 - x0 + 1, y1 - y0 + 1, selected ? COL_ORANGE : COL_WHITE);
    box(x0, y0, x1, y1, COL_BLACK);
    gfx_text_centred(x0, x1, y0 + (y1 - y0 + 1 - 16) / 2, label, COL_BLACK);
}
