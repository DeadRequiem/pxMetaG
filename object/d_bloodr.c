// The ketchup's pool (0x80075288-0x800758AC): four squares on the floor under the player's body, growing from frame 11
// to 199. From frame 100, gamed_flags 0x100000 while the player lies within 640 of the first (s03c's guard reads it).

#include "sdk.h"
#include "actor.h"
#include "chanl.h"
#include "control.h"
#include "object.h"
#include "dg.h"
#include "gamed.h"
#include "geom.h"
#include "prim.h"
#include "util.h"
#include "d_bloodr.h"

typedef struct {
    actor head;
    dg_prim *prim;
    SVECTOR verts[4][4];                // each square's corners
    SVECTOR pos[4];                     // each square's place
    SVECTOR rot;                        // zero
    int map;
    int unknown_D0;
    int timer;                          // frames, to 200
    int height;                         // the player's control's, when made
} d_bloodr_work;

extern SVECTOR gamed_player_pos;
extern gm_object *player_object;
extern SVECTOR zero_vector;

void d_bloodr_die(d_bloodr_work *work)
{
    dg_prim *prim;

    prim = work->prim;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
}

// Squares of half side (timer - 10) * 3 / 2 from frame 11 to 199. Each square also makes a copy of rot turned by
// 200 * i that nothing reads (the squares are placed with rot).
void d_bloodr_act(d_bloodr_work *work)
{
    SVECTOR v[4];
    SVECTOR rot;
    SVECTOR d;
    int i, s;

    GM_CurrentMap = work->map;
    if (work->timer > 10 && work->timer < 200) {
        s = (work->timer - 10) * 3 / 2;
        for (i = 0; i < 4; i++) {
            v[0].vx = -s;
            v[0].vy = 0;
            v[0].vz = s;
            v[1].vx = s;
            v[1].vy = 0;
            v[1].vz = s;
            v[2].vx = -s;
            v[2].vy = 0;
            v[2].vz = -s;
            v[3].vx = s;
            v[3].vy = 0;
            v[3].vz = -s;
            rot = work->rot;
            rot.vy += i * 200;
            geom_place(&work->pos[i], &work->rot);
            geom_transform(v, work->verts[i], 4);
        }
    }
    if (work->timer < 200 && ++work->timer == 100) {
        gamed_flags |= 0x100000;
    }
    if (work->timer >= 100) {
        if (gamed_flags & 0x40) {
            vec_sub(&gamed_player_pos, &work->pos[0], &d);
            if (vec_length(&d) > 640) {
                gamed_flags &= ~0x100000;
            } else {
                gamed_flags |= 0x100000;
            }
        } else {
            gamed_flags &= ~0x100000;
        }
    }
}

// (0, 255, 255) and the texture. The texture's values are read into each packet's own variables: the original's
// registers need them so.
static __inline__ void d_bloodr_set_poly(POLY_FT4 *p, dg_texture *tex)
{
    int u, w, v, h;

    p->r0 = 0;
    p->g0 = 255;
    p->b0 = 255;
    u = tex->u;
    w = tex->w;
    v = tex->v;
    h = tex->h;
    p->u0 = u;
    p->v0 = v;
    p->u1 = u + w;
    p->v1 = v;
    p->u2 = u;
    p->v2 = v + h;
    p->u3 = u + w;
    p->v3 = v + h;
    p->tpage = tex->tpage;
    p->clut = tex->clut;
}

// Both buffers' packets, blended by subtracting (0x40): the cyan takes the green and blue from what is under it.
void d_bloodr_init_polys(POLY_FT4 *a, POLY_FT4 *b, int n, dg_texture *tex)
{
    while (--n >= 0) {
        setlen(a, 9);
        setcode(a, 0x2E);
        setlen(b, 9);
        setcode(b, 0x2E);
        d_bloodr_set_poly(a, tex);
        d_bloodr_set_poly(b, tex);
        a->tpage |= 0x40;
        b->tpage |= 0x40;
        a++;
        b++;
    }
}

// prim_make, the primitive queued in its channel and shown in the current maps.
static __inline__ dg_prim *d_bloodr_get_prim(int flags, int n, int chanl, SVECTOR *v, void *extra)
{
    dg_prim *prim;

    prim = prim_make(flags, n, chanl, v, extra);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    return prim;
}

// The squares under body parts 0, 5, 2 and 7, on the floor (the root part's height less the control's), as points
// of a primitive of kind 18, texture 'ketchap_grey'.
int d_bloodr_init_prim(d_bloodr_work *work)
{
    int parts[4];
    SVECTOR v[4];
    dg_prim *prim;
    dg_texture *tex;
    int i;

    parts[0] = 0;
    parts[1] = 5;
    parts[2] = 2;
    parts[3] = 7;
    work->rot = zero_vector;
    for (i = 0; i < 4; i++) {
        work->pos[i].vx = player_object->objs->parts[parts[i]].world.t[0];
        work->pos[i].vy = player_object->objs->parts[0].world.t[1] - work->height;
        work->pos[i].vz = player_object->objs->parts[parts[i]].world.t[2];
        v[0].vx = 0;
        v[0].vy = 0;
        v[0].vz = 0;
        v[1].vx = 0;
        v[1].vy = 0;
        v[1].vz = 0;
        v[2].vx = 0;
        v[2].vy = 0;
        v[2].vz = 0;
        v[3].vx = 0;
        v[3].vy = 0;
        v[3].vz = 0;
        geom_place(&work->pos[i], &work->rot);
        geom_transform(v, work->verts[i], 4);
    }
    prim = d_bloodr_get_prim(18, 4, 0, work->verts[0], 0);
    work->prim = prim;
    if (!prim) {
        return -1;
    }
    prim->ot_offset = 0;
    tex = text_get(name_code("ketchap_grey"));
    if (!tex) {
        return -1;
    }
    d_bloodr_init_polys((POLY_FT4 *)prim->packs[0], (POLY_FT4 *)prim->packs[1], 4, tex);
    return 0;
}

// Ends the actor itself when the primitive or texture is missing; returns 0 either way.
int d_bloodr_init(d_bloodr_work *work, int map)
{
    work->map = map;
    work->timer = 0;
    GM_CurrentMap = map;
    work->height = gamed_player_control->height;
    if (d_bloodr_init_prim(work) == -1) {
        GV_DestroyActor(&work->head);
    }
    return 0;
}

// Level 7.
void *d_bloodr_new(int map)
{
    d_bloodr_work *work;

    work = actor_new(7, sizeof(d_bloodr_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)d_bloodr_act, (actor_routine)d_bloodr_die, "d_bloodr.c");
        if (d_bloodr_init(work, map) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}
