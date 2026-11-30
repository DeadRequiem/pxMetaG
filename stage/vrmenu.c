// The VR menu code: a window (eight border pieces of the menu's image round a tile) whose box moves halfway to its
// target each frame, and the menu's items, each a picture opened and closed by its state, with a proc run when chosen.
#include "sdk.h"
#include "dg.h"
#include "chanl.h"
#include "gcl.h"
#include "menuman.h"
#include "menupanel.h"
#include "vrmenu.h"

extern int gv_buffer;
// In each stage's data:
extern RECT vrmenu_image_rect;          // where the menu's image goes; its palette on the line below

// The window's packets for both buffers: eight see-through border pieces and the tile.
// Not built: kept as assembly until it matches (open-items.md).
void vrmenu_window_init(POLY_FT4 (*polys)[8], TILE *tiles, int clut)
{
    POLY_FT4 *p;
    int i;
    int j;

    for (i = 0; i < 2; i++) {
        p = *polys;
        for (j = 0; j < 8; j++) {
            *(long *)&(*polys)[j].r0 = 0x80FFFFFF;  // white, one word over r0 to code (little-endian)
            setlen(p, 9);
            p->code = 0x2E;
            p->tpage = 63;
            p->clut = clut;
            p++;
        }
        tiles->r0 = 82;
        tiles->g0 = 164;
        tiles->b0 = 114;
        setlen(tiles, 3);
        tiles->code = 0x60;
        tiles++;
        polys++;
    }
}

// Loads the menu's image (resources 43 and 42) and returns its palette's place.
int vrmenu_load_image(void)
{
    menu_image image;
    RECT rect;

    menu_image_from_res(&image, 43, 42);
    LoadImage(&vrmenu_image_rect, (unsigned long *)image.pixels);
    rect = vrmenu_image_rect;
    rect.y += vrmenu_image_rect.h;
    rect.w = 16;
    rect.h = 1;
    LoadImage(&rect, (unsigned long *)image.palette);
    return getClut(rect.x, rect.y);
}

