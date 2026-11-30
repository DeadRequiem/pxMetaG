// An information box (s03b and s11d): at x 188, a bar (one texture, at y 9) opens rightwards 8 pixels a frame, then
// a panel (another, at y 8, drawn over it) opens rightwards and downwards; the box stays until info_on is cleared.
#include "sdk.h"
#include "actor.h"
#include "dg.h"

typedef struct {
    actor head;
    int state;                          // 0 the bar opening, 1 the panel opening, 2 open
    int frame;
    int bar_w;
    int panel_w;
    int panel_h;
    int bar_step;
    int panel_step;
    dg_texture *tex[2];                 // the bar's, the panel's
    POLY_FT4 packs[2][2];               // per buffer: the bar, the panel
} info_work;

extern int gv_buffer;
extern unsigned long *D_800B4358[2];    // chanl_channels[2].ot
// In each stage's data:
extern int info_on;                     // set by the init; cleared by padmng.c (uc16db7cf43)
extern char info_file[];                // "info.c"

void SetSemiTrans(void *p, int abe);

void info_act(info_work *work)
{
    POLY_FT4 *bar;
    POLY_FT4 *panel;
    unsigned long *ot;
    int frame;
    int w;
    int h;

    if (!info_on) {
        GV_DestroyActor(&work->head);
        return;
    }
    frame = work->frame++;
    bar = &work->packs[gv_buffer][0];
    panel = &work->packs[gv_buffer][1];
    ot = D_800B4358[gv_buffer];
    switch (work->state) {
    case 0:
        w = frame * work->bar_step;
        if (work->tex[0]->w < w) {
            w = work->tex[0]->w;
            work->state = 1;
            work->frame = 0;
        }
        work->bar_w = w;
        break;
    case 1:
        w = frame * work->panel_step;
        if (work->tex[1]->w < w) {
            w = work->tex[1]->w;
        }
        work->panel_w = w;
        h = frame * work->panel_step;
        if (work->tex[1]->h < h) {
            h = work->tex[1]->h;
        }
        work->panel_h = h;
        if (h == work->tex[1]->h && w == work->tex[1]->w) {
            work->state++;
        }
        break;
    default:
        work->frame--;
        break;
    }
    bar->x1 = bar->x3 = work->bar_w + 188;
    panel->x1 = panel->x3 = work->panel_w + 188;
    panel->y2 = panel->y3 = work->panel_h + 8;
    addPrim(ot, panel);
    addPrim(ot, bar);
}

void info_die(info_work *work)
{
}

// semi[0] and semi[1]: whether the bar and the panel are see-through.
int info_init(info_work *work, unsigned short bar, unsigned short panel, int *semi)
{
    POLY_FT4 *pack;
    dg_texture *tex;
    dg_texture **texs;
    int i;

    texs = work->tex;
    texs[0] = text_get(bar);
    texs[1] = text_get(panel);
    if (!texs[0] || !texs[1]) {
        return -1;
    }
    pack = &work->packs[0][0];
    for (i = 0; i < 4; i++, pack++) {
        setPolyFT4(pack);
        setRGB0(pack, 128, 128, 128);
        if (i & 1) {
            tex = texs[1];
        } else {
            tex = texs[0];
        }
        {
            int u;
            int v;
            int w;
            int h;

            u = tex->u;
            w = tex->w;
            v = tex->v;
            h = tex->h;
            pack->u0 = u;
            pack->v0 = v;
            pack->u1 = u + w;
            pack->v1 = v;
            pack->u2 = u;
            pack->v2 = v + h;
            pack->u3 = u + w;
            pack->v3 = v + h;
            pack->tpage = tex->tpage;
            pack->clut = tex->clut;
        }
        if (semi[i & 1]) {
            SetSemiTrans(pack, 1);
        }
        switch (i & 1) {
        case 0:
            pack->x0 = pack->x2 = 188;
            pack->y0 = pack->y1 = 9;
            pack->x1 = pack->x3 = 188;
            pack->y2 = pack->y3 = tex->h + 9;
            break;
        case 1:
            pack->x0 = pack->x2 = 188;
            pack->y0 = pack->y1 = 8;
            pack->x1 = pack->x3 = 188;
            pack->y2 = pack->y3 = 8;
            break;
        }
    }
    work->bar_step = 8;
    work->panel_step = 8;
    work->state = 0;
    work->frame = 0;
    work->panel_h = 0;
    work->panel_w = 0;
    work->bar_w = 0;
    info_on = 1;
    return 0;
}

void *info_new(unsigned short bar, unsigned short panel, int *semi)
{
    info_work *work;

    work = actor_new(7, sizeof(info_work));
    if (!work) {
        return 0;
    }
    actor_set_routines(&work->head, (actor_routine)info_act, (actor_routine)info_die, info_file);
    if (info_init(work, bar, panel, semi) < 0) {
        GV_DestroyActor(&work->head);
        return 0;
    }
    return work;
}
