/* Pictures for the game list: box art the user puts next to the game or in
 * D:\boxart (PNG, JPG, BMP), or the picture the emulator keeps of the game
 * (saves\<game>.shot, written when you quit). Scaled to fit a box. */
#include "picture.h"
#include "gamecfg.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#ifdef NXDK
#include <SDL.h>
#include <SDL_image.h>
#define BOXART_DIR "D:\\boxart"
#define SEP "\\"
#elif defined(HOST_PNG)
#include <png.h>
#define BOXART_DIR "boxart"
#define SEP "/"
#else
#define BOXART_DIR "boxart"
#define SEP "/"
#endif

/* Box filter (area average) when shrinking, nearest pixel when growing. */
static void scale_argb(const uint32_t *src, int sw, int sh, int spitch, uint32_t *dst, int dw, int dh)
{
    for (int y = 0; y < dh; y++) {
        int y0 = y * sh / dh, y1 = (y + 1) * sh / dh;
        if (y1 <= y0) y1 = y0 + 1;
        for (int x = 0; x < dw; x++) {
            int x0 = x * sw / dw, x1 = (x + 1) * sw / dw;
            if (x1 <= x0) x1 = x0 + 1;
            uint32_t r = 0, g = 0, b = 0, n = 0;
            for (int j = y0; j < y1; j++) {
                const uint32_t *p = src + j * spitch;
                for (int i = x0; i < x1; i++, n++) {
                    r += (p[i] >> 16) & 255;
                    g += (p[i] >> 8) & 255;
                    b += p[i] & 255;
                }
            }
            dst[y * dw + x] = 0xFF000000u | (r / n) << 16 | (g / n) << 8 | (b / n);
        }
    }
}

/* fits sw x sh into the box, keeping its shape */
static void fit(int sw, int sh, int box_w, int box_h, int *w, int *h)
{
    *w = box_w;
    *h = sh * box_w / sw;
    if (*h > box_h) { *h = box_h; *w = sw * box_h / sh; }
    if (*w < 1) *w = 1;
    if (*h < 1) *h = 1;
}

static bool finish(const uint32_t *argb, int sw, int sh, int pitch, picture_t *out, int box_w, int box_h)
{
    if (box_w > PIC_MAX_W) box_w = PIC_MAX_W;
    if (box_h > PIC_MAX_H) box_h = PIC_MAX_H;
    fit(sw, sh, box_w, box_h, &out->w, &out->h);
    scale_argb(argb, sw, sh, pitch, out->px, out->w, out->h);
    return true;
}

/* the emulator's own pictures: "AXT1", u16 w, h, then 6 more bytes, RGB565 */
static bool load_shot(const char *path, picture_t *out, int box_w, int box_h)
{
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    unsigned char hd[16];
    bool ok = fread(hd, 1, 16, f) == 16 && !memcmp(hd, "AXT1", 4);
    int w = hd[4] | hd[5] << 8, h = hd[6] | hd[7] << 8;
    ok = ok && w > 0 && w <= 640 && h > 0 && h <= 300;
    uint32_t *argb = ok ? malloc((size_t)w * h * 4) : NULL;
    uint16_t *line = ok ? malloc((size_t)w * 2) : NULL;
    for (int y = 0; ok && argb && line && y < h; y++) {
        if (fread(line, 2, w, f) != (size_t)w) { ok = false; break; }
        for (int x = 0; x < w; x++) {
            uint16_t p = line[x];
            uint32_t r = (p >> 11) & 31, g = (p >> 5) & 63, b = p & 31;
            argb[y * w + x] = 0xFF000000u | (r << 3 | r >> 2) << 16 | (g << 2 | g >> 4) << 8 | (b << 3 | b >> 2);
        }
    }
    fclose(f);
    if (ok && argb && line) finish(argb, w, h, w, out, box_w, box_h);
    free(argb);
    free(line);
    return ok && argb && line;
}

static bool exists(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (f) fclose(f);
    return f != NULL;
}

#ifdef NXDK
static bool load_image(const char *path, picture_t *out, int box_w, int box_h)
{
    SDL_Surface *s = IMG_Load(path);
    if (!s) return false;
    SDL_Surface *c = SDL_ConvertSurfaceFormat(s, SDL_PIXELFORMAT_ARGB8888, 0);
    SDL_FreeSurface(s);
    if (!c) return false;
    bool ok = c->w > 0 && c->h > 0 && finish((const uint32_t *)c->pixels, c->w, c->h, c->pitch / 4, out, box_w, box_h);
    SDL_FreeSurface(c);
    return ok;
}
#elif defined(HOST_PNG)
/* PC preview: PNG only */
static bool load_image(const char *path, picture_t *out, int box_w, int box_h)
{
    png_image img;
    memset(&img, 0, sizeof img);
    img.version = PNG_IMAGE_VERSION;
    if (!png_image_begin_read_from_file(&img, path)) return false;
    img.format = PNG_FORMAT_BGRA;           /* = ARGB in a little-endian uint32 */
    uint32_t *buf = malloc(PNG_IMAGE_SIZE(img));
    bool ok = buf && png_image_finish_read(&img, NULL, buf, 0, NULL);
    if (ok) finish(buf, img.width, img.height, img.width, out, box_w, box_h);
    free(buf);
    png_image_free(&img);
    return ok;
}
#else
static bool load_image(const char *path, picture_t *out, int box_w, int box_h)
{
    (void)path; (void)out; (void)box_w; (void)box_h;
    return false;
}
#endif

bool picture_find(const game_t *g, char *out, size_t n)
{
    static const char *const ext[] = {".png", ".jpg", ".jpeg", ".bmp"};
    char folder[MAX_PATH];
    str_copy(folder, sizeof folder, g->path);
    char *slash = strrchr(folder, '\\');
    if (!slash) slash = strrchr(folder, '/');
    if (slash) *slash = 0;
    else str_copy(folder, sizeof folder, ".");
    /* box art: <name>.png next to the game, then in D:\boxart */
    for (int where = 0; where < 2; where++)
        for (size_t e = 0; e < sizeof ext / sizeof ext[0]; e++) {
            snprintf(out, n, "%s" SEP "%s%s", where ? BOXART_DIR : folder, g->name, ext[e]);
            if (exists(out)) return true;
        }
    /* the last picture of the game */
    char base[MAX_PATH];
    gamecfg_state_base(g, base, sizeof base);
    snprintf(out, n, "%s.shot", base);
    return exists(out);
}

bool picture_load(const char *path, picture_t *out, int box_w, int box_h)
{
    out->w = out->h = 0;
    size_t len = strlen(path);
    if (len > 5 && !strcmp(path + len - 5, ".shot")) return load_shot(path, out, box_w, box_h);
    return load_image(path, out, box_w, box_h);
}