// The window at x, y, w, h: the tile, and the border pieces round it 3 in (corners of 9 by 9).
// Not built: kept as assembly until it matches (open-items.md).
void vrmenu_window_place(POLY_FT4 *polys, TILE *tile, int x, int y, int w, int h)
{
    int i;
    int s;
    int x0;
    int y0;
    int x1;
    int y1;
    unsigned char u;
    unsigned char v;
    int cx;
    int cy;

    tile->x0 = x;
    x += 3;
    tile->y0 = y;
    y += 3;
    tile->w = w;
    w -= 7;
    tile->h = h;
    h -= 7;
    addPrim(chanl_channels[2].ot[gv_buffer], tile);
    if (w < 0) {
        return;
    }
    x0 = x;
    x1 = x0 + w;
    y0 = y;
    y1 = y0 + h;
    s = 9;
    for (i = 0; i < 8; i++) {
        if (i < 4) {
            u = i % 2 * 10 + 192;
            v = i / 2 * 10 + 176;
            polys[i].u0 = u;
            polys[i].v0 = v;
            polys[i].u1 = u + 9;
            polys[i].v1 = v;
            polys[i].u2 = u;
            polys[i].v2 = v + 9;
            polys[i].u3 = u + 9;
            polys[i].v3 = v + 9;
        }
        addPrim(chanl_channels[2].ot[gv_buffer], &polys[i]);
    }
    polys[0].x0 = polys[2].x0 = x0 - s;
    polys[1].x0 = polys[3].x0 = x1;
    polys[0].y0 = polys[1].y0 = y0 - s;
    polys[2].y0 = polys[3].y0 = y1;
    for (i = 0; i < 4; i++) {
        cx = polys[i].x0;
        cy = polys[i].y0;
        polys[i].x1 = cx + s;
        polys[i].y1 = cy;
        polys[i].x2 = cx;
        polys[i].y2 = cy + s;
        polys[i].x3 = cx + s;
        polys[i].y3 = cy + s;
    }
    polys[4].u0 = 201;
    polys[4].v0 = 176;
    polys[4].u1 = 202;
    polys[4].v1 = 176;
    polys[4].u2 = 201;
    polys[4].v2 = 185;
    polys[4].u3 = 202;
    polys[4].v3 = 185;
    polys[4].x0 = x0;
    polys[4].y0 = y0 - s;
    polys[4].x1 = x0 + w;
    polys[4].y1 = y0 - s;
    polys[4].x2 = x0;
    polys[4].y2 = y0 - s + 9;
    polys[4].x3 = x0 + w;
    polys[4].y3 = y0 - s + 9;
    polys[5].u0 = 201;
    polys[5].v0 = 186;
    polys[5].u1 = 202;
    polys[5].v1 = 186;
    polys[5].u2 = 201;
    polys[5].v2 = 195;
    polys[5].u3 = 202;
    polys[5].v3 = 195;
    polys[5].x0 = x0;
    polys[5].y0 = y1;
    polys[5].x1 = x0 + w;
    polys[5].y1 = y1;
    polys[5].x2 = x0;
    polys[5].y2 = y1 + 9;
    polys[5].x3 = x0 + w;
    polys[5].y3 = y1 + 9;
    polys[6].u0 = 192;
    polys[6].v0 = 185;
    polys[6].u1 = 201;
    polys[6].v1 = 185;
    polys[6].u2 = 192;
    polys[6].v2 = 186;
    polys[6].u3 = 201;
    polys[6].v3 = 186;
    polys[6].x0 = x0 - s;
    polys[6].y0 = y0;
    polys[6].x1 = x0 - s + 9;
    polys[6].y1 = y0;
    polys[6].x2 = x0 - s;
    polys[6].y2 = y0 + h;
    polys[6].x3 = x0 - s + 9;
    polys[6].y3 = y0 + h;
    polys[7].u0 = 202;
    polys[7].v0 = 185;
    polys[7].u1 = 211;
    polys[7].v1 = 185;
    polys[7].u2 = 202;
    polys[7].v2 = 186;
    polys[7].u3 = 211;
    polys[7].v3 = 186;
    polys[7].x0 = x1;
    polys[7].y0 = y0;
    polys[7].x1 = x1 + 9;
    polys[7].y1 = y0;
    polys[7].x2 = x1;
    polys[7].y2 = y0 + h;
    polys[7].x3 = x1 + 9;
    polys[7].y3 = y0 + h;
}

// Each of out's fields halfway from a's to b's, and on to b's when one short.
void vrmenu_halfway(RECT *out, RECT *a, RECT *b)
{
    int v;

    v = (a->x + b->x) / 2;
    if (a->x == b->x - 1) {
        v++;
    }
    out->x = v;
    v = (a->y + b->y) / 2;
    if (a->y == b->y - 1) {
        v++;
    }
    out->y = v;
    v = (a->w + b->w) / 2;
    if (a->w == b->w - 1) {
        v++;
    }
    out->w = v;
    v = (a->h + b->h) / 2;
    if (a->h == b->h - 1) {
        v++;
    }
    out->h = v;
}

// The window's box moved halfway to its target, and the window placed there.
void vrmenu_window_move(RECT *box, RECT *to, POLY_FT4 *polys, TILE *tile)
{
    vrmenu_halfway(box, box, to);
    vrmenu_window_place(polys, tile, box->x, box->y, box->w, box->h);
}

// The item's picture in this frame's packet at r.
void vrmenu_item_place(vrmenu_item *item, RECT *r)
{
    (item->polys + gv_buffer)->x0 = r->x;
    (item->polys + gv_buffer)->y0 = r->y;
    (item->polys + gv_buffer)->x1 = r->x + r->w - 1;
    (item->polys + gv_buffer)->y1 = r->y;
    (item->polys + gv_buffer)->x2 = r->x;
    (item->polys + gv_buffer)->y2 = r->y + r->h - 1;
    (item->polys + gv_buffer)->x3 = r->x + r->w - 1;
    (item->polys + gv_buffer)->y3 = r->y + r->h - 1;
}

