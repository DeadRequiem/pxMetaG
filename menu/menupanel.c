// The menus' shared parts: VRAM slots for the items' and weapons' pictures, the turning lists the item and
// weapon menus open, the two menus' styles and the unfolding of an open list, the frame of a cell, and the
// table of the menus' resources.
#include "sdk.h"
#include "cache.h"
#include "camera.h"
#include "mem.h"
#include "pad.h"
#include "sound.h"
#include "menuman.h"
#include "menupanel.h"

extern int GM_GameStatus;               // gamed.c's

// A place in VRAM for a picture: its texture coordinates and CLUT as a sprite takes them, the picture in it,
// and where its pixels and palette go.
typedef struct {
    unsigned char u, v;
    unsigned short clut;
    menu_image *image;
    RECT rect;
    RECT clut_rect;
} menu_slot;

// The item menu's style (its cell at the bottom left, opened by pad bit 1, its list to the right and upwards)
// and the weapon menu's (at the bottom right, pad bit 2, upwards and to the left).
menu_style menu_styles[2] = {
    {16, 184, 1, 0x6000, 0x9000, menu_place_right, menu_place_up, 0},
    {256, 184, 2, 0x3000, 0xC000, menu_place_up, menu_place_left, 0},
};

menu_style *menu_open_style = 0;        // the style of the menu held open, or 0

int menu_slots_used;                    // a bit for each of menu_slots holding a picture
int menu_slots_drawn;                   // a bit for each slot drawn since menu_slots_unmark
int menu_unfold;                        // how far the open list is unfolded, 0 to 256
unsigned char **menu_res;               // the menus' resources (menu_res_load)
menu_slot menu_slots[9];                // shared: a picture keeps its slot while drawn each frame
menu_slot menu_fixed_slots[4];

// The slots: nine 64 by 24 places at (976, 384) on, CLUTs 4 to 12 (rows 480 on, x 960 and 976); four fixed
// ones at (960, 384) on, CLUTs 0 to 3.
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
void menu_slots_init(menu_work *work)
{
    menu_slot *slot;
    int i;
    int j;
    int k;
    int n;
    int u;
    int v;

    slot = menu_slots;
    k = 0;
    for (i = 0, v = 384; i < 3; i++, v += 24) {
        for (j = 0, u = 64; j < 3; j++, u += 64) {
            slot->u = u;
            slot->v = v;
            n = k + 4;
            slot->clut = getClut(n / 8 * 16 + 960, n % 8 + 480);
            slot->rect.x = k % 3 * 16 + 976;
            slot->rect.y = k / 3 * 24 + 384;
            slot->rect.w = 16;
            slot->rect.h = 24;
            slot->clut_rect.x = n / 8 * 16 + 960;
            slot->clut_rect.y = n % 8 + 480;
            slot->clut_rect.w = 16;
            slot->clut_rect.h = 1;
            slot->image = 0;
            slot++;
            k++;
        }
    }
    menu_slots_used = 0;
    menu_slots_drawn = 0;
    slot = menu_fixed_slots;
    for (i = 0, v = 384; i < 4; i++, v += 24) {
        slot->u = 0;
        slot->v = v;
        slot->clut = getClut(i / 8 * 16 + 960, i % 8 + 480);
        slot->rect.x = 960;
        slot->rect.y = i * 24 + 384;
        slot->rect.w = 16;
        slot->rect.h = 24;
        slot->clut_rect.x = i / 8 * 16 + 960;
        slot->clut_rect.y = i % 8 + 480;
        slot->clut_rect.w = 16;
        slot->clut_rect.h = 1;
        slot->image = 0;
        slot++;
    }
}

// Forgets the slots of n pictures, and frees every slot.
void menu_images_reset(menu_image *images, int n)
{
    int unused[1];
    int i;

    for (i = 0; i < n; i++) {
        images->slot = -1;
        images->uv_clut = 0;
        images++;
    }
    menu_slots_used = 0;
    menu_slots_drawn = 0;
}

