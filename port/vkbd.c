/* On-screen Amiga keyboard, drawn into the overlay (osd_ovl_*): the main
 * keys on one page and the numeric keypad on another. Codes are the
 * Amiga's raw key codes. */
#include "vkbd.h"
#include "osd.h"
#include "screen.h"
#include <string.h>

#define RGB565(r, g, b) (uint16_t)((((r) >> 3) << 11) | (((g) >> 2) << 5) | ((b) >> 3))

typedef struct {
    const char *label;
    int code;            /* raw key code, or VK_PAGE */
    int w;               /* width in half units */
} key_t;

#define ROWS 6
#define MAXK 16

/* main page: an A500/A1200 keyboard, keypad on its own page (Pad) */
static const key_t page_main[ROWS][MAXK] = {
    {{"Esc", 0x45, 2}, {"F1", 0x50, 2}, {"F2", 0x51, 2}, {"F3", 0x52, 2}, {"F4", 0x53, 2}, {"F5", 0x54, 2},
     {"F6", 0x55, 2}, {"F7", 0x56, 2}, {"F8", 0x57, 2}, {"F9", 0x58, 2}, {"F10", 0x59, 2}, {"Del", 0x46, 2},
     {"Help", 0x5F, 3}, {0}},
    {{"`", 0x00, 2}, {"1", 0x01, 2}, {"2", 0x02, 2}, {"3", 0x03, 2}, {"4", 0x04, 2}, {"5", 0x05, 2},
     {"6", 0x06, 2}, {"7", 0x07, 2}, {"8", 0x08, 2}, {"9", 0x09, 2}, {"0", 0x0A, 2}, {"-", 0x0B, 2},
     {"=", 0x0C, 2}, {"\\", 0x0D, 2}, {"Bksp", 0x41, 3}, {0}},
    {{"Tab", 0x42, 3}, {"Q", 0x10, 2}, {"W", 0x11, 2}, {"E", 0x12, 2}, {"R", 0x13, 2}, {"T", 0x14, 2},
     {"Y", 0x15, 2}, {"U", 0x16, 2}, {"I", 0x17, 2}, {"O", 0x18, 2}, {"P", 0x19, 2}, {"[", 0x1A, 2},
     {"]", 0x1B, 2}, {"Return", 0x44, 4}, {0}},
    {{"Ctrl", 0x63, 2}, {"Caps", 0x62, 3}, {"A", 0x20, 2}, {"S", 0x21, 2}, {"D", 0x22, 2}, {"F", 0x23, 2},
     {"G", 0x24, 2}, {"H", 0x25, 2}, {"J", 0x26, 2}, {"K", 0x27, 2}, {"L", 0x28, 2}, {";", 0x29, 2},
     {"'", 0x2A, 2}, {"Return", 0x44, 4}, {0}},
    {{"Shift", 0x60, 4}, {"Z", 0x31, 2}, {"X", 0x32, 2}, {"C", 0x33, 2}, {"V", 0x34, 2}, {"B", 0x35, 2},
     {"N", 0x36, 2}, {"M", 0x37, 2}, {",", 0x38, 2}, {".", 0x39, 2}, {"/", 0x3A, 2}, {"Shift", 0x61, 4},
     {"^", 0x4C, 3}, {0}},
    {{"Alt", 0x64, 3}, {"Amiga", 0x66, 3}, {"Space", 0x40, 11}, {"Amiga", 0x67, 3}, {"Alt", 0x65, 3},
     {"Pad", VK_PAGE, 2}, {"<", 0x4F, 2}, {"v", 0x4D, 2}, {">", 0x4E, 2}, {0}},
};

/* keypad page, as on the Amiga's own keypad */
static const key_t page_pad[ROWS][MAXK] = {
    {{"Keyboard", VK_PAGE, 9}, {"Esc", 0x45, 3}, {"Help", 0x5F, 3}, {0}},
    {{"(", 0x5A, 3}, {")", 0x5B, 3}, {"/", 0x5C, 3}, {"*", 0x5D, 3}, {0}},
    {{"7", 0x3D, 3}, {"8", 0x3E, 3}, {"9", 0x3F, 3}, {"-", 0x4A, 3}, {0}},
    {{"4", 0x2D, 3}, {"5", 0x2E, 3}, {"6", 0x2F, 3}, {"+", 0x5E, 3}, {0}},
    {{"1", 0x1D, 3}, {"2", 0x1E, 3}, {"3", 0x1F, 3}, {"Enter", 0x43, 3}, {0}},
    {{"0", 0x0F, 6}, {".", 0x3C, 3}, {"Enter", 0x43, 3}, {0}},
};

