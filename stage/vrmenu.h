// vrmenu.c: the VR menu code, its window and items; pausmenu.c and vrclear.c use it.
#ifndef VRMENU_H
#define VRMENU_H

#include "sdk.h"
#include "dg.h"

// A menu item (120 bytes).
typedef struct {
    RECT rect;                          // its picture's place
    short links[4];                     // the item up, left, down and right of it (pad bits 0x1000, 0x8000, 0x4000,
                                        // 0x2000), -1 none
    int texture;                        // its texture's code
    int proc;                           // run when chosen (vrmenu_item_run); more than 0: can be chosen
    RECT box;                           // the cursor's box on it
    short time;                         // frames into its opening or closing
    unsigned char state;                // 0 shown; 1, 2 opening; 3, 4 closing; 5 hidden (vrmenu_item_draw)
    dg_texture *tex;
    POLY_FT4 polys[2];                  // per buffer
} vrmenu_item;

void vrmenu_window_init(POLY_FT4 (*polys)[8], TILE *tiles, int clut);  // both buffers'
int vrmenu_load_image(void);            // the menu's image; returns its palette's place
void vrmenu_window_move(RECT *box, RECT *to, POLY_FT4 *polys, TILE *tile);
void vrmenu_item_run(vrmenu_item *item);
void vrmenu_item_draw(vrmenu_item *item);
int vrmenu_item_set(vrmenu_item *item, int proc, int state);

#endif
