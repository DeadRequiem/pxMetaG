// The life bar at the screen's top left, the bars drawn under it for others, and the description panel the item and
// weapon menus open with their life bar.
#include "sdk.h"
#include "actor.h"
#include "gcl.h"
#include "mem.h"
#include "menuman.h"
#include "menufont.h"
#include "menupanel.h"
#include "menulife.h"
#include "textfont.h"

extern int GM_GameStatus;               // gamed.c's
extern short gamed_o2;


// The life bar's look, teal to green; the O2 bar's, blues and a pixel thinner.
menu_bar menu_life_look = {"LIFE", {0x10, 0x8F, 0x7F}, {0x1F, 0xDF, 0x3F}, 0};
menu_bar menu_o2_look = {"O2", {0x1F, 0x3F, 0xC0}, {0x1F, 0x7F, 0xFF}, 1};

int menu_life_flash = 0;                // frames the label stays red after GM_GameStatus 0x2000000
RECT menu_desc_rect = {960, 256, 50, 80};

// Where the description panel goes: for the item menu, for the weapon menu.
DVECTOR menu_desc_places[2] = {{86, 72}, {44, 72}};

int menu_life_y;                        // the life bar's y, for the bars put under it
char menu_desc_font[48];                // the panel's text window (a font_text in the first 44 bytes)
SPRT menu_desc_sprt;                    // the panel's text on the screen

// Moves the life drawn toward the life: at once when it rises; when it falls, the part lost stays 10 frames,
// then shrinks 64 a frame. Returns 0 if they were equal.
int menu_life_ease(menu_life *bar)
{
    if (bar->shown == var_link[11]) {
        bar->delay = 10;
        return 0;
    }
    if (bar->shown > var_link[11]) {
        if (bar->delay == 0) {
            bar->shown -= 64;
        } else {
            bar->delay--;
        }
    }
    if (bar->shown < var_link[11]) {
        bar->shown = var_link[11];
    }
    return 1;
}

// A bar of max / 8 pixels with its label: filled to life in the look's colours, red from there to value. A look
// with its address's top bit cleared draws the label red.
void menu_bar_draw(menu_prims *prims, int x, int y, int value, int life, int max, menu_bar *look)
{
    unsigned long *ot;
    menu_text t;
    TILE *tile;
    POLY_G4 *g;
    DR_TPAGE *tp;
    int w;
    int h;
    int top;
    int lx;
    int lost;
    int tw;

    if (GM_GameStatus & 0x80020400) {
        return;
    }
    h = 5 - look->thin;
    ot = prims->ot;
    top = y + 1;
    w = max / 8;
    t.x = x + 4;
    lx = t.x;
    t.y = y + 4;
    t.flags = 0;
    if ((int)look >= 0) {
        t.color = 0x643030FF;
    } else {
        t.color = 0x64FFFFFF;
    }
    menu_draw_text(prims, &t, look->name);
    tw = t.x - lx + 2;
    menu_tile(prims, lx - 1, t.y - 1, tw, 7, 0)->code |= 2;
    if (max < value) {
        value = max;
    }
    if (life < value) {
        tile = (TILE *)prims->next;
        prims->next += sizeof(TILE);
        setlen(tile, 3);
        setcode(tile, 0x60);
        lost = (value - life) / 8;
        tile->x0 = x + life / 8;
        tile->y0 = top;
        tile->w = lost;
        tile->h = h;
        setRGB0(tile, 200, 0, 0);
        addPrim(ot, tile);
    }
    prims->next += sizeof(POLY_G4);
    g = (POLY_G4 *)(prims->next - sizeof(POLY_G4));
    g->x0 = x;
    g->y0 = top;
    g->x1 = x + (life + 7) / 8;
    g->y1 = top;
    g->x2 = x;
    g->y2 = top + h;
    g->x3 = x + (life + 7) / 8;
    g->y3 = top + h;
    g->r0 = look->left[0];
    g->g0 = look->left[1];
    g->b0 = look->left[2];
    g->r1 = look->left[0] + (look->right[0] - look->left[0]) * (g->x1 - g->x0) / 128;
    g->g1 = look->left[1] + (look->right[1] - look->left[1]) * (g->x1 - g->x0) / 128;
    g->b1 = look->left[2] + (look->right[2] - look->left[2]) * (g->x1 - g->x0) / 128;
    g->r2 = look->left[0] + (look->right[0] - look->left[0]) * (g->x2 - g->x0) / 128;
    g->g2 = look->left[1] + (look->right[1] - look->left[1]) * (g->x2 - g->x0) / 128;
    g->b2 = look->left[2] + (look->right[2] - look->left[2]) * (g->x2 - g->x0) / 128;
    g->r3 = look->left[0] + (look->right[0] - look->left[0]) * (g->x3 - g->x0) / 128;
    g->g3 = look->left[1] + (look->right[1] - look->left[1]) * (g->x3 - g->x0) / 128;
    g->b3 = look->left[2] + (look->right[2] - look->left[2]) * (g->x3 - g->x0) / 128;
    setlen(g, 8);
    setcode(g, 0x38);
    addPrim(ot, g);
    menu_tile(prims, x, top, w, h, 0x181800)->code |= 2;
    menu_tile(prims, x - 1, y, 1, h + 2, 0);
    menu_tile(prims, x, y, w, 1, 0);
    menu_tile(prims, x, y + h + 1, w, 1, 0);
    menu_tile(prims, x + w, y, 1, h + 2, 0);
    tp = (DR_TPAGE *)prims->next;
    prims->next += sizeof(DR_TPAGE);
    setlen(tp, 1);
    tp->code[0] = 0xE100061F;
    addPrim(prims->ot, tp);
}

