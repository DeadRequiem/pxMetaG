// Blood on the walls and floors near a point (s17a and s17ar): five rays from a matrix's place, each within w by h of
// its facing; where one meets the collision within dist, a size-wide square of one of five stains. Chara 71 (demos).
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "prim.h"
#include "chanl.h"
#include "control.h"
#include "map.h"
#include "hzd.h"
#include "line.h"
#include "geom.h"
#include "text.h"
#include "util.h"

typedef struct {
    actor head;
    int map;
    dg_prim *prims[5];
    SVECTOR verts[20];                  // four corners for each
} bloodhzd_work;

extern SVECTOR zero_vector;
// In each stage's data:
extern char bloodhzd_file[];            // "bloodhzd.c"
extern unsigned char bloodhzd_chi_01[]; // "chi_01" to "chi_05", the stains
extern unsigned char bloodhzd_chi_02[];
extern unsigned char bloodhzd_chi_03[];
extern unsigned char bloodhzd_chi_04[];
extern unsigned char bloodhzd_chi_05[];

void matrix_pos_rot(SVECTOR *pos, SVECTOR *rot, MATRIX *m);
void bloodhzd_act(bloodhzd_work *work);
void bloodhzd_die(bloodhzd_work *work);

static __inline__ dg_prim *bloodhzd_get_prim(int flags, int n, int chanl, SVECTOR *v, void *extra)
{
    dg_prim *prim;

    prim = prim_make(flags, n, chanl, v, extra);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    return prim;
}

