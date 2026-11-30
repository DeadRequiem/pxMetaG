// A rat in the ducts (s02a and s02b) running route 'r' of the map's collision file to its end: near the player it
// squeaks, stares and dashes; farther off it waits, now and then squeaking and dashing.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "prim.h"
#include "chanl.h"
#include "object.h"
#include "control.h"
#include "map.h"
#include "hzd.h"
#include "light.h"
#include "geom.h"
#include "sound.h"
#include "gcl.h"
#include "util.h"
#include "mark.h"

typedef struct {
    actor head;
    gm_object_full obj;
    MATRIX light[2];
    dg_prim *shadow;
    SVECTOR pos;
    SVECTOR rot;
    int map;
    int time;
    int wag[8];                         // 0, 1, 2, 1, 0, -1, -2, -1: the heading's wag by frame
    int squeak;                         // frames to the next squeak at middle distance
    int dash;                           // frames left of a dash
    int stare;                          // frames left facing the player
    char unknown_18C[4];
    int n_points;
    SVECTOR points[32];
    int next;
    SVECTOR shadow_verts[4];
    MATRIX ahead;                       // its matrix, moved 100 ahead
} ductmous_work;

typedef struct {
    short x, z, y, pad;
} ductmous_point;

// An entry of the collision file, read as a route.
typedef struct {
    short n;
    short unknown_2;
    ductmous_point *points;
} ductmous_route;

extern SVECTOR gamed_player_pos;        // gamed.c's
extern SVECTOR zero_vector;
// In each stage's data:
extern unsigned char ductmous_model[];  // "mouse"
extern unsigned char ductmous_texture[];        // "shadow"
extern char ductmous_file[];            // "ductmous.c"
extern SVECTOR ductmous_shadow_corners[2];  // (48, 0, 96) and (-48, 0, 96)

// The distance from a to b (to within 16).
int ductmous_dist(SVECTOR *a, SVECTOR *b)
{
    int x;
    int y;
    int z;

    x = (a->vx - b->vx) >> 4;
    y = (a->vy - b->vy) >> 4;
    z = (a->vz - b->vz) >> 4;
    return SquareRoot0(x * x + y * y + z * z) << 4;
}

// rot faces from a towards b.
void ductmous_face(SVECTOR *a, SVECTOR *b, SVECTOR *rot)
{
    SVECTOR d;
    int y;

    vec_sub(b, a, &d);
    rot->vy = ratan2(d.vx, d.vz) & 0xFFF;
    y = d.vy;
    d.vy = 0;
    rot->vx = (ratan2(vec_length(&d), y) & 0xFFF) - 1024;
    rot->vz = 0;
}

// The shadow's corners under it, turned with it.
void ductmous_shadow(ductmous_work *work)
{
    SVECTOR pos;
    SVECTOR c[2];
    MATRIX m;

    pos = work->pos;
    m = prim_identity;
    RotMatrixYXZ_gte(&work->rot, &m);
    geom_set_matrix(&m);
    geom_transform(ductmous_shadow_corners, c, 2);
    work->shadow_verts[0].vx = pos.vx + c[0].vx;
    work->shadow_verts[3].vx = pos.vx - c[0].vx;
    work->shadow_verts[0].vz = pos.vz + c[0].vz;
    work->shadow_verts[3].vz = pos.vz - c[0].vz;
    work->shadow_verts[1].vx = pos.vx + c[1].vx;
    work->shadow_verts[2].vx = pos.vx - c[1].vx;
    work->shadow_verts[1].vz = pos.vz + c[1].vz;
    work->shadow_verts[2].vz = pos.vz - c[1].vz;
    work->shadow_verts[0].vy = work->shadow_verts[1].vy = work->shadow_verts[2].vy = work->shadow_verts[3].vy = pos.vy;
}

