// VR pause menu: start on pad 2 opens it (pausing level 4's actors) over a darkened screen with the VR menu's items;
// choosing one closes it over 30 frames (15 for the second), then runs it. Start again closes it.
#include "sdk.h"
#include "actor.h"
#include "pad.h"
#include "gcl.h"
#include "sound.h"
#include "chanl.h"
#include "menuman.h"
#include "vrmenu.h"

typedef struct {
    actor head;
    short timer;                        // frames to the choice running, while closing
    short choice;
    short cursor;
    short unknown_26;
    int name;
    short repeat;                       // frames to the next step while a direction is held
    short unknown_2E;
    int status;                         // GM_GameStatus when it opened
    int dir;                            // the directions held the frame before
    RECT box;
    POLY_FT4 menu_frame[2][8];          // the menu window's border, per buffer
    TILE menu_back[2];                  // and its tile
    short open;
    short unknown_2E2;
    TILE tiles[2];                      // the screen darkened behind it
    DR_TPAGE modes[2];
} pausmenu_work;

extern int GM_GameStatus;
extern int GM_CurrentMap;
extern int gv_buffer;
// In each stage's data:
extern vrmenu_item vrmenu_items[4];     // the menu's four entries
extern char pausmenu_text[];            // "PAUSE"
extern char pausmenu_file[];            // "pausmenu.c"

// Button 0x20 and the directions.
// Not built: kept as assembly until it matches (open-items.md).
int pausmenu_input(pausmenu_work *work)
{
    unsigned short press;
    int dir;
    short next;
    int d;
    int n;

    press = pads[2].press;
    if (press & 0x20) {
        if (work->choice == 0) {
            work->open = 0;
            pads[0].press = 0;
            pads[0].status = 0;
            actor_pause_mask &= ~4;
            GM_GameStatus = work->status;
        } else {
            work->timer = 30;
            if (work->choice == 1) {
                sound_send(0x1FFFF0A, 0);
            } else {
                sound_send(0x1FFFF0B, 0);
                sound_play_with(0, 63, 33);
            }
        }
    }
    dir = pads[2].status & 0x5000;
    if (dir == work->dir) {
        if (work->repeat-- > 0) {
            return 0;
        }
        n = 1;
    } else {
        work->dir = dir;
        n = 10;
    }
    work->repeat = n;
    if (dir & 0x5000) {
        d = (dir >> 13) & 2;            // up (0) or down (2)
        for (next = vrmenu_items[work->choice].links[d]; next != -1; next = vrmenu_items[next].links[d]) {
            // the texture's code, not the proc: every item with a texture passes (open-items.md)
            if (vrmenu_items[next].texture > 0) {
                work->cursor = next;
                sound_play_with(0, 63, 31);
                break;
            }
        }
    }
    return 0;
}

void pausmenu_reset(pausmenu_work *work)
{
    vrmenu_item *item;
    int i;

    for (i = 0, item = vrmenu_items; i < 4; i++, item++) {
        vrmenu_item_set(item, 0, 0);
    }
    work->cursor = 0;
    work->choice = 3;
    work->timer = 0;
    work->box = vrmenu_items[0].box;
}

void pausmenu_act(pausmenu_work *work)
{
    vrmenu_item *item;
    int shade;
    int i;

    if (work->timer) {
        if (work->choice == 1) {
            work->timer--;
        }
        work->timer--;
        shade = (29 - work->timer) * 223 / 28 + 32;
        if (shade >= 256) {
            shade = 255;
        }
        setRGB0(&work->tiles[gv_buffer], shade, shade, shade);
        addPrim(chanl_channels[2].ot[gv_buffer], &work->tiles[gv_buffer]);
        addPrim(chanl_channels[2].ot[gv_buffer], &work->modes[gv_buffer]);
        if (work->timer == 0) {
            pads[0].press = 0;
            pads[0].status = 0;
            actor_pause_mask &= ~4;
            vrmenu_item_run(&vrmenu_items[work->choice]);
            work->open = 0;
        }
        return;
    }
    if (pads[2].press & 0x800) {
        if (!work->open) {
            if ((GM_GameStatus & 0x10000000) || (actor_pause_mask & 4)) {
                return;
            }
            pausmenu_reset(work);
            work->open = 1;
            work->status = GM_GameStatus;
            GM_GameStatus |= 0x4A0000;
            work->dir = pads[2].status & 0x5000;
            work->repeat = 10;
        } else {
            actor_pause_mask &= ~4;
            work->open = 0;
            GM_GameStatus = work->status;
        }
    }
    if (!work->open) {
        return;
    }
    if (GM_GameStatus & 0x10000000) {
        actor_pause_mask &= ~4;
        work->open = 0;
        GM_GameStatus = work->status;
        return;
    }
    actor_pause_mask |= 4;
    menu_text_at(160, 80, 18);
    menu_printf(pausmenu_text);
    work->choice = work->cursor;
    for (item = vrmenu_items, i = 3; i; i--, item++) {
        vrmenu_item_draw(item);
    }
    pausmenu_input(work);
    vrmenu_window_move(&work->box, &vrmenu_items[work->cursor].box, work->menu_frame[gv_buffer],
                       &work->menu_back[gv_buffer]);
    addPrim(chanl_channels[2].ot[gv_buffer], &work->tiles[gv_buffer]);
    addPrim(chanl_channels[2].ot[gv_buffer], &work->modes[gv_buffer]);
}

void pausmenu_die(pausmenu_work *work)
{
}

int pausmenu_init(pausmenu_work *work, int map)
{
    int values[4];
    unsigned char *opt;
    int *v;
    vrmenu_item *item;
    int i;

    GM_CurrentMap = map;
    opt = GCL_GetOption('p');
    if (opt) {
        i = parse_int(opt);
        for (v = values; i; i--) {
            *v++ = parse_int(parse_next());
        }
    }
    for (i = 0, item = vrmenu_items, v = values; i < 4; i++, item++) {
        if (vrmenu_item_set(item, *v, 0)) {
            v++;
        }
    }
    pausmenu_reset(work);
    vrmenu_window_init(work->menu_frame, work->menu_back, vrmenu_load_image());
    work->box.x = 160;
    work->box.y = 112;
    work->box.w = 0;
    work->box.h = 0;
    for (i = 0; i < 2; i++) {
        setlen(&work->modes[i], 1);
        work->modes[i].code[0] = 0xE1000240;
        setlen(&work->tiles[i], 3);
        setcode(&work->tiles[i], 0x60);
        work->tiles[i].x0 = 0;
        work->tiles[i].y0 = 0;
        work->tiles[i].w = 320;
        work->tiles[i].h = 224;
        setRGB0(&work->tiles[i], 32, 32, 32);
        setSemiTrans(&work->tiles[i], 1);
    }
    work->open = 0;
    return 0;
}

void *pausmenu_new(int name, int map)
{
    pausmenu_work *work;

    GM_GameStatus |= 0x4000;
    work = actor_new(3, sizeof(pausmenu_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)pausmenu_act, (actor_routine)pausmenu_die, pausmenu_file);
        if (pausmenu_init(work, map) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        work->name = name;
    }
    return work;
}