// The stain by where the ray fell in the w by h spread: the middle ninth, else its quarter. A roll in none of them
// (w or h odd) keeps the last ray's, and the first ray's reads through a null pointer (open-items.md).
// Not built: kept as assembly until it matches (open-items.md).
void *bloodhzd_new(MATRIX *m, int w, int h, int size, int dist)
{
    SVECTOR pos;
    SVECTOR rot;
    SVECTOR turn;
    SVECTOR to;
    bloodhzd_work *work;
    dg_texture *tex;
    hzd_rec *rec;
    hzd_floor *floor;
    int i;
    int u;
    int v;
    int w2;
    int h2;
    int x;

    tex = 0;
    work = actor_new(5, sizeof(bloodhzd_work));
    if (!work) {
        return 0;
    }
    actor_set_routines(&work->head, (actor_routine)bloodhzd_act, (actor_routine)bloodhzd_die, bloodhzd_file);
    work->map = GM_CurrentMap;
    matrix_pos_rot(&pos, &rot, m);
    for (i = 0; i < 5; i++) {
        turn.vx = rand() % w;
        turn.vy = rand() % h;
        work->prims[i] = bloodhzd_get_prim(18, 1, 0, &work->verts[i * 4], 0);
        if (turn.vx / (w / 3) == 1 && turn.vy / (h / 3) == 1) {
            tex = text_get(name_code(bloodhzd_chi_01));
        } else if (turn.vx / (w >> 1) == 0 && turn.vy / (h >> 1) == 0) {
            tex = text_get(name_code(bloodhzd_chi_02));
        } else if (turn.vx / (w >> 1) == 1 && turn.vy / (h >> 1) == 0) {
            tex = text_get(name_code(bloodhzd_chi_03));
        } else if (turn.vx / (w >> 1) == 0 && turn.vy / (h >> 1) == 1) {
            tex = text_get(name_code(bloodhzd_chi_04));
        } else if (turn.vx / (w >> 1) == 1 && turn.vy / (h >> 1) == 1) {
            tex = text_get(name_code(bloodhzd_chi_05));
        }
        // the stain in both buffers' packets, drawn subtractive in cyan, so red
        u = tex->u;
        v = tex->v;
        w2 = tex->w;
        h2 = tex->h;
        ((POLY_FT4 *)work->prims[i]->packs[0])->u0 = u;
        ((POLY_FT4 *)work->prims[i]->packs[0])->v0 = v;
        x = u + w2;
        ((POLY_FT4 *)work->prims[i]->packs[0])->u1 = x;
        ((POLY_FT4 *)work->prims[i]->packs[0])->v1 = v;
        ((POLY_FT4 *)work->prims[i]->packs[0])->u2 = u;
        v += h2;
        ((POLY_FT4 *)work->prims[i]->packs[0])->v2 = v;
        ((POLY_FT4 *)work->prims[i]->packs[0])->u3 = x;
        ((POLY_FT4 *)work->prims[i]->packs[0])->v3 = v;
        ((POLY_FT4 *)work->prims[i]->packs[0])->tpage = tex->tpage;
        ((POLY_FT4 *)work->prims[i]->packs[0])->clut = tex->clut;
        u = tex->u;
        v = tex->v;
        w2 = tex->w;
        h2 = tex->h;
        ((POLY_FT4 *)work->prims[i]->packs[0] + 1)->u0 = u;
        ((POLY_FT4 *)work->prims[i]->packs[0] + 1)->v0 = v;
        x = u + w2;
        ((POLY_FT4 *)work->prims[i]->packs[0] + 1)->u1 = x;
        ((POLY_FT4 *)work->prims[i]->packs[0] + 1)->v1 = v;
        ((POLY_FT4 *)work->prims[i]->packs[0] + 1)->u2 = u;
        v += h2;
        ((POLY_FT4 *)work->prims[i]->packs[0] + 1)->v2 = v;
        ((POLY_FT4 *)work->prims[i]->packs[0] + 1)->u3 = x;
        ((POLY_FT4 *)work->prims[i]->packs[0] + 1)->v3 = v;
        ((POLY_FT4 *)work->prims[i]->packs[0] + 1)->tpage = tex->tpage;
        ((POLY_FT4 *)work->prims[i]->packs[0] + 1)->clut = tex->clut;
        ((POLY_FT4 *)work->prims[i]->packs[0])->tpage |= 0x40;
        ((POLY_FT4 *)work->prims[i]->packs[0] + 1)->tpage |= 0x40;
        setPolyFT4((POLY_FT4 *)work->prims[i]->packs[0]);
        setPolyFT4((POLY_FT4 *)work->prims[i]->packs[0] + 1);
        setRGB0((POLY_FT4 *)work->prims[i]->packs[0], 0, 255, 255);
        setRGB0((POLY_FT4 *)work->prims[i]->packs[0] + 1, 0, 255, 255);
        setSemiTrans((POLY_FT4 *)work->prims[i]->packs[0], 1);
        setSemiTrans((POLY_FT4 *)work->prims[i]->packs[0] + 1, 1);
        // the ray: the facing turned by the roll, less half the spread
        turn.vx = rot.vx + (turn.vx - (w >> 1));
        turn.vy = rot.vy + (turn.vy - (h >> 1));
        turn.vz = rot.vz;
        memset(&to, 0, sizeof(SVECTOR));
        to.vz = dist;
        geom_place(&zero_vector, &turn);
        geom_transform(&to, &to, 1);
        to.vx += pos.vx;
        to.vy += pos.vy;
        to.vz += pos.vz;
        if (!line_test(map_from_bits(work->map)->hzd, &pos, &to, 15, 0)) {
            continue;
        }
        // the surface's normal into to (a wall's record has its top bit set), then its turn into turn
        if ((int)line_hit_rec() < 0) {
            rec = line_hit_rec();
            to.vx = -((rec->z0 - rec->z1) * -rec->h0);
            to.vy = 0;
            to.vz = (rec->x0 - rec->x1) * -rec->h0;
        } else {
            floor = (hzd_floor *)line_hit_rec();
            to.vx = (floor->v[1].y - floor->v[2].y) * (floor->v[0].z - floor->v[1].z) -
                    (floor->v[1].z - floor->v[2].z) * (floor->v[0].y - floor->v[1].y);
            to.vy = (floor->v[1].z - floor->v[2].z) * (floor->v[0].x - floor->v[1].x) -
                    (floor->v[1].x - floor->v[2].x) * (floor->v[0].z - floor->v[1].z);
            to.vz = (floor->v[1].x - floor->v[2].x) * (floor->v[0].y - floor->v[1].y) -
                    (floor->v[1].y - floor->v[2].y) * (floor->v[0].x - floor->v[1].x);
        }
        turn.vx = -ratan2(to.vy, SquareRoot0(to.vx * to.vx + to.vz * to.vz));
        turn.vy = ratan2(to.vx, to.vz);
        turn.vz = 0;
        // the square's corners (v half the size, w2 less it), laid at the hit point
        v = size >> 1;
        w2 = -v;
        work->verts[i * 4].vx = w2;
        work->verts[i * 4].vy = w2;
        work->verts[i * 4 + 1].vx = w2;
        work->verts[i * 4 + 1].vy = v;
        work->verts[i * 4 + 2].vx = v;
        work->verts[i * 4 + 2].vy = w2;
        work->verts[i * 4 + 3].vx = v;
        work->verts[i * 4 + 3].vy = v;
        line_hit_point(&to);
        geom_place(&to, &turn);
        geom_transform(&work->verts[i * 4], &work->verts[i * 4], 4);
    }
    return work;
}

void bloodhzd_act(bloodhzd_work *work)
{
    GM_CurrentMap = work->map;
}

void bloodhzd_die(bloodhzd_work *work)
{
    dg_prim *prim;
    int i;

    for (i = 0; i < 5; i++) {
        prim = work->prims[i];
        if (prim) {
            chanl_dequeue_prim(prim);
            prim_free(prim);
        }
    }
}
