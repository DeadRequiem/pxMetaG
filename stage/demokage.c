// Shadow under an object: a see-through "shadow" quad sized each frame to four of its parts as seen from above
// (turned by *dir, larger when short), at the height *height, hidden with the object.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "chanl.h"
#include "prim.h"
#include "control.h"
#include "object.h"
#include "util.h"

// The four parts, by number.
typedef struct {
    short n[4];
} demokage_parts;

typedef struct {
    actor head;
    gm_object *obj;
    dg_prim *prim;
    SVECTOR verts[4];
    demokage_parts parts;
    int *dir;
    int *height;
} demokage_work;

extern SVECTOR zero_vector;
// In each stage's data:
extern unsigned char demokage_texture[];    // "shadow"
extern char demokage_file[];                // "demokage.c"

static __inline__ dg_prim *demokage_get_prim(int flags, int n, int chanl, SVECTOR *v, void *extra)
{
    dg_prim *prim;

    prim = prim_make(flags, n, chanl, v, extra);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    return prim;
}

int demokage_max3(int a, int b, int c)
{
    if (a < b) {
        a = b;
    }
    if (a < c) {
        a = c;
    }
    return a;
}

int demokage_min3(int a, int b, int c)
{
    if (b < a) {
        a = b;
    }
    if (c < a) {
        a = c;
    }
    return a;
}

// The direction from b to a.
int demokage_dir(SVECTOR *a, SVECTOR *b)
{
    SVECTOR d;

    vec_sub(a, b, &d);
    return vec_dir(&d);
}

// The quad's corners: the parts' places about the first, turned back by *dir, half their spread across and along
// (with a margin of 100 across, 10 and 50 along when along is over 500; else 200 both ways).
void demokage_fit(demokage_work *work)
{
    SVECTOR pts[4];
    SVECTOR *p;
    short *n;
    int i;
    int d;
    int hx;
    int hz;
    int hi;
    int lo;

    p = pts;
    n = work->parts.n;
    for (i = 0; i < 4; i++) {
        p->vx = (*n + work->obj->objs->parts)->world.t[0];
        p->vy = (*n + work->obj->objs->parts)->world.t[1];
        p->vz = (*n + work->obj->objs->parts)->world.t[2];
        p->vy = 0;
        p++;
        n++;
    }
    for (i = 1; i < 4; i++) {
        d = vec_distance(&pts[0], &pts[i]);
        vec_from_dir(demokage_dir(&pts[0], &pts[i]) - *work->dir, d, &pts[i]);
    }
    hi = demokage_max3(pts[1].vz, pts[2].vz, pts[3].vz);
    lo = demokage_min3(pts[1].vz, pts[2].vz, pts[3].vz);
    hz = (hi - lo) / 2;
    hi = demokage_max3(pts[1].vx, pts[2].vx, pts[3].vx);
    lo = demokage_min3(pts[1].vx, pts[2].vx, pts[3].vx);
    hx = (hi - lo) / 2;
    if (hz > 500) {
        hx += 100;
        work->verts[0].vx = work->verts[2].vx = -hx;
        work->verts[1].vx = work->verts[3].vx = hx;
        work->verts[0].vz = work->verts[1].vz = 10 - hz;
        work->verts[2].vz = work->verts[3].vz = hz + 50;
    } else {
        hx += 200;
        hz += 200;
        work->verts[0].vx = work->verts[2].vx = -hx;
        work->verts[1].vx = work->verts[3].vx = hx;
        work->verts[0].vz = work->verts[1].vz = -hz;
        work->verts[2].vz = work->verts[3].vz = hz;
    }
}

// The quad's matrix: turned by *dir, at the object's place, at the height *height.
void demokage_turn(demokage_work *work)
{
    SVECTOR rot;

    rot = zero_vector;
    rot.vy = *work->dir;
    RotMatrixYXZ(&rot, &work->prim->world);
    work->prim->world.t[0] = work->obj->objs->world.t[0];
    work->prim->world.t[2] = work->obj->objs->world.t[2];
    work->prim->world.t[1] = *work->height;
}

void demokage_act(demokage_work *work)
{
    if (work->obj->objs->flags & 0x80) {
        work->prim->flags |= 0x100;
    } else {
        work->prim->flags &= ~0x100;
        demokage_fit(work);
        demokage_turn(work);
    }
}

void demokage_die(demokage_work *work)
{
    dg_prim *prim;

    prim = work->prim;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
}

int demokage_init(demokage_work *work, gm_object *obj, demokage_parts parts, int *dir, int *height, unsigned char r,
                  unsigned char g, unsigned char b, int unused)
{
    dg_prim *prim;
    dg_texture *tex;
    POLY_FT4 *pack;
    SVECTOR *vert;
    int i;
    int u;
    int v;
    int w;
    int h;

    prim = work->prim = demokage_get_prim(18, 1, 0, work->verts, 0);
    if (!prim) {
        return -1;
    }
    prim->groups = 0;
    tex = text_get(name_code(demokage_texture));
    if (!tex) {
        return -1;
    }
    for (i = 0; i < 2; i++) {
        pack = (POLY_FT4 *)prim->packs[i];
        setlen(pack, 9);
        setcode(pack, 0x2E);
        pack->r0 = r;
        pack->g0 = g;
        pack->b0 = b;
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
    vert = work->verts;
    for (i = 0; i < 4; i++) {
        *vert = zero_vector;
        if (i & 1) {
            vert->vx = 400;
        } else {
            vert->vx = -400;
        }
        if (i & 2) {
            vert->vz = 400;
        } else {
            vert->vz = -400;
        }
        vert++;
    }
    work->prim->world.t[0] = 0;
    work->prim->world.t[1] = -31000;
    work->prim->world.t[2] = 0;
    work->obj = obj;
    work->parts = parts;
    work->dir = dir;
    work->height = height;
    return 0;
}

void *demokage_new(gm_object *obj, demokage_parts parts, int *dir, int *height, unsigned char r, unsigned char g,
                   unsigned char b, int unused)
{
    demokage_work *work;

    work = actor_new(5, sizeof(demokage_work));
    if (!work) {
        return 0;
    }
    actor_set_routines(&work->head, (actor_routine)demokage_act, (actor_routine)demokage_die, demokage_file);
    if (demokage_init(work, obj, parts, dir, height, r, g, b, unused) < 0) {
        GV_DestroyActor(&work->head);
        return 0;
    }
    return work;
}
