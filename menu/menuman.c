// The menu manager: one actor that runs the menus' routines each frame and links its drawing environment into
// channel 2's ordering table; and the primitive buffer and text the menus draw with.
#define MENUMAN_C
#include "sdk.h"
#include "actor.h"
#include "chanl.h"
#include "gamed.h"
#include "gvd.h"
#include "pad.h"
#include "menuman.h"
#include "menufont.h"
#include "menudebug.h"
#include "menuitem.h"
#include "menulife.h"
#include "menupanel.h"
#include "menuweapon.h"
#include "radar.h"
#include "radio.h"

extern int GM_GameStatus;               // gamed.c's
extern int gamed_load_state;

void jimaku_draw(menu_work *work, unsigned long *ot);
void radio_calls_clear(void);
void radio_calls_reset(void);

void jimaku_init(menu_work *work);

void menuman_act(menu_work *work);
void menuman_die(menu_work *work);

// The menus' set-up when the menu actor starts, and their ends when it goes.
void (*menuman_inits[])(menu_work *work) = {
    menu_slots_init, radar_init, radio_init, menuitem_init, menuweapon_init, menu_life_init, menufont_init,
    jimaku_init, 0
};
void (*menuman_dies[])(menu_work *work) = {
    radar_die, radio_die, menuitem_die, menuweapon_die, menu_life_die, menufont_die, 0
};

menu_prims menu_prim = {0};
menu_text menu_text_state = {0, 0, 0, 0x64808080};

pad_state *GM_CurrentPadData;           // gamed.c and over.c define it too: each reaches it through $gp

unsigned char menu_prim_buffers[2][8192];
menu_work menu_actor;

void menuman_act(menu_work *work)
{
    unsigned long *ot;
    int i, bit, active;

    ot = menu_prim.ot;
    work->pad = GM_CurrentPadData + 2;
    jimaku_draw(work, ot);
    if (!(actor_pause_mask & 2) && gamed_load_state > 0 && !gamed_stage_request && GM_GameStatus >= 0) {
        bit = 1;
        active = work->active;
        for (i = 0; i < 8; i++) {
            if (active & bit) {
                work->routines[i](work, ot);
            }
            bit <<= 1;
        }
    }
    addPrim(ot, &work->env[gv_buffer]);
}

void menuman_die(menu_work *work)
{
    void (**p)(menu_work *);

    for (p = menuman_dies; *p; p++) {
        (*p)(work);
    }
    debug_pages_reset(work);
}

void menuman_init(menu_work *work)
{
    DRAWENV env;
    void (**p)(menu_work *);

    work->prims = &menu_prim;
    work->open = 0;
    work->f29 = 0;
    work->active = 0;
    menu_prim.buf[0] = menu_prim_buffers[0];
    menu_prim.buf[1] = menu_prim_buffers[1];
    chanl_default_env(&env, 0, 0, 320, 224);
    env.isbg = 0;
    env.tpage = 31;
    SetDrawEnv(&work->env[0], &env);
    chanl_default_env(&env, 320, 0, 320, 224);
    env.isbg = 0;
    env.tpage = 31;
    SetDrawEnv(&work->env[1], &env);
    menu_res_load("item");
    for (p = menuman_inits; *p; p++) {
        (*p)(work);
    }
    debug_pages_init(work);
}

void menuman_start(void)
{
    actor_set_routines(&menu_actor.head, (actor_routine)menuman_act, (actor_routine)menuman_die, "menuman.c");
    menuman_init(&menu_actor);
    radio_calls_clear();
}

void menuman_reset(void)
{
    radio_call_reset();
    radio_calls_reset();
    radar_set_scale(4096);
    radar_set_draw(0);
    menu_actor.radar_phase = 0;
    menu_actor.radar_timer = 0;
    menu_actor.f2B = 0;
    menu_actor.items.timer = 0;
    menu_actor.weapons.timer = 0;
    menu_life_init(&menu_actor);
}

// The weapon pictures loaded again: gamed calls it after a stage's script has run.
void menu_reset_weapon_images(void)
{
    menuweapon_reset_images();
}

// The menu actor, with no routines until menuman_start.
void menuman_add(void)
{
    actor_add(1, &menu_actor.head, 0);
    actor_set_routines(&menu_actor.head, 0, 0, "menuman.c");
}

void menu_radar_on(void)
{
    menu_actor.radar_on = 1;
}

void menu_radar_off(void)
{
    menu_actor.radar_on = 0;
}

// Each frame: the other buffer begun, menu_prims_used the bytes the last frame used, the text reset.
void menu_prims_swap(void)
{
    int i, used;

    if (menu_prim.next > menu_prim.end) {
        fprintf(-1, "!!!! MENU PRIM OVER !!!!\n");
        *(int *)1 = 0;
    }
    i = gv_buffer;
    used = menu_prim.next - menu_prim.buf[1 - i];
    menu_prim.next = menu_prim.buf[i];
    menu_prim.end = menu_prim.next + 8192;
    menu_prims_used = used;
    menu_prim.ot = chanl_channels[2].ot[i];
    menu_text_reset();
}

void menu_text_at(int x, int y, int flags)
{
    menu_text_state.x = x;
    menu_text_state.y = y;
    menu_text_state.flags = flags;
}

void menu_text_color(int r, int g, int b)
{
    if (menu_text_state.flags & 0x20) {
        menu_text_state.color = r | g << 8 | b << 16 | 0x66000000;
    } else {
        menu_text_state.color = r | g << 8 | b << 16 | 0x64000000;
    }
}

void menu_text_reset(void)
{
    menu_text_state.color = 0x64808080;
    menu_text_state.flags = 0;
}

// After a text: a mode primitive for the text's blend (flags bits 8-9), drawn before it.
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
void menu_mode_prim(void)
{
    DR_TPAGE *tp;

    tp = (DR_TPAGE *)menu_prim.next;
    menu_prim.next += sizeof(DR_TPAGE);
    setlen(tp, 1);
    tp->code[0] = 0xE100061F | ((menu_text_state.flags >> 3) & 0x60);
    addPrim(menu_prim.ot, tp);
}

// The text at the text position, if the buffer has room for it; returns the x after it.
int menu_printf(char *format, int a, int b, int c, int d)
{
    char buf[64];

    if (menu_prim.next) {
        sprintf(buf, format, a, b, c, d);
        if (menu_prim.end - menu_prim.next >= strlen(buf) * sizeof(SPRT) + 40) {
            if (menu_text_state.flags & 0x10) {
                menu_draw_large(&menu_prim, &menu_text_state, buf);
            } else {
                menu_draw_text(&menu_prim, &menu_text_state, buf);
            }
            menu_mode_prim();
        }
    }
    return menu_text_state.x;
}

int menu_number(int n)
{
    if (menu_prim.next == 0) {
        return menu_text_state.x;
    }
    menu_draw_number(&menu_prim, &menu_text_state, n);
    menu_mode_prim();
    return menu_text_state.x;
}

menu_prims *menu_get_prims(void)
{
    return &menu_prim;
}

// For the stages: a bar out of 1024 at x, dy under the life bar's top less 16, the life bar kept shown.
void menu_bar_below_at(int x, int dy, int value, int life, menu_bar *look)
{
    GM_GameStatus |= 0x8000;
    menu_bar_draw_below_at(&menu_prim, x, dy, value, life, 1024, look);
    menu_mode_prim();
}

// For the stages: a bar at the left, dy under the life bar's top less 16.
void menu_bar_below(int dy, int value, int life, int max, menu_bar *look)
{
    menu_bar_draw_below(&menu_prim, dy, value, life, max, look);
}
