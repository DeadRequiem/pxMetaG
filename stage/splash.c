// Splash: 16 additive "blood_1" drops thrown out at a matrix and falling, blue-green, fading over 16 frames.
#include "sdk.h"
#include "actor.h"
#include "control.h"
#include "dg.h"
#include "prim.h"
#include "chanl.h"
#include "geom.h"
#include "util.h"

typedef struct {
    actor head;
    int map;
    dg_prim *prim;
    SVECTOR speeds[16];
    SVECTOR verts[16][4];
    int time;                           // frames left
} splash_work;

extern int gv_buffer;
// In each stage's data:
extern short splash_rect[4];            // 50, 50, 100, 100
extern unsigned char splash_texture[];  // "blood_1"
extern char splash_file[];              // "splash.c"

// n drops thrown out at m, each a way at random: its speed (turned by m) and its quad's corners (placed by m).
void splash_drops(MATRIX *m, SVECTOR *speeds, SVECTOR *verts, int n)
{
    MATRIX mat;
    SVECTOR v[4];
    int a;
    int x;
    int z;
    int y;
    int dx;
    int dy;
    int dz;

    mat = *m;
    geom_set_matrix(&mat);
    while (--n >= 0) {
        a = rand_below(4096);
        x = rcos(a);
        z = rsin(a);
        y = rand_below(512) + 64;
        x /= y;
        z /= y;
        v[0].vx = x;
        v[0].vy = y;
        v[0].vz = z;
        v[3].vx = x * 8;
        v[3].vy = y * 8;
        v[3].vz = z * 8;
        dx = rand_around(512);
        dy = rand_below(512) + 256;
        dz = rand_around(512);
        v[1].vx = x + dx;
        v[1].vy = y + dy;
        v[1].vz = z + dz;
        v[2].vx = x - dx;
        v[2].vy = y + dy;
        v[2].vz = z - dz;
        geom_rotate(v, speeds, 1);
        geom_transform(v, verts, 4);
        speeds++;
        verts += 4;
    }
}

// The n drops a frame on: each one's four corners moved by its speed, which falls by 11.
void splash_fall(SVECTOR *speeds, SVECTOR *verts, int n)
{
    int x;
    int y;
    int z;

    while (--n >= 0) {
        x = speeds->vx;
        y = speeds->vy;
        z = speeds->vz;
        verts[0].vx += x;
        verts[0].vy += y;
        verts[0].vz += z;
        verts[3].vx += x;
        verts[3].vy += y;
        verts[3].vz += z;
        verts[1].vx += x;
        verts[1].vy += y;
        verts[1].vz += z;
        verts[2].vx += x;
        verts[2].vy += y;
        verts[2].vz += z;
        verts += 4;
        speeds->vx = x;
        speeds->vy = y - 11;
        speeds->vz = z;
        speeds++;
    }
}

void splash_set_packs(POLY_FT4 *pack, int n, dg_texture *tex, int colour)
{
    int u;
    int v;
    int w;
    int h;

    while (--n >= 0) {
        setPolyFT4(pack);
        setSemiTrans(pack, 1);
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
        setRGB0(pack, colour / 2, colour, colour);
        pack++;
    }
}

void splash_set_colour(POLY_FT4 *pack, int n, int colour)
{
    while (--n >= 0) {
        setRGB0(pack, colour / 2, colour, colour);
        pack++;
    }
}

void splash_act(splash_work *work)
{
    int time;

    GM_CurrentMap = work->map;
    time = --work->time;
    if (time <= 0) {
        GV_DestroyActor(&work->head);
        return;
    }
    splash_fall(work->speeds, work->verts[0], 16);
    splash_set_colour((POLY_FT4 *)work->prim->packs[gv_buffer], 16, time * 16);
}

void splash_die(splash_work *work)
{
    dg_prim *prim;

    prim = work->prim;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
}

int splash_init(splash_work *work, MATRIX *m, int colour)
{
    dg_prim *prim;
    dg_texture *tex;

    work->map = GM_CurrentMap;
    splash_drops(m, work->speeds, work->verts[0], 16);
    prim = prim_make(18, 16, 0, work->verts[0], splash_rect);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    work->prim = prim;
    if (!prim) {
        return -1;
    }
    tex = text_get(name_code(splash_texture));
    if (!tex) {
        return -1;
    }
    splash_set_packs((POLY_FT4 *)prim->packs[0], 16, tex, colour);
    splash_set_packs((POLY_FT4 *)prim->packs[1], 16, tex, colour);
    work->time = 16;
    return 0;
}

void *splash_new(MATRIX *m, int colour)
{
    splash_work *work;

    work = actor_new(5, sizeof(splash_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)splash_act, (actor_routine)splash_die, splash_file);
        if (splash_init(work, m, colour) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}
