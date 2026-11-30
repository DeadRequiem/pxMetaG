// spark2.c's sparks over 8 frames (s17a, s17ar; made by mgrex.c): 32 lines turned up to 256 either way and 64 to
// 575 long, with the sound at the start; with no more than 8 frames the light is never added.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "chanl.h"
#include "prim.h"
#include "control.h"
#include "geom.h"
#include "light.h"
#include "sound.h"
#include "util.h"

// A packet: its draw mode (added to the screen), then a see-through line.
typedef struct {
    unsigned long tag;
    unsigned long mode;
    unsigned char r0, g0, b0, code;
    short x0, y0;
    short x1, y1;
} spark2l_pack;

typedef struct {
    actor head;
    int map;
    dg_prim *prim;
    MATRIX m;                           // the lines' place, falling 16 a frame
    SVECTOR vel[32];
    SVECTOR lines[64];                  // each spark's head and tail
    SVECTOR light;
    char unknown_350[0x390 - 0x350];
    SVECTOR pos;                        // the sound's place
    int time;
} spark2l_work;

extern int gv_buffer;
extern SVECTOR zero_vector;
// In each stage's data:
extern SVECTOR spark2l_light;               // 0, 0, 500: the light's place from the matrix
extern char spark2l_file[];                 // "spark2l.c"

static __inline__ dg_prim *spark2l_get_prim(int flags, int n, int chanl, SVECTOR *v, void *extra)
{
    dg_prim *prim;

    prim = prim_make(flags, n, chanl, v, extra);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    return prim;
}

// n directions in the scratchpad from 0x30 (a matrix and two vectors before them): turned at random up to 256
// either way about x and y, 64 to 575 long.
void spark2l_make_dirs(int n)
{
    MATRIX *m;
    SVECTOR *v;
    SVECTOR *rot;
    SVECTOR *out;

    rot = (SVECTOR *)getScratchAddr(10);
    v = (SVECTOR *)getScratchAddr(8);
    out = (SVECTOR *)getScratchAddr(12);
    *v = zero_vector;
    rot->vz = 0;
    m = (MATRIX *)getScratchAddr(0);
    while (--n >= 0) {
        rot->vx = rand_around(256);
        rot->vy = rand_around(256);
        RotMatrixYXZ_gte(rot, m);
        geom_set_matrix(m);
        v->vz = rand_below(512) + 64;
        geom_rotate(v, out, 1);
        out++;
    }
}

// The directions turned by m: each spark's velocity and line (the tail at a quarter).
void spark2l_place(SVECTOR *vel, SVECTOR *lines, MATRIX *m, int n)
{
    SVECTOR *dir;
    int x;
    int y;
    int z;

    dir = (SVECTOR *)getScratchAddr(12);
    geom_set_matrix(m);
    geom_rotate((SVECTOR *)getScratchAddr(12), (SVECTOR *)getScratchAddr(12), n);
    while (--n >= 0) {
        x = dir->vx;
        y = dir->vy;
        z = dir->vz;
        vel->vx = x;
        vel->vy = y;
        vel->vz = z;
        lines[0].vx = x;
        lines[0].vy = y;
        lines[0].vz = z;
        lines[1].vx = x / 4;
        lines[1].vy = y / 4;
        lines[1].vz = z / 4;
        lines += 2;
        vel++;
        dir++;
    }
}

// A frame on: each line's tail where its head was, the head moved, and the velocity a quarter slower with 3 of fall.
void spark2l_move(SVECTOR *vel, SVECTOR *lines, int n)
{
    int x;
    int y;
    int z;

    while (--n >= 0) {
        x = vel->vx;
        y = vel->vy;
        z = vel->vz;
        lines[1] = lines[0];
        lines[0].vx += x;
        lines[0].vy += y;
        lines[0].vz += z;
        vel->vx = x - x / 4;
        vel->vy = y - y / 4 - 3;
        vel->vz = z - z / 4;
        lines += 2;
        vel++;
    }
}

void spark2l_init_packs(spark2l_pack *pack, int n)
{

    while (--n >= 0) {
        pack->tag = 0x4000000;
        pack->mode = 0xE1000220;
        *(unsigned long *)&pack->r0 = 0x428080FF;
        pack++;
    }
}

// Red at shade, green and blue at half.
void spark2l_shade(spark2l_pack *pack, int n, int shade)
{

    while (--n >= 0) {
        pack->r0 = shade;
        pack->g0 = shade / 2;
        pack->b0 = shade / 2;
        pack++;
    }
}

void spark2l_act(spark2l_work *work)
{
    int time;
    int left;
    int shade;                          // then the light's level
    dg_prim *prim;

    GM_CurrentMap = work->map;
    if (work->time == 8) {
        sound_play_at(&work->pos, 59);
    }
    time = work->time;
    left = time - 1;
    work->time = left;
    if (left <= 0) {
        GV_DestroyActor(&work->head);
        return;
    }
    spark2l_move(work->vel, work->lines, 32);
    shade = left * 16 + 50;
    prim = work->prim;
    if (shade > 255) {
        shade = 255;
    }
    spark2l_shade((spark2l_pack *)prim->packs[gv_buffer], 32, shade);
    shade = (time - 29) * 512;
    if (shade > 0) {
        light_add(&work->light, shade, 1000);
    }
    work->m.t[1] -= 16;
    geom_set_matrix(&work->m);
    geom_read_matrix_2(&prim->world);
}

void spark2l_die(spark2l_work *work)
{
    dg_prim *prim;

    prim = work->prim;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
}

int spark2l_init(spark2l_work *work, MATRIX *m)
{
    dg_prim *prim;
    SVECTOR v;

    work->map = GM_CurrentMap;
    spark2l_make_dirs(32);
    spark2l_place(work->vel, work->lines, m, 32);
    prim_set_kind(20, 2, 12, 4);
    prim = spark2l_get_prim(23, 32, 0, work->lines, 0);
    work->prim = prim;
    if (!prim) {
        return -1;
    }
    geom_set_matrix(m);
    geom_read_matrix_2(&prim->world);
    v = spark2l_light;
    geom_transform(&v, &work->light, 1);
    spark2l_init_packs((spark2l_pack *)prim->packs[0], 32);
    spark2l_init_packs((spark2l_pack *)prim->packs[1], 32);
    work->m = prim_identity;
    work->m.t[0] = m->t[0];
    work->m.t[1] = m->t[1];
    work->m.t[2] = m->t[2];
    work->pos.vx = m->t[0];
    work->pos.vy = m->t[1];
    work->pos.vz = m->t[2];
    work->time = 8;
    return 0;
}

void *spark2l_new(MATRIX *m)
{
    spark2l_work *work;

    work = actor_new(5, sizeof(spark2l_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)spark2l_act, (actor_routine)spark2l_die, spark2l_file);
        if (spark2l_init(work, m) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}
