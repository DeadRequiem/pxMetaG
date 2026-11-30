// Glass: a pane between two walls in the map's collision; a hit of kind 1 cracks it further, the third or one of
// kind 2 shatters it ('n' pieces, on the front or back side by the hit's push) and runs 'e'.
#include "sdk.h"
#include "gte.h"
#include "actor.h"
#include "dg.h"
#include "prim.h"
#include "chanl.h"
#include "target.h"
#include "hzd.h"
#include "map.h"
#include "geom.h"
#include "matrix.h"
#include "sound.h"
#include "gcl.h"
#include "error.h"
#include "util.h"
#include "stageutil.h"

typedef struct {
    actor head;
    MATRIX m;
    dg_prim *prim;
    dg_texture *tex;
    SVECTOR verts[8];
    target *target;
    SVECTOR pos;
    SVECTOR rot;
    SVECTOR size;
    short front;                        // the floor in front, in the pane's frame: -'f' (the drop, else its height)
    short back;                         // the floor behind: -'b' (else the same)
    int pieces;
    int map;
    int life;
    short has_walls;
    hzd_handler *hzd;
    hzd_rec walls[2];
    int proc;
} glass_work;

extern int GM_CurrentMap;
extern SVECTOR zero_vector;
// In each stage's data:
extern unsigned char glass_texture[];   // "glass"
extern char glass_file[];               // "glass.c"

int GM_PushTarget(target *self);        // target.c's


// In gsplash.c:
void *gsplash_new(MATRIX *m, SVECTOR *size, short floor, short n);

// The two halves of the pane, from column crack of the texture's three.
void glass_packs(POLY_FT4 *p, dg_texture *tex, int crack)
{
    int w1;
    int u1;
    int v1;
    int h1;
    int w2;
    int u2;
    int v2;
    int h2;

    setPolyFT4(p);
    setSemiTrans(p, 1);
    setRGB0(p, 128, 128, 128);
    w1 = tex->w + 1;
    u1 = tex->u;
    p->u0 = p->u2 = u1 + w1 * crack / 3;
    p->u1 = p->u3 = u1 + w1 * (crack + 1) / 3 - 1;
    h1 = tex->h + 1;
    v1 = tex->v;
    p->v0 = p->v1 = v1;
    p->v2 = p->v3 = v1 + (h1 >> 1) - 1;
    p->tpage = tex->tpage;
    p->clut = tex->clut;
    p++;
    setPolyFT4(p);
    setSemiTrans(p, 1);
    setRGB0(p, 128, 128, 128);
    w2 = tex->w + 1;
    u2 = tex->u;
    p->u0 = p->u2 = u2 + w2 * crack / 3;
    p->u1 = p->u3 = u2 + w2 * (crack + 1) / 3 - 1;
    h2 = tex->h + 1;
    v2 = tex->v;
    p->v0 = p->v1 = v2 + h2 / 2;
    p->v2 = p->v3 = v2 + h2 - 1;
    p->tpage = tex->tpage;
    p->clut = tex->clut;
}

void glass_act(glass_work *work)
{
    MATRIX m;
    SVECTOR v;
    target *t;
    int hit;
    int crack;

    t = work->target;
    GM_CurrentMap = work->map;
    if (t->damaged & 4) {
        t->damaged &= ~4;
        hit = 0;
        switch (t->hit_kind) {
        case 1:
            work->life--;
            hit = 1;
            break;
        case 2:
            work->life = 0;
            hit = 1;
            break;
        }
        if (hit) {
            if (work->life <= 0) {
                sound_play_at(&work->pos, 63);
                matrix_transpose(&work->m, &m);
                gte_SetRotMatrix(&m);
                gte_ldv0(&t->hit_push);
                gte_rtv0();
                gte_stsv(&v);
                if (v.vz > 0) {
                    gsplash_new(&work->m, &work->size, work->front, work->pieces);
                } else {
                    m = work->m;
                    RotMatrixY(2048, &m);
                    gsplash_new(&m, &work->size, work->back, work->pieces);
                }
                if (work->proc) {
                    GCL_ExecProc(work->proc, 0);
                }
                hzd_clear_placed(2, &work->walls[0], 0, 0);
                GV_DestroyActor(&work->head);
                return;
            }
            sound_play_at(&work->pos, 62);
            crack = 3 - work->life;
            glass_packs((POLY_FT4 *)work->prim->packs[0], work->tex, crack);
            glass_packs((POLY_FT4 *)work->prim->packs[1], work->tex, crack);
        }
    }
    GM_MoveTarget(t, &work->pos);
    GM_PushTarget(t);
    t->damaged &= ~8;
}