void menu_slots_unmark(void)
{
    menu_slots_drawn = 0;
}

// Frees the slots whose pictures were not drawn since menu_slots_unmark.
void menu_slots_sweep(void)
{
    menu_slot *slot;
    int bit;
    int i;
    int unused;

    bit = 1;
    unused = menu_slots_used & ~menu_slots_drawn;
    for (i = 0; i < 9; i++) {
        slot = &menu_slots[i];
        if (unused & bit) {
            slot->image->uv_clut = 0;
            slot->image->slot = -1;
            slot->image = 0;
            menu_slots_used &= ~bit;
        }
        bit <<= 1;
    }
}

// Puts a picture in a free slot unless it has one (its pixels and palette to VRAM), and marks it drawn.
void menu_image_load(menu_image *image)
{
    menu_slot *slot;
    int bit;
    int i;
    int used;

    if (image->uv_clut == 0) {
        bit = 1;
        used = menu_slots_used;
        for (i = 0; i < 9; i++) {
            if (!(used & bit)) {
                slot = &menu_slots[i];
                slot->image = image;
                image->slot = i;
                image->uv_clut = *(unsigned long *)slot;
                menu_slots_used |= bit;
                slot->rect.w = image->w / 4;
                slot->rect.h = image->h;
                LoadImage(&slot->rect, (unsigned long *)image->pixels);
                LoadImage(&slot->clut_rect, (unsigned long *)image->palette);
                break;
            }
            bit <<= 1;
        }
    }
    if (image->slot >= 0) {
        menu_slots_drawn |= 1 << image->slot;
    }
}

// Puts a picture in fixed slot n.
void menu_image_load_fixed(menu_image *image, int n)
{
    menu_slot *slot;

    image->slot = 31 - n;
    slot = &menu_fixed_slots[n];
    image->uv_clut = *(unsigned long *)slot;
    slot->rect.w = image->w / 4;
    slot->rect.h = image->h;
    LoadImage(&slot->rect, (unsigned long *)image->pixels);
    LoadImage(&slot->clut_rect, (unsigned long *)image->palette);
}

// A picture from a 4-bit TIM with a 16-colour CLUT; its first colour made transparent.
void menu_image_from_tim(menu_image *image, unsigned short *tim)
{
    tim[10] = 0;
    image->dx = tim[28];
    image->dy = tim[29];
    image->w = tim[30] * 4;
    image->h = tim[31];
    image->palette = (unsigned char *)(tim + 10);
    image->pixels = (unsigned char *)(tim + 10 + *(unsigned long *)(tim + 4) / 2);
}

// Fills a sprite's place, texture and size from a picture drawn at (x, y).
void menu_image_sprite(SPRT *s, menu_image *image, int x, int y)
{
    s->x0 = (signed char)image->dx + x;
    s->y0 = (signed char)image->dy + y;
    *(unsigned long *)&s->u0 = image->uv_clut;
    s->w = image->w;
    s->h = image->h;
}

menu_list *menu_list_new(int n)
{
    menu_list *list;
    int size;

    size = n * sizeof(menu_entry) + sizeof(menu_list);
    list = mem_alloc_area2(size);
    if (list) {
        mem_clear((char *)list, size);
        list->count = n;
        list->turn_frames = 0;
    }
    return list;
}

void menu_list_free(menu_list *list)
{
    if (list) {
        mem_free_area2((char *)list);
    }
}

void menu_entry_set(menu_entry *e, int id, int count)
{
    e->id = id;
    e->count = count;
    e->cell = 0;
}

// A menu's cell takes an entry of its list.
void menu_entry_copy(menu_entry *to, menu_entry *from)
{
    to->id = from->id;
    to->count = from->count;
    to->cell = 1;
    to->pos = 0;
}

