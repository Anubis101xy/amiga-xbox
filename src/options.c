/* Options window drawing. Layout: a window over the game list area, a row
 * per option (label on the left, value on the right), a help line at the
 * bottom. Choices show "< value >", sliders a bar and the value. */
#include "options.h"
#include "gfx.h"
#include <stdio.h>
#include <string.h>

#define WX0 32
#define WX1 608
#define WY0 48
#define WY1 428
#define ROW_H 18
#define ROWS_Y0 (WY0 + 28)
#define HELP_Y (WY1 - 30)
#define ROWS ((HELP_Y - 8 - ROWS_Y0) / ROW_H)
#define VAL_X (WX0 + 250)

bool options_change(opt_t *o, int dir)
{
    int old = o->value;
    switch (o->kind) {
    case OPT_CHOICE:
        if (o->count < 2) return false;
        o->value = (o->value + dir + o->count) % o->count;
        break;
    case OPT_SLIDER:
        o->value += dir * o->step;
        if (o->value < o->min) o->value = o->min;
        if (o->value > o->max) o->value = o->max;
        break;
    default:
        return false;
    }
    return o->value != old;
}

static void draw_slider(int x, int y, const opt_t *o, bool sel)
{
    const int w = 150, h = 10;
    uint32_t fg = sel ? COL_BLACK : COL_WHITE;
    gfx_fill(x, y + 3, w, 2, fg);
    gfx_fill(x, y + 3 + h - 2, w, 2, fg);
    gfx_fill(x, y + 3, 2, h, fg);
    gfx_fill(x + w - 2, y + 3, 2, h, fg);
    int range = o->max - o->min;
    int fill = range > 0 ? (w - 8) * (o->value - o->min) / range : 0;
    gfx_fill(x + 4, y + 6, fill, h - 6, sel ? COL_BLUE : COL_ORANGE);
    char buf[48];
    const char *t = o->name ? o->name(o, o->value, buf, sizeof buf) : "";
    if (!o->name) { snprintf(buf, sizeof buf, "%d", o->value); t = buf; }
    gfx_text(x + w + 10, y + 1, t, fg, WX1 - 12 - (x + w + 10));
}

void options_draw(const char *title, const opt_t *opts, int n, int sel)
{
    gfx_window(WX0, WY0, WX1, WY1, title, true, true);
    int top = 0;
    if (sel >= ROWS) top = sel - ROWS + 1;
    for (int r = 0; r < ROWS && top + r < n; r++) {
        const opt_t *o = &opts[top + r];
        int y = ROWS_Y0 + r * ROW_H;
        bool is_sel = top + r == sel;
        if (is_sel) gfx_fill(WX0 + 4, y, WX1 - WX0 - 7 - 14, ROW_H, COL_ORANGE);
        uint32_t fg = is_sel ? COL_BLACK : COL_WHITE;
        char buf[96], line[112];
        switch (o->kind) {
        case OPT_ACTION:
            gfx_text(WX0 + 12, y + 1, o->label, is_sel ? COL_BLACK : COL_ORANGE, WX1 - WX0 - 40);
            break;
        case OPT_TEXT:
            gfx_text(WX0 + 12, y + 1, o->label, fg, VAL_X - WX0 - 20);
            gfx_text(VAL_X, y + 1, o->name ? o->name(o, 0, buf, sizeof buf) : "", fg, WX1 - 26 - VAL_X);
            break;
        case OPT_CHOICE:
            gfx_text(WX0 + 12, y + 1, o->label, fg, VAL_X - WX0 - 20);
            snprintf(line, sizeof line, o->count > 1 ? "< %s >" : "%s", o->name(o, o->value, buf, sizeof buf));
            gfx_text(VAL_X, y + 1, line, fg, WX1 - 26 - VAL_X);
            break;
        case OPT_SLIDER:
            gfx_text(WX0 + 12, y + 1, o->label, fg, VAL_X - WX0 - 20);
            draw_slider(VAL_X, y, o, is_sel);
            break;
        }
    }
    /* scroll bar */
    int bx = WX1 - 16, by0 = ROWS_Y0, bh = ROWS * ROW_H;
    gfx_fill(bx, by0, 10, bh, COL_WHITE);
    if (n > ROWS) {
        int kh = bh * ROWS / n;
        int ky = by0 + (bh - kh) * top / (n - ROWS);
        gfx_fill(bx + 2, ky, 6, kh, COL_BLUE);
    } else {
        gfx_fill(bx + 2, by0, 6, bh, COL_BLUE);
    }
    /* help line */
    gfx_fill(WX0 + 4, HELP_Y - 6, WX1 - WX0 - 7, 2, COL_WHITE);
    if (sel >= 0 && sel < n && opts[sel].help)
        gfx_text(WX0 + 12, HELP_Y, opts[sel].help, COL_WHITE, WX1 - WX0 - 24);
}
