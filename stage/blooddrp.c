// A falling drop for the demos (demo number 72): a quad of the "ketchap" texture facing the camera, falling faster
// each frame until it is below the floor under it.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "chanl.h"
#include "prim.h"
#include "text.h"
#include "control.h"
#include "map.h"
#include "floor.h"
#include "camera.h"
#include "geom.h"
#include "util.h"

typedef struct {
    actor head;
    int map;
    dg_prim *prim;
    SVECTOR verts[4];
    SVECTOR pos;
    int size;
    int accel;
    int speed;                          // its fall this frame
} blooddrp_work;

// In each stage's data:
extern char blooddrp_file[];            // "blooddrp.c"
extern unsigned char blooddrp_texture[];        // "ketchap"

void blooddrp_act(blooddrp_work *work);
void blooddrp_die(blooddrp_work *work);

// The drop's packet for buffer n.
#define BLOODDRP_PACK(work, n) (&((POLY_FT4 *)(work)->prim->packs[0])[n])

static __inline__ dg_prim *blooddrp_get_prim(int flags, int n, int chanl, SVECTOR *v, void *extra)
{
    dg_prim *prim;

    prim = prim_make(flags, n, chanl, v, extra);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    return prim;
}

// Made by the demo player (event 70): the place, the size, the fall's speed and acceleration. The prim is used
// unchecked (open-items.md).
void *blooddrp_new(SVECTOR *pos, int size, int fall)
{
    blooddrp_work *work;
    dg_texture *tex;
    dg_prim *prim;

    work = actor_new(5, sizeof(blooddrp_work));
    if (!work) {
        return 0;
    }
    actor_set_routines(&work->head, (actor_routine)blooddrp_act, (actor_routine)blooddrp_die, blooddrp_file);
    work->map = GM_CurrentMap;
    work->pos = *pos;
    work->size = size;
    work->accel = fall;
    work->speed = fall;
    work->pos.vy += fall;
    prim = blooddrp_get_prim(18, 1, 0, work->verts, 0);
    work->prim = prim;
    tex = text_get(name_code(blooddrp_texture));
    {
        int u, w, v, h;

        u = tex->u;
        w = tex->w;
        v = tex->v;
        h = tex->h;
        BLOODDRP_PACK(work, 0)->u0 = u;
        BLOODDRP_PACK(work, 0)->v0 = v;
        BLOODDRP_PACK(work, 0)->u1 = u + w;
        BLOODDRP_PACK(work, 0)->v1 = v;
        BLOODDRP_PACK(work, 0)->u2 = u;
        BLOODDRP_PACK(work, 0)->v2 = v + h;
        BLOODDRP_PACK(work, 0)->u3 = u + w;
        BLOODDRP_PACK(work, 0)->v3 = v + h;
        BLOODDRP_PACK(work, 0)->tpage = tex->tpage;
        BLOODDRP_PACK(work, 0)->clut = tex->clut;
    }
    {
        int u, w, v, h;

        u = tex->u;
        w = tex->w;
        v = tex->v;
        h = tex->h;
        BLOODDRP_PACK(work, 1)->u0 = u;
        BLOODDRP_PACK(work, 1)->v0 = v;
        BLOODDRP_PACK(work, 1)->u1 = u + w;
        BLOODDRP_PACK(work, 1)->v1 = v;
        BLOODDRP_PACK(work, 1)->u2 = u;
        BLOODDRP_PACK(work, 1)->v2 = v + h;
        BLOODDRP_PACK(work, 1)->u3 = u + w;
        BLOODDRP_PACK(work, 1)->v3 = v + h;
        BLOODDRP_PACK(work, 1)->tpage = tex->tpage;
        BLOODDRP_PACK(work, 1)->clut = tex->clut;
    }
    BLOODDRP_PACK(work, 0)->tpage = BLOODDRP_PACK(work, 0)->tpage;    // a no-op, as in the original
    BLOODDRP_PACK(work, 1)->tpage = BLOODDRP_PACK(work, 1)->tpage;
    setPolyFT4(BLOODDRP_PACK(work, 0));
    setPolyFT4(BLOODDRP_PACK(work, 1));
    BLOODDRP_PACK(work, 0)->r0 = 128;
    BLOODDRP_PACK(work, 0)->g0 = 128;
    BLOODDRP_PACK(work, 0)->b0 = 128;
    BLOODDRP_PACK(work, 1)->r0 = 128;
    BLOODDRP_PACK(work, 1)->g0 = 128;
    BLOODDRP_PACK(work, 1)->b0 = 128;
    setSemiTrans(BLOODDRP_PACK(work, 0), 1);
    setSemiTrans(BLOODDRP_PACK(work, 1), 1);
    return work;
}

void blooddrp_act(blooddrp_work *work)
{
    int heights[2];
    SVECTOR d;
    SVECTOR rot;

    GM_CurrentMap = work->map;
    if (floor_find(map_from_bits(work->map)->hzd, &work->pos, 1) != 1) {
        heights[0] = 0;
    } else {
        floor_hit_heights(heights);
    }
    work->pos.vy -= work->speed;
    work->speed += work->accel;
    if (work->pos.vy < heights[0]) {
        GV_DestroyActor(&work->head);
    }
    work->verts[0].vx = -(work->size >> 3);
    work->verts[0].vy = -(work->size >> 1);
    work->verts[0].vz = 0;
    work->verts[1].vx = -(work->size >> 3);
    work->verts[1].vy = work->size >> 1;
    work->verts[1].vz = 0;
    work->verts[2].vx = work->size >> 3;
    work->verts[2].vy = -(work->size >> 1);
    work->verts[2].vz = 0;
    work->verts[3].vx = work->size >> 3;
    work->verts[3].vy = work->size >> 1;
    work->verts[3].vz = 0;
    // turned to face the camera
    d.vx = (work->pos.vx - camera_final.v.eye.vx) >> 2;
    d.vy = (work->pos.vy - camera_final.v.eye.vy) >> 2;
    d.vz = (work->pos.vz - camera_final.v.eye.vz) >> 2;
    rot.vx = -ratan2(d.vy, SquareRoot0(d.vx * d.vx + d.vz * d.vz));
    rot.vy = ratan2(d.vx, d.vz);
    rot.vz = 0;
    geom_place(&work->pos, &rot);
    geom_transform(work->verts, work->verts, 4);
}

void blooddrp_die(blooddrp_work *work)
{
    dg_prim *prim;

    prim = work->prim;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
}