#define UNIT 36             /* pixels per key (640-wide overlay) */
#define KEY_H 11            /* TV lines per key, plus one between rows */
#define PANEL_H (ROWS * (KEY_H + 1) + 7)

static int page, row = 2, col = 1, at_top;

static const key_t (*keys(void))[MAXK] { return page ? page_pad : page_main; }

static int count(int r)
{
    int n = 0;
    while (n < MAXK && keys()[r][n].label) n++;
    return n;
}

static int row_width(int r)
{
    int w = 0;
    for (int i = 0; i < count(r); i++) w += keys()[r][i].w;
    return w * UNIT / 2;
}

/* left edge and width of key i on row r */
static void key_box(int r, int i, int *x, int *w)
{
    int x0 = (640 - row_width(r)) / 2;
    for (int k = 0; k < i; k++) x0 += keys()[r][k].w * UNIT / 2;
    *x = x0;
    *w = keys()[r][i].w * UNIT / 2;
}

void vkbd_reset(void) { page = 0; row = 2; col = 1; }
void vkbd_flip_side(void) { at_top = !at_top; }

void vkbd_move(int dx, int dy)
{
    if (dx) {
        int n = count(row);
        col = (col + dx + n) % n;
    }
    if (dy) {
        int x, w;
        key_box(row, col, &x, &w);
        int mid = x + w / 2;
        row = (row + dy + ROWS) % ROWS;
        /* the key under the middle of the one we came from */
        int best = 0, best_d = 1 << 30;
        for (int i = 0; i < count(row); i++) {
            int kx, kw;
            key_box(row, i, &kx, &kw);
            int d = mid < kx ? kx - mid : mid >= kx + kw ? mid - (kx + kw) + 1 : 0;
            if (d < best_d) { best_d = d; best = i; }
        }
        col = best;
    }
}

int vkbd_key(void) { return keys()[row][col].code; }

void vkbd_page(void)
{
    page = !page;
    row = page ? 2 : 5;
    col = page ? 1 : 5;          /* land on 8 / on Pad, to go back and forth */
}

int vkbd_is_modifier(int code)
{
    return code >= 0x60 && code <= 0x67;   /* shifts, caps, ctrl, alts, amigas */
}

void vkbd_draw(const unsigned char *down, int pressing, int lines)
{
    const uint16_t C_KEY = RGB565(0x40, 0x40, 0x50), C_TEXT = RGB565(0xFF, 0xFF, 0xFF),
                   C_SEL = RGB565(0xFF, 0x88, 0x00), C_ON = RGB565(0x00, 0x55, 0xAA),
                   C_PRESS = RGB565(0xFF, 0xFF, 0xFF), C_EDGE = RGB565(0x10, 0x10, 0x18);
    int y0 = at_top ? 10 : lines - PANEL_H - 10;
    int widest = 0;
    for (int r = 0; r < ROWS; r++)
        if (row_width(r) > widest) widest = row_width(r);
    osd_ovl_fill((640 - widest) / 2 - 8, y0, widest + 16, PANEL_H, SCREEN_DIM);
    for (int r = 0; r < ROWS; r++) {
        int y = y0 + 4 + r * (KEY_H + 1);
        for (int i = 0; i < count(r); i++) {
            const key_t *k = &keys()[r][i];
            int x, w;
            key_box(r, i, &x, &w);
            int sel = r == row && i == col;
            int on = k->code != VK_PAGE && down[k->code & 0x7F];
            uint16_t bg = sel && pressing ? C_PRESS : sel ? C_SEL : on ? C_ON : C_KEY;
            uint16_t fg = sel ? C_EDGE : C_TEXT;
            osd_ovl_fill(x + 1, y, w - 2, KEY_H, C_EDGE);
            osd_ovl_fill(x + 2, y, w - 4, KEY_H - 1, bg);
            int tw = (int)strlen(k->label) * 8;
            osd_ovl_text(x + (w - tw) / 2, y + 2, k->label, fg);
        }
    }
}
