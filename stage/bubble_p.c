// Bubbles for demo 19: three see-through sprites ("awa_1" to "awa_3") drifting from a point, pushed along a
// direction, growing, and dimming one after another over the last 30 of their 40 frames.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "prim.h"
#include "chanl.h"
#include "util.h"

typedef struct {
    actor head;
    int map;
    char unknown_24[4];
    dg_prim *prim;
    RECT size;                          // the sprites'
    char unknown_34[16];
    SVECTOR pos[3];
    SVECTOR speed[3];                   // only the first is used (open-items.md)
    int time;                           // frames left
    int scale;                          // in 256ths
    int age;
    int shade;
} bubble_p_work;

extern int GM_CurrentMap;
extern int gv_buffer;
// In each stage's data:
extern unsigned char bubble_p_texture1[];       // "awa_1"
extern unsigned char bubble_p_texture2[];       // "awa_2"
extern unsigned char bubble_p_texture3[];       // "awa_3"
extern char bubble_p_file[];                    // "bubble_p.c"

static __inline__ dg_prim *bubble_p_get_prim(int flags, int n, int chanl, SVECTOR *v, void *extra)
{
    dg_prim *prim;

    prim = prim_make(flags, n, chanl, v, extra);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    return prim;
}

void bubble_p_shade(POLY_FT4 *packs, int shade, int i)
{
    packs += i;
    packs->r0 = shade;
    packs->g0 = shade;
    packs->b0 = shade;
}

void bubble_p_set_pack(POLY_FT4 *pack, dg_texture *tex)
{
    int u;
    int v;
    int w;
    int h;

    setlen(pack, 9);
    setcode(pack, 0x2E);
    setRGB0(pack, 64, 64, 128);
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
    pack->tpage |= 0x60;                // a quarter added
}

void bubble_p_update(bubble_p_work *work)
{
    SVECTOR *pos;
    SVECTOR *speed;
    POLY_FT4 *packs;
    int size;
    int i;
    int v;

    size = ((work->age * work->age) / 2 + 400) * work->scale >> 8;
    pos = work->pos;
    speed = work->speed;
    for (i = 0; i < 3; pos++, i++) {
        speed->vx = speed->vx * 15 / 16;
        speed->vy = speed->vy * 15 / 16;
        speed->vz = speed->vz * 15 / 16;
        pos->vx = pos->vx + speed->vx + rand_around(2);
        pos->vy = pos->vy + speed->vy + (3 - i) * 16 + rand_below(2);
        pos->vz = pos->vz + speed->vz + rand_around(2);
    }
    work->size.x = size >> 1;
    work->size.y = size >> 1;
    work->size.w = size;
    work->size.h = size;
    packs = (POLY_FT4 *)work->prim->packs[gv_buffer];
    if (work->time < 30) {
        v = work->shade + work->time - 20;
        if (v < 0) {
            v = 0;
        } else {
            v >>= 1;
        }
        bubble_p_shade(packs, v, 0);
    }
    if (work->time < 20) {
        v = work->shade + work->time - 10;
        if (v < 0) {
            v = 0;
        } else {
            v >>= 1;
        }
        bubble_p_shade(packs, v, 1);
    }
    if (work->time < 10) {
        work->shade = (work->shade + work->time) >> 1;
        bubble_p_shade(packs, work->shade, 2);
    }
}

void bubble_p_act(bubble_p_work *work)
{
    GM_CurrentMap = work->map;
    work->age++;
    if (--work->time < 0) {
        GV_DestroyActor(&work->head);
    }
    bubble_p_update(work);
}

void bubble_p_die(bubble_p_work *work)
{
    dg_prim *prim;

    prim = work->prim;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
}

int bubble_p_make_prim(bubble_p_work *work)
{
    dg_prim *prim;
    dg_texture *tex;
    POLY_FT4 *pack0;
    POLY_FT4 *pack1;

    prim = bubble_p_get_prim(1042, 3, 0, work->pos, &work->size);
    work->prim = prim;
    if (!prim) {
        return -1;
    }
    pack0 = (POLY_FT4 *)prim->packs[0];
    pack1 = (POLY_FT4 *)prim->packs[1];
    prim->ot_offset = 3000;
    tex = text_get(name_code(bubble_p_texture1));
    if (!tex) {
        return -1;
    }
    bubble_p_set_pack(pack0, tex);
    bubble_p_set_pack(pack1, tex);
    pack0++;
    pack1++;
    tex = text_get(name_code(bubble_p_texture2));
    if (!tex) {
        return -1;
    }
    bubble_p_set_pack(pack0, tex);
    bubble_p_set_pack(pack1, tex);
    pack0++;
    pack1++;
    tex = text_get(name_code(bubble_p_texture3));
    if (!tex) {
        return -1;
    }
    bubble_p_set_pack(pack0, tex);
    bubble_p_set_pack(pack1, tex);
    work->shade = 128;
    return 0;
}

int bubble_p_init(bubble_p_work *work, SVECTOR *pos, SVECTOR *dir, int scale)
{
    SVECTOR d;                          // never read (open-items.md)
    int i;

    work->map = GM_CurrentMap;
    d = *dir;
    d.vx /= 6;
    d.vy /= 6;
    d.vz /= 6;
    work->scale = scale;
    for (i = 0; i < 3; i++) {
        work->pos[i] = *pos;
        work->pos[i].vx += rand_around(256) * work->scale >> 8;
        work->pos[i].vy += rand_around(256) * work->scale >> 8;
        work->pos[i].vz += rand_around(256) * work->scale >> 8;
        work->speed[i].vx = (dir->vx + dir->vx * rand_below(4)) * work->scale >> 8;
        work->speed[i].vy = (dir->vy + dir->vy * rand_below(4)) * work->scale >> 8;
        work->speed[i].vz = (dir->vz + dir->vz * rand_below(4)) * work->scale >> 8;
    }
    work->age = 0;
    if (bubble_p_make_prim(work) < 0) {
        return -1;
    }
    return 0;
}

// Demo 19's maker (demoplay.c passes four more arguments, not used).
void *bubble_p_new(SVECTOR *pos, SVECTOR *dir, int scale)
{
    bubble_p_work *work;

    work = actor_new(4, sizeof(bubble_p_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)bubble_p_act, (actor_routine)bubble_p_die, bubble_p_file);
        work->time = 40;
        if (bubble_p_init(work, pos, dir, scale) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}

// The same for 8 frames; nothing calls it.
void *bubble_p_new_short(SVECTOR *pos, SVECTOR *dir, int scale)
{
    bubble_p_work *work;

    work = actor_new(4, sizeof(bubble_p_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)bubble_p_act, (actor_routine)bubble_p_die, bubble_p_file);
        work->time = 8;
        if (bubble_p_init(work, pos, dir, scale) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}
