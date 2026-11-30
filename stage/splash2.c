// Water splash: 8 additive "awa_3" (foam) drops thrown out at a matrix and falling, fading over 25 frames, with now
// and then a ripple under the first.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "prim.h"
#include "chanl.h"
#include "geom.h"
#include "util.h"

typedef struct {
    actor head;
    int map;
    dg_prim *prim;
    short unknown_28;
    short level;                        // the matrix's y, where ripples start
    int unknown_2C;
    SVECTOR speeds[8];
    SVECTOR verts[8][4];
    short colour[3];
    int time;                           // frames left
    int no_ripple;                      // 1: none
} splash2_work;

extern int GM_CurrentMap;
extern int gv_buffer;
// In each stage's data:
extern short splash2_rect[4];           // 50, 50, 100, 100
extern unsigned char splash2_texture[]; // "awa_3"
extern char splash2_file[];             // "splash2.c"

void *ripple_new(MATRIX *place, int size);

// n drops thrown out at m, each a way at random: its speed (turned by m) and its quad's corners (placed by m).
void splash2_drops(MATRIX *m, SVECTOR *speeds, SVECTOR *verts, int n)
{
    SVECTOR v[4];
    int a;
    int x;
    int z;
    int y;
    int dx;
    int dy;
    int dz;

    geom_set_matrix(m);
    while (--n >= 0) {
        a = rand_below(4096);
        x = rcos(a);
        z = rsin(a);
        y = rand_below(256) + 64;
        x /= y;
        z /= y;
        dx = rand_around(512);
        dy = rand_around(512);
        dz = rand_around(512);
        v[0].vx = x;
        v[0].vy = y;
        v[0].vz = z;
        v[1].vx = x + dx;
        v[1].vy = y + dy;
        v[1].vz = z + dz;
        v[2].vx = x - dx;
        v[2].vy = y - dy;
        v[2].vz = z - dz;
        v[3].vx = x * 4;
        v[3].vy = y * 4;
        v[3].vz = z * 4;
        geom_rotate(v, speeds, 1);
        geom_transform(v, verts, 4);
        speeds++;
        verts += 4;
    }
}

// n packets' colour (c, c, c).
void splash2_set_grey(POLY_FT4 *pack, int n, int c)
{
    while (--n >= 0) {
        setRGB0(pack, c, c, c);
        pack++;
    }
}

// Not built: kept as assembly until it matches (open-items.md).
void splash2_act(splash2_work *work)
{
    short colour[3];
    MATRIX m;
    POLY_FT4 *pack;
    SVECTOR *speed;
    SVECTOR *vert;
    int dx;
    int dy;
    int dz;
    int time;
    int k;
    int i;

    GM_CurrentMap = work->map;
    time = --work->time;
    if (time <= 0) {
        splash2_set_grey((POLY_FT4 *)work->prim->packs[0], 8, 0);
        splash2_set_grey((POLY_FT4 *)work->prim->packs[1], 8, 0);
        GV_DestroyActor(&work->head);
        return;
    }
    k = time * 10;
    pack = (POLY_FT4 *)work->prim->packs[gv_buffer];
    colour[0] = work->colour[0] * k / 256;
    colour[1] = work->colour[1] * k / 256;
    colour[2] = work->colour[2] * k / 256;
    speed = work->speeds;
    vert = work->verts[0];
    for (i = 7; i >= 0; i--) {
        dx = speed->vx;
        dy = speed->vy;
        dz = speed->vz;
        vert->vx += dx;
        vert->vy += dy;
        vert->vz += dz;
        vert++;
        vert->vx += dx;
        vert->vy += dy;
        vert->vz += dz;
        vert++;
        vert->vx += dx;
        vert->vy += dy;
        vert->vz += dz;
        vert++;
        vert->vx += dx;
        vert->vy += dy;
        vert->vz += dz;
        vert++;
        speed->vy -= 7;
        pack->r0 = colour[0];
        pack->g0 = colour[1];
        pack->b0 = colour[2];
        speed++;
        pack++;
    }
    if (work->no_ripple != 1 && rand_below(32) == 0) {
        m = prim_identity;
        m.t[0] = work->verts[0][3].vx;
        m.t[1] = work->level;
        m.t[2] = work->verts[0][3].vz;
        ripple_new(&m, 2048);
    }
}

void splash2_die(splash2_work *work)
{
    dg_prim *prim;

    prim = work->prim;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
}