// A see-through packet of the texture.
void ductmous_shadow_pack(POLY_FT4 *p, dg_texture *tex)
{
    int u;
    int v;
    int w;
    int h;

    setPolyFT4(p);
    setSemiTrans(p, 1);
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

void ductmous_move(ductmous_work *work)
{
    SVECTOR pos;
    SVECTOR next;
    SVECTOR v;
    SVECTOR ahead;
    int dist;
    int speed;

    pos = work->pos;
    next = work->points[work->next];
    work->time++;
    dist = ductmous_dist(&work->pos, &gamed_player_pos);
    ductmous_shadow(work);
    geom_place(&work->pos, &work->rot);
    ReadRotMatrix(&work->ahead);
    ahead.vx = 0;
    ahead.vy = 0;
    ahead.vz = 100;
    geom_transform(&ahead, &ahead, 1);
    work->ahead.t[0] = ahead.vx;
    work->ahead.t[1] = ahead.vy;
    work->ahead.t[2] = ahead.vz;
    speed = 0;
    if (work->pos.vy < -50) {
        speed = 200;
    } else if (work->stare >= 0) {
        if (work->stare == 2) {
            sound_play_at(&work->pos, 29);
        }
        work->stare--;
        ductmous_face(&pos, &gamed_player_pos, &work->rot);
        work->rot.vy -= 512;
        return;
    } else if (work->dash <= 0) {
        if (dist < 2000) {
            sound_play_with(0, 127, 183);
            mark_show_low(&work->ahead, 0);
            work->stare = 40;
            work->dash = rand_below(32) + 25;
        } else if (dist > 4000) {
            if (rand_below(512) != 0) {
                return;
            }
            sound_play_at(&work->pos, 29);
            work->rot.vy += work->wag[work->time % 8] << 5;
            return;
        } else {
            if (--work->squeak >= 0) {
                return;
            }
            sound_play_at(&work->pos, 29);
            work->squeak = rand_below(512) + 256;
            speed = rand_below(8) + 8;
            work->dash = rand_below(4) + 2;
        }
    } else {
        speed = 80;
        work->dash--;
    }
    if (ductmous_dist(&pos, &next) < speed) {
        work->pos = next;
        if (++work->next >= work->n_points) {
            GV_DestroyActor(&work->head);
        }
    } else {
        ductmous_face(&pos, &next, &work->rot);
        v = zero_vector;
        v.vz = speed;
        geom_place(&pos, &work->rot);
        geom_transform(&v, &v, 1);
        work->pos = v;
    }
    work->rot.vy += work->wag[work->time % 8] << 6;
}

void ductmous_act(ductmous_work *work)
{
    GM_CurrentMap = work->map;
    ductmous_move(work);
    geom_place(&work->pos, &work->rot);
    object_act(&work->obj.head);
    DG_GetLightMatrix2(&work->pos, work->light);
}

void ductmous_die(ductmous_work *work)
{
    dg_prim *prim;

    GM_FreeObject(&work->obj.head);
    prim = work->shadow;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
}

static __inline__ dg_prim *ductmous_get_prim(int flags, int n, int chanl, SVECTOR *v, void *extra)
{
    dg_prim *prim;

    prim = prim_make(flags, n, chanl, v, extra);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    return prim;
}

// 'r' the route (0 unless given; a route of 1 to 31 points needed).
int ductmous_init(ductmous_work *work, int name, int map)
{
    unsigned char *opt;
    map_record *rec;
    ductmous_route *route;
    ductmous_point *p;
    dg_prim *prim;
    dg_texture *tex;
    int r;
    int i;

    work->map = map;
    rec = map_from_bits(map);
    opt = GCL_GetOption('r');
    r = 0;
    if (opt) {
        r = parse_int(opt);
    }
    if (rec->hzd->hzm->n_entries < r + 1) {
        r = 0;
    }
    route = (ductmous_route *)&rec->hzd->hzm->entries[r];
    work->n_points = route->n;
    if (work->n_points <= 0) {
        return -1;
    }
    if (work->n_points >= 32) {
        return -1;
    }
    p = route->points;
    for (i = 0; i < work->n_points; i++) {
        work->points[i].vx = p->x;
        work->points[i].vy = p->y;
        work->points[i].vz = p->z;
        p++;
    }
    work->pos = work->points[0];
    GM_InitObject(&work->obj, name_code(ductmous_model), 877, 0);
    GM_ConfigObjectJoint(&work->obj.head);
    GM_ConfigObjectLight(&work->obj.head, work->light);
    work->obj.head.objs->parts[0].ot_offset = 200;
    prim = ductmous_get_prim(18, 1, 0, work->shadow_verts, 0);
    work->shadow = prim;
    if (prim) {
        prim->ot_offset = 500;
    }
    tex = text_get(name_code(ductmous_texture));
    if (!tex) {
        return 0;
    }
    ductmous_shadow_pack((POLY_FT4 *)work->shadow->packs[0], tex);
    ductmous_shadow_pack((POLY_FT4 *)work->shadow->packs[1], tex);
    ((POLY_FT4 *)work->shadow->packs[0])->r0 = 80;
    ((POLY_FT4 *)work->shadow->packs[0])->g0 = 80;
    ((POLY_FT4 *)work->shadow->packs[0])->b0 = 80;
    ((POLY_FT4 *)work->shadow->packs[1])->r0 = 80;
    ((POLY_FT4 *)work->shadow->packs[1])->g0 = 80;
    ((POLY_FT4 *)work->shadow->packs[1])->b0 = 80;
    work->next = 1;
    work->squeak = 0;
    work->wag[0] = 0;
    work->wag[1] = 1;
    work->wag[2] = 2;
    work->wag[3] = 1;
    work->wag[4] = 0;
    work->wag[5] = -1;
    work->wag[6] = -2;
    work->wag[7] = -1;
    work->squeak = rand_below(256) + 128;
    return 0;
}

void *ductmous_new(int name, int map)
{
    ductmous_work *work;

    work = actor_new(5, sizeof(ductmous_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)ductmous_act, (actor_routine)ductmous_die, ductmous_file);
        if (ductmous_init(work, name, map) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}
