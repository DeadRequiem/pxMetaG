// Maggots ("uji"): 'n' around each of the 'c' centres (turned by 'v'), each a flat see-through quad of the "uji"
// texture that stretches and shrinks, turns at random and now and then crawls on, turning back at the 'r' radius.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "chanl.h"
#include "prim.h"
#include "text.h"
#include "control.h"
#include "map.h"
#include "geom.h"
#include "gcl.h"
#include "util.h"

typedef struct {
    actor head;
    dg_prim *prim;
    SVECTOR verts[64][4];               // each one's corners
    SVECTOR pos[64];
    SVECTOR rot[64];
    char unknown_C24[256];
    int mode;                           // 'm': 1 crawls 2 a step, else 4
    SVECTOR centres[4];                 // 'c'
    SVECTOR turns[4];                   // 'v'
    int radii[4];                       // 'r'
    int n_centres;
    int n;                              // 'n': per centre
    char unknown_D80[8];
    int frame;
    int unknown_D8C;
    int map;
    char unknown_D94[8];
} uji_work;

extern SVECTOR zero_vector;
// In each stage's data:
extern RECT uji_rect;                   // 100, 100, 200, 200
extern unsigned char uji_texture[];     // "uji"
extern char uji_file[];                 // "uji.c"
// The script's next vectors into out, while there are any; how many.
int uji_parse_vectors(unsigned char *opt, SVECTOR *out)
{
    unsigned char *p;
    int n;

    n = 0;
    while ((p = parse_next())) {
        parse_vector(p, (short *)out);
        out++;
        n++;
    }
    return n;
}

// The script's next numbers into out, while there are any; how many.
int uji_parse_ints(unsigned char *opt, int *out)
{
    unsigned char *p;
    int *q;
    int n;

    n = 0;
    q = out;
    while ((p = parse_next())) {
        *q = parse_int(p);
        q++;
        n++;
    }
    return n;
}

// n see-through packets of tex in colour, page mode 3.
void uji_polys(POLY_FT4 *p, int n, dg_texture *tex, SVECTOR *colour)
{
    int u;
    int v;
    int w;
    int h;

    while (--n >= 0) {
        setPolyFT4(p);
        setSemiTrans(p, 1);
        setRGB0(p, colour->vx, colour->vy, colour->vz);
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
        p->tpage |= 0x60;
        p++;
    }
}

void uji_die(uji_work *work)
{
    dg_prim *prim;

    prim = work->prim;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
}

int uji_options(uji_work *work);

static __inline__ dg_prim *uji_get_prim(int flags, int n, int chanl, SVECTOR *v, void *extra)
{
    dg_prim *prim;

    prim = prim_make(flags, n, chanl, v, extra);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    return prim;
}

void uji_act(uji_work *work)
{
    SVECTOR quad[4];
    SVECTOR tmp[4];
    SVECTOR step;
    SVECTOR unused;                     // set, never read
    SVECTOR t;
    int ci;
    int k;
    SVECTOR *pos;
    SVECTOR *rot;
    SVECTOR (*verts)[4];
    SVECTOR *centre;
    SVECTOR *turn;
    int *radius;
    int speed;
    int len;

    GM_CurrentMap = work->map;
    speed = 2;
    work->frame++;
    if (work->mode == 0) {
        speed = 4;
    }
    verts = work->verts;
    pos = work->pos;
    rot = work->rot;
    centre = work->centres;
    radius = work->radii;
    unused.vx = 0;
    unused.vy = 0;
    turn = work->turns;
    for (ci = 0; ci < work->n_centres; ci++, centre++, turn++, radius++) {
        for (k = 0; k < work->n; k++, pos++, verts++, rot++) {
            len = (rsin((work->frame + pos->vx) * 64) >> 10) + 14;
            quad[0].vx = -5;
            quad[0].vy = 0;
            quad[0].vz = len;
            quad[1].vx = 5;
            quad[1].vy = 0;
            quad[1].vz = len;
            quad[2].vx = -5;
            quad[2].vy = 0;
            quad[2].vz = -len;
            quad[3].vx = 5;
            quad[3].vy = 0;
            quad[3].vz = -len;
            switch (rand_below(4)) {
            case 0:
                rot->vy += rand_below(4096) % (speed * 8);
                break;
            case 1:
                rot->vy -= rand_below(4096) % (speed * 8);
                break;
            case 2:
            case 3:
                break;
            }
            // one frame in 16, a step on; turned back instead if it would leave the radius
            if (rand_below(16) == 0) {
                step.vx = 0;
                step.vy = 0;
                step.vz = speed;
                geom_place(&zero_vector, rot);
                geom_transform(&step, &t, 1);
                geom_place(pos, turn);
                geom_transform(&t, &t, 1);
                if (*radius < vec_distance(&t, centre)) {
                    rot->vy += 2048;
                } else {
                    geom_place(&zero_vector, rot);
                    geom_transform(&step, &t, 1);
                    geom_place(pos, turn);
                    geom_transform(&t, pos, 1);
                }
            }
            geom_place(&zero_vector, rot);
            geom_transform(quad, tmp, 4);
            geom_place(pos, turn);
            geom_transform(tmp, *verts, 4);
        }
    }
}

