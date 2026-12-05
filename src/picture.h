/* Pictures for the game list (box art or the game's last screen). */
#pragma once
#include "library.h"

#define PIC_MAX_W 200
#define PIC_MAX_H 180

typedef struct {
    int w, h;                          /* 0: none */
    uint32_t px[PIC_MAX_W * PIC_MAX_H];   /* ARGB */
} picture_t;

/* The picture for a game: <name>.png/.jpg/.jpeg/.bmp next to it or in
 * D:\boxart, else the emulator's last picture of it. False if none. */
bool picture_find(const game_t *g, char *path, size_t n);
/* Loads it scaled to fit box_w x box_h (at most PIC_MAX_W x PIC_MAX_H). */
bool picture_load(const char *path, picture_t *out, int box_w, int box_h);