// The life bar, and the O2 bar under it while it shows.
void menu_life_draw(menu_prims *prims, menu_life *bar)
{
    menu_bar *look;

    look = &menu_life_look;
    menu_life_y = bar->y;
    if (GM_GameStatus & 0x2000000) {
        menu_life_flash = 8;
        GM_GameStatus &= ~0x2000000;
    }
    if (menu_life_flash > 0) {
        menu_life_flash--;
        look = (menu_bar *)((unsigned long)look & 0x7FFFFFFF);
    }
    menu_bar_draw(prims, bar->x, bar->y, bar->shown, var_link[11], var_link[12], look);
    if (bar->o2) {
        menu_bar_draw(prims, bar->x, bar->y + 12, gamed_o2, gamed_o2, 1024, &menu_o2_look);
    }
}

// Another bar, at the left, dy under the life bar's top less 16; keeps the life bar shown.
void menu_bar_draw_below(menu_prims *prims, int dy, int value, int life, int max, menu_bar *look)
{
    GM_GameStatus |= 0x8000;
    menu_bar_draw(prims, 16, dy + menu_life_y - 16, value, life, max, look);
}

// The same at x.
void menu_bar_draw_below_at(menu_prims *prims, int x, int dy, int value, int life, int max, menu_bar *look)
{
    GM_GameStatus |= 0x8000;
    menu_bar_draw(prims, x, dy + menu_life_y - 16, value, life, max, look);
}

// The life bar at a place, nothing lost shown; keeps the life bar shown.
void menu_life_draw_at(menu_prims *prims, int x, int y)
{
    GM_GameStatus |= 0x8000;
    menu_bar_draw(prims, x, y, var_link[11], var_link[11], var_link[12], &menu_life_look);
}

// Lets the life bar slide out again.
void menu_life_release(void)
{
    GM_GameStatus &= ~0x8000;
}

// The life bar's routine (routine 0): slides in when the life changes, is at half or less, or GM_GameStatus 0x8000
// asks; slides out 150 frames after. Not drawn while a menu is open.
void menu_life_act(menu_work *work, unsigned long *ot)
{
    menu_life *bar;
    int changed;
    int open;

    changed = menu_life_ease(&work->life);
    bar = &work->life;
    open = work->open;
    if (gamed_o2 < 1024) {
        changed = 1;
        bar->o2 = 150;
    }
    if (open) {
        return;
    }
    if (GM_GameStatus & 0x10000) {
        bar->state = 3;
    }
    if (bar->state == 0 || bar->state == 3) {
        if (changed || (GM_GameStatus & 0x8000) || var_link[11] <= var_link[12] / 2) {
            if (bar->state == 0) {
                bar->y = -48;
            }
            bar->state = 1;
            menu_life_flash = 0;
        }
    }
    if (bar->state == 0) {
        return;
    }
    switch (bar->state) {
    case 1:
        bar->y += 8;
        if (bar->y >= 16) {
            bar->y = 16;
            bar->state = 2;
            bar->timer = 150;
        }
        break;
    case 3:
        bar->y -= 8;
        if (bar->y < -47) {
            bar->state = 0;
            bar->y = -48;
            if (GM_GameStatus & 0x10000) {
                GM_GameStatus = (GM_GameStatus & ~0x10000) | 0x20000;
            }
            if (gamed_o2 == 1024) {
                bar->o2 = 0;
            }
            return;
        }
        break;
    case 2:
        if (changed || var_link[11] <= var_link[12] / 2 || (GM_GameStatus & 0x8000)) {
            bar->timer = 150;
            if (bar->o2) {
                bar->o2--;
            }
        } else if (--bar->timer <= 0) {
            bar->state = 3;
        }
        break;
    case 4:
        bar->state = 0;
        bar->y = -48;
        break;
    }
    menu_life_draw(work->prims, bar);
}