void glass_die(glass_work *work)
{
    dg_prim *prim;

    if (work->has_walls) {
        hzd_remove_wall(work->hzd, &work->walls[0]);
        hzd_remove_wall(work->hzd, &work->walls[1]);
    }
    GM_FreeTarget(work->target);
    prim = work->prim;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
}

void glass_make_target(glass_work *work, SVECTOR *size)
{
    target *t;

    work->target = t = target_alloc();
    if (!t) {
        assertion_failed(glass_file, 203);
    }
    target_set(t, 20, 0, size);
    target_set_weapon(t, 1, -1, 0, 0, &zero_vector);
}

static __inline__ dg_prim *glass_get_prim(int flags, int n, int chanl, SVECTOR *v, void *extra)
{
    dg_prim *prim;

    prim = prim_make(flags, n, chanl, v, extra);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    return prim;
}

int glass_init(glass_work *work, int name, int map)
{
    SVECTOR size;
    SVECTOR a;
    SVECTOR b;
    dg_prim *prim;
    dg_texture *tex;
    int depth;
    int x;
    int y;
    int z;
    int flags;
    int w;
    int h;

    GM_CurrentMap = map;
    option_vector0('p', &work->pos);
    option_vector0('d', &work->rot);
    option_vector0('s', &size);
    work->size = size;
    work->front = -option_int('f', work->pos.vy);
    work->back = -option_int('b', -work->front);
    work->pieces = option_int('n', 64);
    work->proc = option_int0('e');
    depth = option_int('w', 125);
    flags = option_int('z', 180);
    flags &= ~4;
    work->prim = prim = glass_get_prim(18, 2, 0, work->verts, 0);
    if (!prim) {
        return -1;
    }
    work->tex = tex = text_get(name_code(glass_texture));
    if (!tex) {
        return -1;
    }
    RotMatrix(&work->rot, &work->m);
    work->m.t[0] = work->pos.vx;
    work->m.t[1] = work->pos.vy;
    work->m.t[2] = work->pos.vz;
    geom_set_matrix(&work->m);
    geom_read_matrix_2(&prim->world);
    glass_packs((POLY_FT4 *)work->prim->packs[0], tex, 0);
    glass_packs((POLY_FT4 *)work->prim->packs[1], tex, 0);
    w = work->size.vx;
    h = work->size.vy;
    work->verts[0].vx = -w;
    work->verts[0].vy = h;
    work->verts[0].vz = 0;
    work->verts[1].vx = w;
    work->verts[1].vy = h;
    work->verts[1].vz = 0;
    work->verts[2].vx = -w;
    work->verts[2].vy = 0;
    work->verts[2].vz = 0;
    work->verts[3].vx = w;
    work->verts[3].vy = 0;
    work->verts[3].vz = 0;
    work->verts[4].vx = -w;
    work->verts[4].vy = 0;
    work->verts[4].vz = 0;
    work->verts[5].vx = w;
    work->verts[5].vy = 0;
    work->verts[5].vz = 0;
    work->verts[6].vx = -w;
    work->verts[6].vy = -h;
    work->verts[6].vz = 0;
    work->verts[7].vx = w;
    work->verts[7].vy = -h;
    work->verts[7].vz = 0;
    // The target: the size turned into the world, each way at least 150.
    geom_rotate(&work->size, &size, 1);
    x = size.vx;
    y = size.vy;
    z = size.vz;
    if (x < 0) {
        x = -x;
    }
    if (y < 0) {
        y = -y;
    }
    if (z < 0) {
        z = -z;
    }
    size.vx = x;
    size.vy = y;
    size.vz = z;
    if (size.vx < 150) {
        size.vx = 150;
    }
    if (size.vy < 150) {
        size.vy = 150;
    }
    if (size.vz < 150) {
        size.vz = 150;
    }
    glass_make_target(work, &size);
    a = work->verts[1];
    b = work->verts[6];
    a.vz += depth;
    b.vz += depth;
    hzd_wall_between(&work->walls[0], &work->m, &a, &b);
    hzd_wall_round(&work->walls[0]);
    a = work->verts[1];
    b = work->verts[6];
    a.vz -= depth;
    b.vz -= depth;
    hzd_wall_between(&work->walls[1], &work->m, &a, &b);
    hzd_wall_round(&work->walls[1]);
    work->hzd = map_from_bits(map)->hzd;
    hzd_add_wall(work->hzd, &work->walls[0], flags);
    hzd_add_wall(work->hzd, &work->walls[1], flags);
    work->has_walls = 1;
    return 0;
}

void *glass_new(int name, int map)
{
    glass_work *work;

    work = actor_new(5, sizeof(glass_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)glass_act, (actor_routine)glass_die, glass_file);
        if (glass_init(work, name, map) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        work->life = 3;
        work->map = map;
    }
    return work;
}