int uji_options(uji_work *work)
{
    unsigned char *opt;

    opt = GCL_GetOption('m');
    if (!opt || (work->mode = parse_int(opt)) >= 2) {
        work->mode = 0;
    }
    opt = GCL_GetOption('c');
    if (opt) {
        work->n_centres = uji_parse_vectors(opt, work->centres);
    } else {
        work->n_centres = 1;
    }
    opt = GCL_GetOption('r');
    if (opt) {
        uji_parse_ints(opt, work->radii);
    }
    opt = GCL_GetOption('v');
    if (opt) {
        uji_parse_vectors(opt, work->turns);
    }
    opt = GCL_GetOption('n');
    if (!opt || (work->n = parse_int(opt)) <= 0) {
        work->n = 1;
    }
    map_from_bits(work->map);           // its result unused
    return 0;
}

int uji_init(uji_work *work, int where)
{
    SVECTOR vec;
    SVECTOR out;
    SVECTOR rot;
    SVECTOR quad[4];
    SVECTOR tmp[4];
    SVECTOR colour;
    dg_prim *prim;
    dg_texture *tex;
    int count;
    int ci;
    int k;
    int idx;

    work->map = where;
    GM_CurrentMap = where;
    uji_options(work);
    quad[0].vx = -5;
    quad[0].vy = 0;
    quad[0].vz = 10;
    quad[1].vx = 5;
    quad[1].vy = 0;
    quad[1].vz = 10;
    quad[2].vx = -5;
    quad[2].vy = 0;
    quad[2].vz = -10;
    quad[3].vx = 5;
    quad[3].vy = 0;
    quad[3].vz = -10;
    rot.vx = 0;
    rot.vz = 0;
    count = work->n_centres * work->n;
    prim = uji_get_prim(18, count, 0, work->verts[0], &uji_rect);
    work->prim = prim;
    if (!prim) {
        return -1;
    }
    prim->ot_offset = 100;
    tex = text_get(name_code(uji_texture));
    if (!tex) {
        return -1;
    }
    colour.vx = 64;
    colour.vy = 64;
    colour.vz = 50;
    uji_polys((POLY_FT4 *)prim->packs[0], count, tex, &colour);
    uji_polys((POLY_FT4 *)prim->packs[1], count, tex, &colour);
    for (ci = 0; ci < work->n_centres; ci++) {
        idx = ci * work->n;
        for (k = 0; k < work->n; k++) {
            // a random place within the centre's radius (open-items.md), turned at random
            vec.vx = 0;
            vec.vy = 0;
            vec.vz = rand_around(4096) % work->radii[ci];
            rot.vy = rand_around(4096);
            geom_place(&zero_vector, &rot);
            geom_transform(&vec, &out, 1);
            geom_place(&work->centres[ci], &work->turns[ci]);
            geom_transform(&out, &work->pos[idx], 1);
            work->rot[idx].vx = 0;
            work->rot[idx].vy = rand_around(4096);
            work->rot[idx].vz = 0;
            geom_place(&zero_vector, &work->rot[idx]);
            geom_transform(quad, tmp, 4);
            geom_place(&work->pos[idx], &work->turns[ci]);
            geom_transform(tmp, work->verts[idx], 4);
            idx++;
        }
    }
    work->frame = 0;
    return 0;
}

void *uji_new(int name, int where)
{
    uji_work *work;

    work = actor_new(4, sizeof(uji_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)uji_act, (actor_routine)uji_die, uji_file);
        if (uji_init(work, where) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}
