// Display: two buffers' display envs flipped each frame (+ hold/pause), GTE screen and camera matrices, screen effects.
#include "actor.h"
#include "mem.h"
#include "sdk.h"
#include "display.h"
#include "chanl.h"
#include "gvd.h"
#include "light.h"
#include "gte.h"
#include "matrix.h"
#include "dgd.h"
#include "menuman.h"


extern short display_clip_y0[1];
extern short display_clip_y1[1];

VECTOR display_up = {0, -4096, 0, 0};   // -y is up

int display_hold = 0;                   // frames to keep showing the held buffer (pads ignored meanwhile)
int display_held = -1;                  // buffer on screen while held, -1 none
int display_x[2];                       // each buffer's x in VRAM
short display_clip_x0[1];
short display_clip_x1[1];

DISPENV display_env;
VECTOR display_last_side;               // display_look_at's fallback when eye -> at is vertical

void display_init(int x, int y, int w, int h, int width)
{
    display_env.disp.x = x;
    display_env.disp.y = y;
    display_env.disp.w = w;
    display_env.disp.h = h;
    display_env.screen.x = 0;
    display_env.screen.y = 0;
    display_env.screen.w = 256;
    display_env.screen.h = 240;
    display_env.isinter = 0;
    display_env.isrgb24 = 0;
    display_env.screen.y = 8;
    display_env.screen.h = 224;
    display_x[0] = x;
    display_x[1] = x + width;
}

void display_unused(void)
{
}

void display_reset(void)
{
    chanl_clear(0);
    chanl_clear(1);
    chanl_render(0);
    chanl_render(1);
}

// Also where the memory areas are tidied (the frame's area, and area 2 unless the frame was dropped).
void display_frame(void)
{
    int paused, cur;

    paused = actor_pause_mask & 8;
    cur = gv_buffer;
    if (paused || display_hold > 0) {
        if (display_held < 0) {
            display_held = cur;
        }
        if (!paused) {
            display_hold--;
        }
    } else if (display_held < 0 || cur != display_held) {
        display_env.disp.x = display_x[cur];
        PutDispEnv(&display_env);
        if (dgd_skipped == 0) {
            chanl_draw(1 - cur);
        }
        display_held = -1;
    }
    mem_tidy_area(cur);
    if (dgd_skipped == 0) {
        mem_tidy_area(2);
    }
    menu_prims_swap();
    chanl_clear(cur);
    light_clear_frame();
}

void display_redraw(void)
{
    chanl_render(gv_buffer);
}

// Fills the channel's eye (camera) and view (world -> screen) matrices.
void display_look_at(dg_chanl *chanl, SVECTOR *eye, SVECTOR *at, int screen_dist)
{
    VECTOR dir, up, side;
    MATRIX *m;

    chanl->screen_dist = screen_dist;
    chanl->eye.t[0] = eye->vx;
    chanl->eye.t[1] = eye->vy;
    chanl->eye.t[2] = eye->vz;
    dir.vx = (short)(at->vx - eye->vx);
    dir.vy = (short)(at->vy - eye->vy);
    dir.vz = (short)(at->vz - eye->vz);
    OuterProduct12(&display_up, &dir, &side);
    m = &chanl->eye;
    if (side.vx == 0 && side.vy == 0 && side.vz == 0) {
        side = display_last_side;
    } else {
        display_last_side = side;
    }
    VectorNormal(&side, &side);
    VectorNormal(&dir, &dir);
    OuterProduct12(&dir, &side, &up);
    m->m[0][0] = side.vx;
    m->m[0][1] = up.vx;
    m->m[0][2] = dir.vx;
    m->m[1][0] = side.vy;
    m->m[1][1] = up.vy;
    m->m[1][2] = dir.vy;
    m->m[2][0] = side.vz;
    m->m[2][1] = up.vz;
    m->m[2][2] = dir.vz;
    matrix_transpose(m, &chanl->view);
    dir.vx = -m->t[0];
    dir.vy = -m->t[1];
    dir.vz = -m->t[2];
    ApplyMatrixLV(&chanl->view, &dir, (VECTOR *)chanl->view.t);
}

void display_squash(MATRIX *m)
{
    m->m[1][0] = m->m[1][0] * 58 / 64;
    m->m[1][1] = m->m[1][1] * 58 / 64;
    m->m[1][2] = m->m[1][2] * 58 / 64;
    m->t[1] = m->t[1] * 58 / 64;
}

void display_set_screen(RECT *r, int h)
{
    int x, y;

    gte_SetGeomScreen(h);
    x = r->x;
    display_clip_x0[0] = x;
    display_clip_x1[0] = x + r->w - 1;
    y = r->y;
    display_clip_y0[0] = y;
    display_clip_y1[0] = y + r->h - 1;
}

// GTE matrix = a x b (rotation and translation), then y squashed (display_squash).
void display_set_matrix(MATRIX *a, MATRIX *b)
{
    MATRIX m;

    gte_SetRotMatrix(a);
    gte_ldclmv(b);
    gte_rtir();
    gte_stclmv(&m);
    gte_ldclmv((char *)b + 2);
    gte_rtir();
    gte_stclmv((char *)&m + 2);
    gte_ldclmv((char *)b + 4);
    gte_rtir();
    gte_stclmv((char *)&m + 4);
    gte_SetTransMatrix(a);
    gte_ldlv0(b->t);
    gte_rt();
    gte_stlvl(m.t);
    display_squash(&m);
    gte_SetRotMatrix(&m);
    gte_SetTransMatrix(&m);
}

// One frame only: display_env is put back right after PutDispEnv.
void display_narrow(int d)
{
    display_env.screen.y += d;
    display_env.screen.h -= d;
    PutDispEnv(&display_env);
    display_env.screen.y -= d;
    display_env.screen.h += d;
}

// Centred, one frame only.
void display_resize(int w, int h)
{
    RECT save;

    save = display_env.screen;
    display_env.screen.x = 128 - w / 2;
    display_env.screen.w = w;
    display_env.screen.y = 120 - h / 2;
    display_env.screen.h = h;
    PutDispEnv(&display_env);
    display_env.screen = save;
}

void display_set_drawenv(void)
{
    DRAWENV env;

    chanl_default_env(&env, display_env.disp.x, display_env.disp.y, display_env.disp.w, display_env.disp.h);
    PutDrawEnv(&env);
}

// Grey tile over the screen with subtractive blending (tpage abr 2).
void display_darken(int c)
{
    DR_TPAGE tpage;
    TILE tile;

    display_set_drawenv();
    ((unsigned char *)&tpage.tag)[3] = 1;
    tpage.code[0] = 0xE1000600 | (GetTPage(0, 2, 0, 0) & 0x9FF);
    DrawPrim(&tpage);
    tile.w = 320;
    tile.h = 224;
    *(unsigned long *)&tile.r0 = (c << 16) | (c << 8) | c;
    ((unsigned char *)&tile.tag)[3] = 3;
    tile.x0 = 0;
    tile.y0 = 0;
    tile.code = 0x62;
    DrawPrim(&tile);
}

DISPENV *display_get_env(void)
{
    return &display_env;
}