void menu_life_init(menu_work *work)
{
    work->routines[0] = menu_life_act;
    work->active |= 1;
    work->life.shown = var_link[11];
    work->life.delay = 10;
    work->life.x = 16;
    work->life.y = -48;
    work->life.state = 0;
    work->life.o2 = 0;
    menu_life_y = -48;
}

void menu_life_die(menu_work *work)
{
    work->active &= ~1;
}

// Opens the description panel at a place (0 for the item menu, 1 for the weapon menu): a 200 by 80 4-bit image at
// VRAM (960, 256), its text drawn there. Returns 0 if there is no memory for the text.
int menu_desc_open(int n)
{
    void *buf;

    setlen(&menu_desc_sprt, 4);
    setcode(&menu_desc_sprt, 0x64);
    setRGB0(&menu_desc_sprt, 128, 128, 128);
    menu_desc_sprt.w = 200;
    menu_desc_sprt.u0 = 0;
    menu_desc_sprt.h = 80;
    menu_desc_sprt.v0 = menu_desc_rect.y;
    menu_desc_sprt.x0 = menu_desc_places[n].vx;
    menu_desc_sprt.y0 = menu_desc_places[n].vy;
    menu_desc_sprt.clut = getClut(960, 510);
    ClearImage(&menu_desc_rect, 0, 0, 0);
    font_open((font_text *)menu_desc_font, &menu_desc_rect, 960, 510);
    font_layout((font_text *)menu_desc_font, -1, -1, 0, 6, 2, 0);
    buf = mem_alloc_area2(font_buffer_size((font_text *)menu_desc_font));
    if (buf == 0) {
        return 0;
    }
    font_set_buffer((font_text *)menu_desc_font, buf);
    font_set_color((font_text *)menu_desc_font, 0, 0x6739, 0);
    font_upload_clut((font_text *)menu_desc_font);
    return 1;
}

// Puts a description's text in the panel.
void menu_desc_print(char *s)
{
    font_print((font_text *)menu_desc_font, s);
    font_upload((font_text *)menu_desc_font);
}

// The panel: its text, a heading at its top left over a dark band, and the life bar above it.
void menu_desc_draw(menu_work *work, unsigned long *ot, char *s)
{
    SPRT *sprt;
    POLY_F4 *band;
    TILE *ground;
    int x;
    int w;
    int left;
    int end;
    int head;
    int i;

    work->f2B |= 2;
    sprt = (SPRT *)work->prims->next;
    work->prims->next += sizeof(SPRT);
    *sprt = menu_desc_sprt;
    addPrim(ot, sprt);
    x = menu_desc_sprt.x0;
    left = x - 10;
    w = menu_desc_sprt.w + 10;
    end = menu_print(work, ot, x - 8, menu_desc_sprt.y0 - 7, s, 0);
    menu_life_draw_at(work->prims, left, 24);
    head = x - 12;
    for (i = 0; i < 2; i++) {
        band = (POLY_F4 *)work->prims->next;
        work->prims->next += sizeof(POLY_F4);
        *(unsigned long *)&band->r0 = 0;
        band->x0 = left;
        band->y0 = menu_desc_sprt.y0 - 9;
        band->x1 = left + (end - head);
        band->y1 = menu_desc_sprt.y0 - 9;
        band->x2 = left;
        band->y2 = menu_desc_sprt.y0;
        band->x3 = left + (end - head);
        band->y3 = menu_desc_sprt.y0;
        setlen(band, 5);
        band->x3 += 10;
        setcode(band, 0x2A);
        addPrim(ot, band);
        ground = (TILE *)work->prims->next;
        work->prims->next += sizeof(TILE);
        *(unsigned long *)&ground->r0 = 0;
        ground->x0 = left;
        ground->y0 = menu_desc_sprt.y0;
        ground->w = w;
        ground->h = menu_desc_sprt.h;
        setlen(ground, 3);
        setcode(ground, 0x62);
        addPrim(ot, ground);
    }
}

// Shuts the panel and frees its text's memory.
void menu_desc_close(void)
{
    menu_actor.f2B &= ~2;
    menu_life_release();
    mem_free_area2((char *)font_buffer((font_text *)menu_desc_font));
}
