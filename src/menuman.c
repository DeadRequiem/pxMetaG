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

extern int GM_GameStatus;               // gamed.c's
extern int gamed_load_state;
extern int D_800ADE0C;

void func_8004B774(menu_work *work, unsigned long *ot);
void func_800470A4(menu_work *work);
void func_80047084(menu_work *work);
void func_80040170(char *name);
void func_8004BE54(void);
void func_80044D60(void);
void func_8004BE88(void);
void func_8003B158(int scale);
void func_8003B278(int a);
void func_80040310(void);
void func_800451A0(menu_prims *prims, menu_text *text, char *s);
void func_800457E8(menu_prims *prims, menu_text *text, char *s);
void func_80044F24(menu_prims *prims, menu_text *text, int n);
void func_800418D4(menu_prims *prims, int a, int b, int c, int d, int e, int f);
void func_80041878(menu_prims *prims, int a, int b, int c, int d, int e);

void func_8003F0AC(menu_work *work);
void func_8003D7D4(menu_work *work);
void func_80044C30(menu_work *work);
void func_8003F000(menu_work *work);
void func_8004107C(menu_work *work);
void func_80041C5C(menu_work *work);
void func_80044D9C(menu_work *work);
void func_8004BCB8(menu_work *work);
void func_8003D8B8(menu_work *work);
void func_80044C4C(menu_work *work);
void func_8003F08C(menu_work *work);
void func_80041104(menu_work *work);
void func_80041CAC(menu_work *work);
void func_80044F1C(menu_work *work);

void menuman_act(menu_work *work);
void menuman_die(menu_work *work);

// The menus' set-up when the menu actor starts, and their ends when it goes.
void (*menuman_inits[])(menu_work *work) = {
    func_8003F0AC, func_8003D7D4, func_80044C30, func_8003F000, func_8004107C, func_80041C5C, func_80044D9C,
    func_8004BCB8, 0
};
void (*menuman_dies[])(menu_work *work) = {
    func_8003D8B8, func_80044C4C, func_8003F08C, func_80041104, func_80041CAC, func_80044F1C, 0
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
    func_8004B774(work, ot);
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
    func_800470A4(work);
}

void menuman_init(menu_work *work)
{
    DRAWENV env;
    void (**p)(menu_work *);

    work->prims = &menu_prim;
    work->f2A = 0;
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
    func_80040170("item");
    for (p = menuman_inits; *p; p++) {
        (*p)(work);
    }
    func_80047084(work);
}

void menuman_start(void)
{
    actor_set_routines(&menu_actor.head, (actor_routine)menuman_act, (actor_routine)menuman_die, "menuman.c");
    menuman_init(&menu_actor);
    func_8004BE54();
}

void menuman_reset(void)
{
    func_80044D60();
    func_8004BE88();
    func_8003B158(4096);
    func_8003B278(0);
    menu_actor.f1D9 = 0;
    menu_actor.f1DA = 0;
    menu_actor.f2B = 0;
    menu_actor.f1EE = 0;
    menu_actor.f202 = 0;
    func_80041C5C(&menu_actor);
}

void func_8003ACE0(void)
{
    func_80040310();
}

// The menu actor, with no routines until menuman_start.
void menuman_add(void)
{
    actor_add(1, &menu_actor.head, 0);
    actor_set_routines(&menu_actor.head, 0, 0, "menuman.c");
}

void menu_flag_set(void)
{
    menu_actor.f1D8 = 1;
}

void menu_flag_clear(void)
{
    menu_actor.f1D8 = 0;
}

// Each frame: the other buffer begun, D_800ADE0C the bytes the last frame used, the text reset.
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
    D_800ADE0C = used;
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
                func_800457E8(&menu_prim, &menu_text_state, buf);
            } else {
                func_800451A0(&menu_prim, &menu_text_state, buf);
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
    func_80044F24(&menu_prim, &menu_text_state, n);
    menu_mode_prim();
    return menu_text_state.x;
}

menu_prims *menu_get_prims(void)
{
    return &menu_prim;
}

void func_8003B0A4(int a, int b, int c, int d, int e)
{
    GM_GameStatus |= 0x8000;
    func_800418D4(&menu_prim, a, b, c, d, 1024, e);
    menu_mode_prim();
}

void func_8003B110(int a, int b, int c, int d, int e)
{
    func_80041878(&menu_prim, a, b, c, d, e);
}