// Places the entries round the one under the cursor: half after it, the rest before, 256 apart.
void menu_list_layout(menu_list *list)
{
    int unused[1];
    menu_entry *e;
    int count;
    int half;
    int i;
    int k;
    menu_entry *e2;

    count = list->count;
    half = count / 2;
    list->entries[list->cur].pos = 0;
    list->max = half * 256 + 128;
    for (i = 1; i <= half; i++) {
        k = list->cur + i;
        if (k >= list->count) {
            k -= list->count;
        }
        e = &list->entries[k];
        e->pos = i * 256;
    }
    half = count - (half + 1);
    list->min = -(half * 256 + 128);
    for (i = -1; i >= -half; i--) {
        k = list->cur + i;
        if (k < 0) {
            k += list->count;
        }
        e2 = &list->entries[k];
        e2->pos = i * 256;
    }
}

// Puts the cursor on the entry of an id; if there is none, "PANEL MAKE Error" and the first.
int menu_list_start(menu_list *list, int id)
{
    int i;

    list->cur = -1;
    for (i = list->count - 1; i >= 0; i--) {
        if (list->entries[i].id == id) {
            list->cur = i;
        }
    }
    if (list->cur < 0) {
        printf("PANEL MAKE Error\n");
        list->cur = 0;
    }
    list->repeat = -1;
    menu_list_layout(list);
    return 1;
}

// Moves each entry's place on by step, wrapping past max round to min.
void menu_list_turn_up(menu_list *list, int step)
{
    menu_entry *e;
    int i;
    int max;
    int pos;

    max = list->max;
    e = list->entries;
    for (i = list->count; i > 0; i--) {
        e->pos += step;
        pos = e->pos;
        if (pos >= max) {
            e->pos = list->min + (pos - max);
        }
        e++;
    }
}

// The same the other way: past min round to max.
void menu_list_turn_down(menu_list *list, int step)
{
    menu_entry *e;
    int i;
    int min;
    int pos;

    min = list->min;
    e = list->entries;
    for (i = list->count; i > 0; i--) {
        e->pos += step;
        pos = e->pos;
        if (pos <= min) {
            e->pos = list->max + (pos - min);
        }
        e++;
    }
}

// The cursor one entry back (dir above 0) or on.
void menu_list_step(menu_list *list, int dir)
{
    int n;

    n = list->count + (dir > 0 ? -1 : 1);
    list->cur = (list->cur + n) % list->count;
}

// Starts the list turning one place over a number of frames, and moves the cursor; sound 23.
void menu_list_move(menu_list *list, int dir, int frames)
{
    list->turn_frames = frames;
    list->turn_step = (dir << 8) / frames;
    if (dir > 0) {
        list->turn = menu_list_turn_up;
    } else {
        list->turn = menu_list_turn_down;
    }
    menu_list_step(list, dir);
    sound_play_with(0, 63, 23);
}

// One frame of turning; at its end the places are set again. Returns 1 while turning.
int menu_list_turning(menu_list *list)
{
    if (list->turn_frames > 0) {
        if (--list->turn_frames != 0) {
            list->turn(list, list->turn_step);
            return 1;
        }
        menu_list_layout(list);
    }
    return 0;
}

void menu_unfold_reset(void)
{
    menu_unfold = 0;
}

int menu_unfold_get(void)
{
    return menu_unfold;
}

// Unfolds an open list by 64 a frame; 1 once it is full.
int menu_unfold_open(void)
{
    menu_unfold += 64;
    if (menu_unfold >= 256) {
        menu_unfold = 256;
        return 1;
    }
    return 0;
}

// Folds it by 64 a frame; 1 once it is shut.
int menu_unfold_close(void)
{
    menu_unfold -= 64;
    if (menu_unfold <= 0) {
        menu_unfold = 0;
        return 1;
    }
    return 0;
}

