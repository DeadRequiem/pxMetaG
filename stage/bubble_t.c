// Bubble for demo 18: one see-through sprite ("awa_s") rising 29 to 32 a frame and drifting until it is 32 short of
// the surface height, where it leaves a ripple if asked, and ends; it ends at once when the demo's flag is 1.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "prim.h"
#include "chanl.h"
#include "util.h"

typedef struct {
    actor head;
    int map;
    dg_prim *prim;
    RECT size;                          // the sprite's, at random
    SVECTOR pos[1];
    int ripple;
    int surface;                        // the height it rises to
    int *done;                          // the demo's: 1 to end
    int time;                           // frames from the surface to the end
} bubble_t_work;

extern int GM_CurrentMap;
// In each stage's data:
extern unsigned char bubble_t_texture[];        // "awa_s"
extern char bubble_t_file[];                    // "bubble_t.c"

void *ripple_new(MATRIX *place, int size);

// A packet's colour one grey.
void bubble_t_grey(POLY_FT4 *p, int shade)
{
    p->r0 = shade;
    p->g0 = shade;
    p->b0 = shade;
}

static __inline__ dg_prim *bubble_t_get_prim(int flags, int n, int chanl, SVECTOR *v, void *extra)
{
    dg_prim *prim;

    prim = prim_make(flags, n, chanl, v, extra);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    return prim;
}

void bubble_t_set_packs(POLY_FT4 *pack, int n, dg_texture *tex)
{
    int u;
    int v;
    int w;
    int h;

    while (--n >= 0) {
        setlen(pack, 9);
        setcode(pack, 0x2E);
        setRGB0(pack, 80, 80, 80);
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
        pack->tpage |= 0x60;            // a quarter added
        pack++;
    }
}

void bubble_t_update(bubble_t_work *work)
{
    MATRIX m;
    SVECTOR *pos;
    int i;
    int drop;

    for (i = 0, pos = work->pos; i < 1; i++, pos++) {
        if (work->surface - 32 < pos->vy) {
            if (work->ripple) {
                m = prim_identity;
                m.t[0] = pos->vx;
                m.t[1] = work->surface;
                m.t[2] = pos->vz;
                ripple_new(&m, 2000);
            }
            if (--work->time <= 0) {
                GV_DestroyActor(&work->head);
            }
            bubble_t_grey((POLY_FT4 *)work->prim->packs[0] + i, 0);
            bubble_t_grey((POLY_FT4 *)work->prim->packs[1] + i, 0);
        } else {
            pos->vx += rand_around(16);
            drop = rand_below(4) - 32;
            pos->vy -= drop;
            pos->vz += rand_around(16);
        }
    }
}

void bubble_t_act(bubble_t_work *work)
{
    if (*work->done == 1) {
        GV_DestroyActor(&work->head);
    }
    GM_CurrentMap = work->map;
    bubble_t_update(work);
}

void bubble_t_die(bubble_t_work *work)
{
    dg_prim *prim;

    prim = work->prim;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
}

int bubble_t_make_prim(bubble_t_work *work)
{
    dg_prim *prim;
    dg_texture *tex;
    int s;

    s = rand_below(64) + 30;
    work->size.x = s;
    work->size.y = s;
    work->size.w = s / 2;
    work->size.h = s / 2;
    tex = text_get(name_code(bubble_t_texture));
    if (!tex) {
        return -1;
    }
    prim = bubble_t_get_prim(1042, 1, 0, work->pos, &work->size);
    work->prim = prim;
    if (!prim) {
        return -1;
    }
    prim->ot_offset = 0;
    bubble_t_set_packs((POLY_FT4 *)prim->packs[0], 1, tex);
    bubble_t_set_packs((POLY_FT4 *)prim->packs[1], 1, tex);
    return 0;
}

int bubble_t_init(bubble_t_work *work, SVECTOR *pos, int surface, int ripple, int *done)
{
    SVECTOR *p;
    int i;

    work->ripple = ripple;
    work->surface = surface;
    work->time = 1;
    work->done = done;
    work->map = GM_CurrentMap;
    if (bubble_t_make_prim(work) < 0) {
        return -1;
    }
    for (i = 0, p = work->pos; i < 1; i++, p++) {
        p->vx = pos->vx + rand_around(64) * i;
        p->vy = pos->vy + rand_below(32) * i;
        p->vz = pos->vz + rand_around(64) * i;
    }
    return 0;
}

// Demo 18's maker (demoplay.c passes three more arguments, not used); none if pos is above the surface.
void *bubble_t_new(SVECTOR *pos, int surface, int ripple, int *done)
{
    bubble_t_work *work;

    if (surface < pos->vy) {
        return 0;
    }
    work = actor_new(4, sizeof(bubble_t_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)bubble_t_act, (actor_routine)bubble_t_die, bubble_t_file);
        if (bubble_t_init(work, pos, surface, ripple, done) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}