int splash2_init(splash2_work *work, MATRIX *m, int no_ripple, int r, int g, int b)
{
    dg_prim *prim;
    dg_texture *tex;
    POLY_FT4 *p0;
    POLY_FT4 *p1;
    int i;

    work->map = GM_CurrentMap;
    splash2_drops(m, work->speeds, work->verts[0], 8);
    prim = prim_make(18, 8, 0, work->verts[0], splash2_rect);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    work->prim = prim;
    if (!prim) {
        return -1;
    }
    tex = text_get(name_code(splash2_texture));
    if (!tex) {
        return -1;
    }
    p0 = (POLY_FT4 *)prim->packs[0];
    p1 = (POLY_FT4 *)prim->packs[1];
    for (i = 7; i >= 0; i--) {
        {
            int u;
            int v;
            int w;
            int h;

            setPolyFT4(p0);
            setSemiTrans(p0, 1);
            u = tex->u;
            w = tex->w;
            v = tex->v;
            h = tex->h;
            p0->u0 = u;
            p0->v0 = v;
            p0->u1 = u + w;
            p0->v1 = v;
            p0->u2 = u;
            p0->v2 = v + h;
            p0->u3 = u + w;
            p0->v3 = v + h;
            p0->tpage = tex->tpage;
            p0->clut = tex->clut;
            p0->tpage |= 0x20;
            setRGB0(p0, r, g, b);
        }
        {
            int u;
            int v;
            int w;
            int h;

            setPolyFT4(p1);
            setSemiTrans(p1, 1);
            u = tex->u;
            w = tex->w;
            v = tex->v;
            h = tex->h;
            p1->u0 = u;
            p1->v0 = v;
            p1->u1 = u + w;
            p1->v1 = v;
            p1->u2 = u;
            p1->v2 = v + h;
            p1->u3 = u + w;
            p1->v3 = v + h;
            p1->tpage = tex->tpage;
            p1->clut = tex->clut;
            p1->tpage |= 0x20;
            setRGB0(p1, r, g, b);
        }
        p0++;
        p1++;
    }
    work->colour[0] = r;
    work->colour[1] = g;
    work->colour[2] = b;
    work->time = 25;
    work->level = m->t[1];
    work->no_ripple = no_ripple;
    return 0;
}

void *splash2_new(MATRIX *m, int no_ripple, int r, int g, int b)
{
    splash2_work *work;

    work = actor_new(5, sizeof(splash2_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)splash2_act, (actor_routine)splash2_die, splash2_file);
        if (splash2_init(work, m, no_ripple, r, g, b) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}

// 17 white splashes over a quarter turn about dir, the middle ones thrown highest and farthest.
void splash2_fan(int dir, SVECTOR *pos, int no_ripple)
{
    MATRIX m;
    SVECTOR rot;
    VECTOR scale;
    int i;
    int k;
    int yaw;
    int lift;
    int size;

    i = -8;
    yaw = dir - 512;
    rot.vz = 0;
    for (; i < 9; i++) {
        k = 64 - i * i;
        lift = 300;
        size = 1024;
        rot.vx = k * 6 + (rand_around(32) + lift);
        rot.vy = yaw;
        RotMatrixYXZ_gte(&rot, &m);
        m.t[0] = pos->vx;
        m.t[1] = pos->vy;
        m.t[2] = pos->vz;
        scale.vx = scale.vy = scale.vz = k * 32 + (rand_around(64) + size);
        yaw += 64;
        ScaleMatrix(&m, &scale);
        splash2_new(&m, no_ripple, 255, 255, 255);
    }
}

// The same over a third of a turn about dir's y, larger, without ripples.
void splash2_fan_wide(SVECTOR *dir, SVECTOR *pos)
{
    MATRIX m;
    SVECTOR rot;
    VECTOR scale;
    int i;
    int k;
    int yaw;
    int lift;
    int size;

    i = -8;
    yaw = -640;
    rot.vz = 0;
    for (; i < 9; i++) {
        k = 64 - i * i;
        lift = 300;
        size = 2048;
        rot.vx = k * 6 + (rand_around(32) + lift);
        rot.vy = dir->vy + yaw;
        RotMatrixYXZ_gte(&rot, &m);
        m.t[0] = pos->vx;
        m.t[1] = pos->vy;
        m.t[2] = pos->vz;
        scale.vx = scale.vy = scale.vz = k * 32 + (rand_around(64) + size);
        yaw += 80;
        ScaleMatrix(&m, &scale);
        splash2_new(&m, 1, 255, 255, 255);
    }
}

// 33 smaller green splashes all round from dir.
void splash2_ring(int dir, SVECTOR *pos, int no_ripple)
{
    MATRIX m;
    SVECTOR rot;
    VECTOR scale;
    int i;
    int k;
    int yaw;
    int lift;
    int size;

    i = -16;
    yaw = dir - 2048;
    rot.vz = 0;
    for (; i < 17; i++) {
        k = 64 - i * i / 4;
        lift = 300;
        size = 512;
        rot.vx = k * 6 + (rand_around(32) + lift);
        rot.vy = yaw;
        RotMatrixYXZ_gte(&rot, &m);
        m.t[0] = pos->vx;
        m.t[1] = pos->vy;
        m.t[2] = pos->vz;
        scale.vx = scale.vy = scale.vz = k * 16 + (rand_around(64) + size);
        yaw += 128;
        ScaleMatrix(&m, &scale);
        splash2_new(&m, no_ripple, 128, 255, 128);
    }
}