// An entry's place: above the cell, 40 pixels a step when unfolded.
void menu_place_up(menu_style *style, int pos, int *px, int *py)
{
    int x;
    int y;
    int step;

    x = style->x;
    y = style->y;
    if (pos == 0) {
        *px = x;
        *py = y;
    } else {
        *px = x;
        step = menu_unfold * 40;
        *py = y - pos * step / 65536;
    }
}

// To the left of the cell, 56 pixels a step.
void menu_place_left(menu_style *style, int pos, int *px, int *py)
{
    int x;
    int y;
    int step;

    x = style->x;
    y = style->y;
    if (pos == 0) {
        *px = x;
        *py = y;
    } else {
        step = menu_unfold * 56;
        *px = x - pos * step / 65536;
        *py = y;
    }
}

// To the right of the cell, 56 pixels a step.
void menu_place_right(menu_style *style, int pos, int *px, int *py)
{
    int x;
    int y;
    int step;

    x = style->x;
    y = style->y;
    if (pos == 0) {
        *px = x;
        *py = y;
    } else {
        step = menu_unfold * 56;
        *px = x + pos * step / 65536;
        *py = y;
    }
}

// Gives a menu style n and the style its draw routine.
void menu_panel_style(menu_panel *panel, int n, menu_draw_fn draw)
{
    panel->style = &menu_styles[n];
    panel->style->draw = draw;
}

// Turns the open list by the directions: one place when pressed, then each 4 frames while held after 10.
void menu_panel_cursor(menu_panel *panel, pad_state *pad)
{
    menu_list *list;
    menu_style *style;
    int turning;
    int dir;
    int held;

    list = panel->list;
    style = panel->style;
    turning = menu_list_turning(list);
    if (pad->press & (style->next | style->prev)) {
        dir = (pad->press & style->next) ? 1 : -1;
        if (!turning) {
            menu_list_move(list, dir, 6);
            list->repeat = 10;
        } else if (list->repeat > 0) {
            list->repeat = 0;
        }
    }
    if (list->repeat >= 0) {
        if (pad->status & (style->next | style->prev)) {
            held = (pad->status & style->next) ? 1 : -1;
            if (!turning && --list->repeat < 0) {
                menu_list_move(list, held, 4);
                list->repeat = 0;
            }
        } else {
            list->repeat = 10;
        }
    }
}

// Draws the open list: the entry under the cursor, then the ones after it and before it out to their limits.
// Slots of pictures not drawn are freed.
void menu_panel_draw_list(menu_work *work, unsigned long *ot, menu_panel *panel)
{
    menu_list *list;
    menu_style *style;
    menu_entry *cur;
    menu_entry *e;
    int n;
    int i;
    int k;
    int limit;
    int x0, y0;
    int x1, y1;
    int x2, y2;

    menu_slots_unmark();
    list = panel->list;
    style = panel->style;
    cur = &list->entries[list->cur];
    n = list->count;
    if (cur->pos >= 0) {
        style->place_next(style, cur->pos, &x0, &y0);
    } else {
        style->place_prev(style, -cur->pos, &x0, &y0);
    }
    style->draw(work, ot, x0, y0, cur);
    limit = list->max;
    n--;
    if (limit > 1024) {
        limit = 1152;
    }
    for (i = 1; n > 0; i++, n--) {
        k = list->cur + i;
        if (k >= list->count) {
            k -= list->count;
        }
        e = &list->entries[k];
        if (e->pos < 0 || e->pos > limit) {
            break;
        }
        style->place_next(style, e->pos, &x1, &y1);
        style->draw(work, ot, x1, y1, e);
    }
    limit = list->min;
    if (-limit > 1024) {
        limit = -1152;
    }
    for (i = -1; n > 0; i--, n--) {
        k = list->cur + i;
        if (k < 0) {
            k += list->count;
        }
        e = &list->entries[k];
        if (e->pos > 0 || e->pos < limit) {
            break;
        }
        style->place_prev(style, -e->pos, &x2, &y2);
        style->draw(work, ot, x2, y2, e);
    }
    menu_slots_sweep();
}

