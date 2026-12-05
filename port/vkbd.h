/* On-screen Amiga keyboard (drawn with osd_ovl_*; input handled in glue). */
#pragma once
#ifdef __cplusplus
extern "C" {
#endif

#define VK_PAGE (-1)        /* the key that switches to the keypad and back */
#define VK_CAPS 0x62

void vkbd_reset(void);      /* main page, cursor on Q */
void vkbd_move(int dx, int dy);
int  vkbd_key(void);        /* the selected key: Amiga raw code or VK_PAGE */
void vkbd_page(void);       /* keyboard <-> keypad */
void vkbd_flip_side(void);  /* bottom <-> top of the screen */
int  vkbd_is_modifier(int code);   /* shift, caps lock, ctrl, alt, Amiga */
/* down[code]: keys to show as held; pressing: A is held on the cursor;
 * lines: the screen's TV lines (240 or 288) */
void vkbd_draw(const unsigned char *down, int pressing, int lines);

#ifdef __cplusplus
}
#endif
