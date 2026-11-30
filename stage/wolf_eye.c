// Wolf's eyes: two red glints (textures "wolf_eye_r" and "wolf_eye_l") following a matrix, shown while a flag is
// set and blinking off now and then.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "prim.h"
#include "chanl.h"
#include "util.h"

typedef struct {
    actor head;
    int map;
    SVECTOR verts[2][4];                // a quad each, about the matrix
    char unknown_64[0xA4 - 0x64];
    dg_prim *prims[2];
    int timer;                          // to the next blink
    MATRIX *follow;
    int *on;
} wolf_eye_work;

extern int GM_CurrentMap;
// In each stage's data:
extern unsigned char wolf_eye_texture_r[];     // "wolf_eye_r"
extern unsigned char wolf_eye_texture_l[];     // "wolf_eye_l"
extern char wolf_eye_file[];                    // "wolf_eye.c"

// Red, drawn by adding (tpage mode 1).
void wolf_eye_packs(POLY_FT4 *pack, int n, dg_texture *tex)
{
    int u;
    int v;
    int w;
    int h;

    while (--n >= 0) {
        setlen(pack, 9);
        setcode(pack, 0x2E);
        setRGB0(pack, 255, 0, 0);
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
        pack->tpage |= 0x20;
        pack++;
    }
}

// Hidden while *on is 0, and for the last 5 frames before each new wait (10 to 137 frames).
void wolf_eye_act(wolf_eye_work *work)
{
    GM_CurrentMap = work->map;
    if (--work->timer < 0) {
        work->timer = rand_below(128) + 10;
    }
    if (*work->on == 0 || work->timer < 5) {
        work->prims[0]->flags |= 0x100;
        work->prims[1]->flags |= 0x100;
    } else {
        work->prims[0]->flags &= ~0x100;
        work->prims[1]->flags &= ~0x100;
    }
}

void wolf_eye_die(wolf_eye_work *work)
{
    dg_prim *prim;

    prim = work->prims[0];
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
    prim = work->prims[1];
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
}

static __inline__ dg_prim *wolf_eye_get_prim(int flags, int n, int chanl, SVECTOR *v, void *extra)
{
    dg_prim *prim;

    prim = prim_make(flags, n, chanl, v, extra);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    return prim;
}

int wolf_eye_init(wolf_eye_work *work, MATRIX *follow, int *on)
{
    dg_texture *tex;
    dg_prim *prim;

    work->follow = follow;
    work->map = GM_CurrentMap;
    GM_CurrentMap = work->map;
    tex = text_get(name_code(wolf_eye_texture_r));
    work->prims[0] = prim = wolf_eye_get_prim(0x1012, 1, 0, work->verts[0], 0);
    if (!prim) {
        return -1;
    }
    prim->ot_offset = 300;
    prim->follow = follow;
    wolf_eye_packs((POLY_FT4 *)prim->packs[0], 1, tex);
    wolf_eye_packs((POLY_FT4 *)prim->packs[1], 1, tex);
    tex = text_get(name_code(wolf_eye_texture_l));
    work->prims[1] = prim = wolf_eye_get_prim(0x1012, 1, 0, work->verts[1], 0);
    if (!prim) {
        return -1;
    }
    prim->ot_offset = 300;
    prim->follow = follow;
    wolf_eye_packs((POLY_FT4 *)prim->packs[0], 1, tex);
    wolf_eye_packs((POLY_FT4 *)prim->packs[1], 1, tex);
    work->verts[0][0].vx = -55;
    work->verts[0][0].vy = 50;
    work->verts[0][0].vz = 160;
    work->verts[0][1].vx = -30;
    work->verts[0][1].vy = 45;
    work->verts[0][1].vz = 170;
    work->verts[0][2].vx = -55;
    work->verts[0][2].vy = 10;
    work->verts[0][2].vz = 160;
    work->verts[0][3].vx = -30;
    work->verts[0][3].vy = 5;
    work->verts[0][3].vz = 170;
    work->verts[1][0].vx = 30;
    work->verts[1][0].vy = 45;
    work->verts[1][0].vz = 170;
    work->verts[1][1].vx = 55;
    work->verts[1][1].vy = 50;
    work->verts[1][1].vz = 160;
    work->verts[1][2].vx = 30;
    work->verts[1][2].vy = 5;
    work->verts[1][2].vz = 170;
    work->verts[1][3].vx = 55;
    work->verts[1][3].vy = 10;
    work->verts[1][3].vz = 160;
    work->on = on;
    work->timer = 0;
    return 0;
}

void *wolf_eye_new(MATRIX *follow, int *on)
{
    wolf_eye_work *work;

    work = actor_new(5, sizeof(wolf_eye_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)wolf_eye_act, (actor_routine)wolf_eye_die, wolf_eye_file);
        if (wolf_eye_init(work, follow, on) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}