// Draws the menu's cell, unless GM_GameStatus has 0x20 without 0x1000.
void menu_panel_draw(menu_work *work, unsigned long *ot, menu_panel *panel)
{
    if ((GM_GameStatus & 0x1020) != 0x20) {
        panel->style->draw(work, ot, panel->style->x, panel->style->y, &panel->cur);
    }
}

void menu_panel_draw_at(menu_work *work, unsigned long *ot, menu_panel *panel, int dx, int dy)
{
    panel->style->draw(work, ot, panel->style->x + dx, panel->style->y + dy, &panel->cur);
}

// 1 while the menu's button is held and the menus may open (the camera's flags, GM_GameStatus).
int menu_panel_held(menu_panel *panel, pad_state *pad)
{
    if (camera_cam.flags & 0x101) {
        return 0;
    }
    if ((GM_GameStatus & 0x1020) == 0x20) {
        return 0;
    }
    if (pad->status & panel->style->open) {
        menu_open_style = panel->style;
        return 1;
    }
    return 0;
}

// 1 once the menu's button is let go.
int menu_panel_released(menu_panel *panel, pad_state *pad)
{
    if (!(pad->status & panel->style->open)) {
        menu_open_style = 0;
        return 1;
    }
    return 0;
}

// A rectangle of one colour, added to the menus' ordering table.
TILE *menu_tile(menu_prims *prims, int x, int y, int w, int h, unsigned long color)
{
    TILE *t;

    t = (TILE *)prims->next;
    prims->next += sizeof(TILE);
    setlen(t, 3);
    t->x0 = x;
    t->y0 = y;
    t->w = w;
    *(unsigned long *)&t->r0 = color;
    t->h = h;
    setcode(t, 0x60);
    addPrim(prims->ot, t);
    return t;
}

// A cell's frame: black edges and a half-transparent ground, blue if lit.
void menu_cell_frame(menu_prims *prims, int x, int y, int lit)
{
    TILE *t;
    DR_TPAGE *tp;
    unsigned long color;

    menu_tile(prims, x, y, 47, 1, 0);
    menu_tile(prims, x - 4, y, 14, 20, 0);
    menu_tile(prims, x + 45, y + 1, 2, 19, 0);
    menu_tile(prims, x - 4, y + 20, 51, 9, 0);
    color = lit ? 0x800000 : 0;
    t = menu_tile(prims, x + 10, y + 1, 35, 19, color);
    t->code |= 2;
    tp = (DR_TPAGE *)prims->next;
    prims->next += sizeof(DR_TPAGE);
    tp->code[0] = 0xE100041F;
    setlen(tp, 1);
    addPrim(prims->ot, tp);
}

// Loads the menus' resource file of a name (kind 'r'): a count in its first two bytes, then offsets made into
// addresses.
unsigned char **menu_res_load(char *name)
{
    unsigned char *p;
    unsigned char **t;
    int i;
    int n;

    p = GV_GetCache(cache_name_id(name, 'r'));
    if (p == 0) {
        return 0;
    }
    n = p[0] + p[1];
    menu_res = (unsigned char **)(p + 4);
    t = menu_res;
    p += n * 4 + 4;
    for (i = 0; i < n; i++) {
        *t = p + (int)*t;
        t++;
    }
    return menu_res;
}

unsigned char *menu_res_palette(int n)
{
    return menu_res[n];
}

unsigned char *menu_res_image(int n)
{
    return menu_res[n];
}

// A picture from resource n (x and y less 2, width in halfwords, height, pixels) with palette resource pal.
void menu_image_from_res(menu_image *image, int n, int pal)
{
    unsigned char *c;
    unsigned char *p;

    c = menu_res_palette(pal);
    p = menu_res_image(n);
    image->dx = p[0] - 2;
    image->dy = p[1] - 2;
    image->w = p[2] * 4;
    image->h = p[3];
    image->pixels = p + 4;
    image->palette = c + 4;
}
