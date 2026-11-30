// Blast-off trail: 16 see-through sprites along a followed point's path, a new one at it each frame and the rest
// moved down the line, growing, for 'time' frames and 80 more; made four at a time, a quarter step apart.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "chanl.h"
#include "prim.h"
#include "ptsprite.h"
#include "util.h"

typedef struct {
    actor head;
    int map;
    dg_prim *prim;
    dg_texture *tex;
    SVECTOR last;                       // the point a frame ago
    SVECTOR now;
    SVECTOR *pos;                       // the point followed
    int time;
    int fade;                           // frames left once time is out
    int step;                           // 0-3: quarters of the way from now back to last
    int *size;
    SVECTOR points[16];                 // pad: each sprite's size
} blastoff_work;

extern int GM_CurrentMap;
extern int gv_buffer;
// In each stage's data:
extern unsigned char blastoff_texture[];        // "bomb1_fl"
extern char blastoff_file[];                    // "blastoff.c"

// The new sprite, the others a place down the line, and each packet's cell of the texture.
void blastoff_update(blastoff_work *work)
{
    int step;
    int rest;
    int size;
    SVECTOR *to;
    SVECTOR *from;
    int i;
    POLY_FT4 *pack;
    int x;
    int y;
    int u;
    int v;
    int w;
    int h;

    step = work->step;
    size = *work->size;
    rest = 4 - step;
    work->points[0].vx = (work->last.vx * step + work->now.vx * rest) / 4 + rand_around(64);
    work->points[0].vy = (work->last.vy * step + work->now.vy * rest) / 4 + rand_around(64);
    work->points[0].vz = (work->last.vz * step + work->now.vz * rest) / 4 + rand_around(64);
    work->points[0].pad = (rand_below(256) * size + 600) / 4096;
    to = &work->points[15];
    from = &work->points[14];
    for (i = 16; i > 1; i--, to--, from--) {
        *to = *from;
        to->pad += (rand_below(16) + 40) * size / 4096;
    }
    pack = (POLY_FT4 *)work->prim->packs[gv_buffer];
    for (i = 16; i > 0; i--) {
        x = i & 3;
        y = i / 4;
        u = work->tex->u;
        w = work->tex->w + 1;
        pack->u0 = pack->u2 = u + w * x / 4;
        pack->u1 = pack->u3 = u + w * (x + 1) / 4 - 1;
        v = work->tex->v;
        h = work->tex->h + 1;
        pack->v0 = pack->v1 = v + h * y / 4;
        pack->v2 = pack->v3 = v + h * (y + 1) / 4 - 1;
        setRGB0(pack, i * 8, i * 8, i * 8);
        pack++;
    }
}

void blastoff_act(blastoff_work *work)
{
    GM_CurrentMap = work->map;
    work->last = work->now;
    work->now = *work->pos;
    if (work->time > 0) {
        blastoff_update(work);
    } else {
        blastoff_update(work);
        if (work->fade == 0) {
            GV_DestroyActor(&work->head);
            return;
        }
        work->fade--;
    }
    work->time--;
}

void blastoff_die(blastoff_work *work)
{
    dg_prim *prim;

    prim = work->prim;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
}

void blastoff_set_packs(POLY_FT4 *pack, dg_texture *tex, int n)
{
    int u;
    int v;
    int w;
    int h;

    while (n--) {
        setPolyFT4(pack);
        setSemiTrans(pack, 1);
        u = tex->u;
        w = tex->w;
        pack->u0 = pack->u2 = u;
        pack->u1 = pack->u3 = u + (w + 1) / 4 - 1;
        v = tex->v;
        h = tex->h;
        pack->v0 = pack->v1 = v;
        pack->v2 = pack->v3 = v + (h + 1) / 7 - 1;
        pack->tpage = tex->tpage;
        pack->clut = tex->clut;
        pack->tpage |= 0x60;            // a quarter added
        setRGB0(pack, 0, 0, 0);
        pack++;
    }
}

void blastoff_make_prim(blastoff_work *work)
{
    dg_texture *tex;
    dg_prim *prim;
    SVECTOR *p;
    int i;

    tex = text_get(name_code(blastoff_texture));
    work->tex = tex;
    prim = ptsprite_new(16, work->points);
    work->prim = prim;
    blastoff_set_packs((POLY_FT4 *)prim->packs[0], tex, 16);
    blastoff_set_packs((POLY_FT4 *)prim->packs[1], tex, 16);
    prim->world = prim_identity;
    prim->ot_offset = 1000;
    p = work->points;
    for (i = 16; i > 0; i--) {
        *p = work->now;
        p->pad = 0;
        p++;
    }
}

int blastoff_init(blastoff_work *work, SVECTOR *pos, int time, int step, int *size)
{
    work->pos = pos;
    work->map = GM_CurrentMap;
    work->now = *pos;
    work->last = *pos;
    work->time = time;
    work->step = step;
    work->size = size;
    blastoff_make_prim(work);
    work->fade = 80;
    return 0;
}

void *blastoff_new(SVECTOR *pos, int time, int step, int *size)
{
    blastoff_work *work;

    work = actor_new(5, sizeof(blastoff_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)blastoff_act, (actor_routine)blastoff_die, blastoff_file);
        if (blastoff_init(work, pos, time, step, size) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}