// The item's proc, if any (when chosen).
void vrmenu_item_run(vrmenu_item *item)
{
    if (item->proc) {
        GCL_ExecProc(item->proc, 0);
    }
}

// The item drawn by its state: 0 shown; 1 a line growing across, then 2 opening from it, then 0; 3 closing to a line,
// then 4 the line shrinking, then 5, hidden (5 frames each).
void vrmenu_item_draw(vrmenu_item *item)
{
    RECT r;

    switch (item->state) {
    case 0:
        vrmenu_item_place(item, &item->rect);
        addPrim(chanl_channels[2].ot[gv_buffer], &item->polys[gv_buffer]);
        return;
    case 1:
        r.w = item->rect.w * item->time / 5;
        r.h = 1;
        r.x = item->rect.x + (item->rect.w - r.w) / 2;
        r.y = item->rect.y + item->rect.h / 2;
        if (++item->time == 5) {
            item->state = 2;
            item->time = 0;
        }
        break;
    case 2:
        r.w = item->rect.w;
        r.h = item->rect.h * item->time / 4;
        r.x = item->rect.x;
        r.y = item->rect.y + (item->rect.h - r.h) / 2;
        if (++item->time == 5) {
            item->state = 0;
            item->time = 0;
        }
        break;
    case 3:
        r.w = item->rect.w;
        r.h = item->rect.h * (4 - item->time) / 4;
        r.x = item->rect.x;
        r.y = item->rect.y + (item->rect.h - r.h) / 2;
        if (++item->time == 5) {
            item->state = 4;
            item->time = 0;
        }
        break;
    case 4:
        r.w = item->rect.w * (4 - item->time) / 4;
        r.h = 1;
        r.x = item->rect.x + (item->rect.w - r.w) / 2;
        r.y = item->rect.y + item->rect.h / 2;
        if (++item->time == 5) {
            item->state = 5;
        }
        break;
    case 5:
        return;
    }
    vrmenu_item_place(item, &r);
    addPrim(chanl_channels[2].ot[gv_buffer], &item->polys[gv_buffer]);
}

// The item's packets from its texture, its state set; its proc set to proc when it has one and proc is not 0.
// 1 if it has a proc (can be chosen).
// Not built: kept as assembly until it matches (open-items.md).
int vrmenu_item_set(vrmenu_item *item, int proc, int state)
{
    int x0;
    int y0;
    int x1;
    int y1;

    item->state = state;
    item->time = 0;
    item->tex = text_get(item->texture);
    setPolyFT4(&item->polys[0]);
    setPolyFT4(&item->polys[1]);
    setRGB0(&item->polys[0], 74, 118, 100);
    setRGB0(&item->polys[1], 74, 118, 100);
    x0 = item->tex->u;
    x1 = x0 + item->tex->w;
    y0 = item->tex->v;
    y1 = y0 + item->tex->h;
    item->polys[0].u0 = x0;
    item->polys[0].v0 = y0;
    item->polys[0].u1 = x1;
    item->polys[0].v1 = y0;
    item->polys[0].u2 = x0;
    item->polys[0].v2 = y1;
    item->polys[0].u3 = x1;
    item->polys[0].v3 = y1;
    item->polys[0].tpage = item->tex->tpage;
    item->polys[0].clut = item->tex->clut;
    x0 = item->tex->u;
    x1 = x0 + item->tex->w;
    y0 = item->tex->v;
    y1 = y0 + item->tex->h;
    item->polys[1].u0 = x0;
    item->polys[1].v0 = y0;
    item->polys[1].u1 = x1;
    item->polys[1].v1 = y0;
    item->polys[1].u2 = x0;
    item->polys[1].v2 = y1;
    item->polys[1].u3 = x1;
    item->polys[1].v3 = y1;
    item->polys[1].tpage = item->tex->tpage;
    item->polys[1].clut = item->tex->clut;
    setSemiTrans(&item->polys[0], 1);
    setSemiTrans(&item->polys[1], 1);
    if (item->proc > 0 && proc != 0) {
        item->proc = proc;
    }
    return item->proc > 0;
}
