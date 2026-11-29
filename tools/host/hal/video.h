#pragma once
typedef struct { int width, height, bpp, refresh; } VIDEO_MODE;
#define REFRESH_DEFAULT 0
#define REFRESH_50HZ 50
#define VIDEO_STANDARD_MASK 0x0000FF00
#define VIDEO_50Hz 0x800000
static inline int XVideoSetMode(int w, int h, int b, int r) { (void)w; (void)h; (void)b; (void)r; return 1; }
static inline VIDEO_MODE XVideoGetMode(void) { VIDEO_MODE m = {640, 480, 32, 50}; return m; }
static inline unsigned XVideoGetEncoderSettings(void) { return 0x100; }
