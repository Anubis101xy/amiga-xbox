/* Puts an Amiga picture on the 640x480 screen (RGB565), shared by the Xbox
 * and PC test builds.
 *
 * The Xbox sends 480 lines as two interlaced fields of 240. If an Amiga line
 * landed on only one of them it would flicker and comb on the TV, so every
 * Amiga line is always doubled. A picture taller than the lines available is
 * first shrunk to fit, blending neighbouring lines, so it stays steady. */
#include "screen.h"
#include <string.h>

#define SW 640
#define SH 480

/* average of two pairs of RGB565 pixels packed in 32 bits (exact when the
 * two are the same, so flat colours don't get stripes) */
static inline uint32_t half(uint32_t a, uint32_t b)
{
    return (a & b) + (((a ^ b) & 0xF7DEF7DEu) >> 1);
}

/* n pixel pairs of a and b mixed: q quarters of b (0-4) */
static void mix(uint32_t *out, const uint32_t *a, const uint32_t *b, int n, int q)
{
    switch (q) {
    case 0: memcpy(out, a, n * 4); break;
    case 4: memcpy(out, b, n * 4); break;
    case 2: for (int i = 0; i < n; i++) out[i] = half(a[i], b[i]); break;
    case 1: for (int i = 0; i < n; i++) out[i] = half(a[i], half(a[i], b[i])); break;
    default: for (int i = 0; i < n; i++) out[i] = half(b[i], half(a[i], b[i])); break;
    }
}

static int screen_offset;

void screen_set_offset(int up) { screen_offset = up; }

void screen_render(uint8_t *dst, int dst_pitch, const uint16_t *pixels, int w, int h, int pitch, int lines)
{
    static uint32_t src_line[SW / 2], out_line[SW / 2];
    if (lines > SH / 2) lines = SH / 2;
    if (lines > h) lines = h;
    if (lines < 1) lines = 1;
    /* centred, moved up or down within the border by screen_offset */
    int top = (SH - 2 * lines) / 2 - 2 * screen_offset;
    if (top < 0) top = 0;
    if (top > SH - 2 * lines) top = SH - 2 * lines;
    int pairs = (w >= SW ? SW : w) / 2;          /* pixel pairs per source line */

    for (int y = 0; y < top; y++) memset(dst + y * dst_pitch, 0, SW * 2);
    for (int t = 0; t < lines; t++) {
        const uint32_t *a, *b;
        int q = 0;
        if (lines == h) {
            a = b = (const uint32_t *)((const uint8_t *)pixels + t * pitch);
        } else {
            /* middle of output line t, in quarter source lines */
            int pos = ((2 * t + 1) * h * 2) / lines - 2;
            if (pos < 0) pos = 0;
            int s = pos >> 2;
            q = pos & 3;
            if (s >= h - 1) { s = h - 1; q = 0; }
            a = (const uint32_t *)((const uint8_t *)pixels + s * pitch);
            b = (const uint32_t *)((const uint8_t *)pixels + (s + (q ? 1 : 0)) * pitch);
        }
        mix(src_line, a, b, pairs, q);
        const void *out = src_line;
        if (w < SW) {                                 /* lores: each pixel twice */
            const uint16_t *p = (const uint16_t *)src_line;
            for (int x = 0; x < SW / 2; x++) out_line[x] = p[x] | ((uint32_t)p[x] << 16);
            out = out_line;
        }
        memcpy(dst + (top + 2 * t) * dst_pitch, out, SW * 2);
        memcpy(dst + (top + 2 * t + 1) * dst_pitch, out, SW * 2);
    }
    for (int y = top + 2 * lines; y < SH; y++) memset(dst + y * dst_pitch, 0, SW * 2);
}
