// The chaff grenade (0x80079250-0x80079D24): 64 specks thrown out from the blast, falling and slowing for 60 frames,
// then spiralling down in front of the camera, 300 frames in all, the last 64 put out one a frame; GM_GameStatus 0x1
// and a sound while it lasts. Another chaff while one is on only starts its time again.

#include "sdk.h"
#include "actor.h"
#include "camera.h"
#include "chanl.h"
#include "control.h"
#include "dg.h"
#include "gamed.h"
#include "geom.h"
#include "gvd.h"
#include "mts_new.h"
#include "prim.h"
#include "sound.h"
#include "util.h"
#include "chafgrnd.h"

typedef struct {
    actor head;
    int map;
    int spread;                         // 1 once the specks are held before the camera
    int spread_at;                      // the time left when that starts
    SVECTOR pos;
    SVECTOR moves[2][64];               // two sets, taken by turns (the time's parity)
    SVECTOR points[2][64];
    SVECTOR verts[64];
    dg_prim *prim;
    int next;                           // the time at which the next speck is put out
    int dead;                           // 1 when the set-up failed: nothing moves or is drawn
    unsigned char gone[64];             // put out: drawn at the camera's eye
    MATRIX world;                       // the primitive's, once spread (identity)
} chaff_work;

extern int chaff_reset;                 // set by a second chaff: all specks back
extern int chaff_tick;                  // the vertical blank of the last sound
extern int chaff_time;                  // frames left
extern int GM_GameStatus;               // gamed.c's
extern int map_shown;
extern SVECTOR noise_pos;
extern SVECTOR zero_vector;

void explosion_small(SVECTOR *pos);     // explosion.c's

// 64 tiles of one or two pixels each way.
void chaff_init_polys(TILE *p)
{
    int i, w, h;

    for (i = 64; i > 0; i--) {
        setlen(p, 3);
        setcode(p, 0x60);
        w = rand_below(2) + 1;
        h = rand_below(2) + 1;
        p->w = w;
        p->h = h;
        p++;
    }
}

// The tiles yellow.
void chaff_colour(TILE *p)
{
    int i;

    for (i = 64; i > 0; i--) {
        p->r0 = 255;
        p->g0 = 255;
        p->b0 = 0;
        p++;
    }
}

// The turn that looks from eye to at.
void chaff_aim(SVECTOR *eye, SVECTOR *at, SVECTOR *rot)
{
    SVECTOR d;
    int y, r;

    vec_sub(at, eye, &d);
    rot->vy = ratan2(d.vx, d.vz) & 0xFFF;
    y = d.vy;
    d.vy = 0;
    r = ratan2(vec_length(&d), y) & 0xFFF;
    rot->vx = r - 1024;
    if (rot->vx < 0) {
        rot->vx = r + 3072;
    }
    rot->vz = 0;
}

// Ended by message 0x3223 to name_code('effect'), at the end of the time, or (after this frame) while
// GM_GameStatus is negative; a sound (58) every 49 vertical blanks. Before spread_at the specks fall and
// slow by an eighth; from it each is thrown again within 4096 of a point 2000 before the camera when off
// screen (or 1 in 64) and spirals down. The original keeps work + i in the reset loop as a walking pointer;
// here the loop pass finds it not worth it (docs/open-items.md).
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
void chaff_act(chaff_work *work)
{
    SVECTOR unused;
    SVECTOR rot;
    SVECTOR *moves, *points, *verts;
    int i, k, spread, a, s;

    if (GM_CheckMessage(work, name_code("effect"), 0x3223)) {
        GV_DestroyActor(&work->head);
        return;
    }
    if (GM_GameStatus < 0) {
        GV_DestroyActor(&work->head);
    }
    GM_GameStatus |= 1;
    GM_CurrentMap = map_shown;
    work->prim->groups = map_shown;
    if (chaff_reset == 1) {
        chaff_reset = 0;
        work->next = 64;
        for (i = 63; i >= 0; i--) {
            work->gone[i] = 0;
        }
    }
    if (--chaff_time < 0) {
        GM_GameStatus &= ~1;
        GV_DestroyActor(&work->head);
        return;
    }
    if (mts_get_vbl_count() - chaff_tick >= 49) {
        chaff_tick = mts_get_vbl_count();
        sound_play_with(0, 63, 58);
    }
    if (work->dead == 1) {
        return;
    }
    verts = work->verts;
    unused.vz = 0;
    k = chaff_time % 2;
    moves = work->moves[k];
    points = work->points[k];
    geom_mark_visible(points, 64);
    spread = 0;
    if (chaff_time < work->spread_at || work->spread == 1) {
        work->spread = 1;
        chaff_aim(&camera_final.v.eye, &camera_final.v.target, &rot);
        ((SVECTOR *)0x1F800000)->vx = 0;
        ((SVECTOR *)0x1F800000)->vy = 0;
        ((SVECTOR *)0x1F800000)->vz = 2000;
        geom_place(&camera_final.v.eye, &rot);
        geom_transform((SVECTOR *)0x1F800000, (SVECTOR *)0x1F800000, 1);
        spread = 1;
        work->prim->follow = &work->world;
    }
    if (chaff_time == work->next) {
        work->next = chaff_time - 1;
        work->gone[work->next] = 1;
    }
    for (i = 0; i < 64; i++, moves++, points++, verts++) {
        if (work->gone[i]) {
            *verts = camera_final.v.eye;
        } else {
            if (spread) {
                if (points->pad != 1 || rand_below(64) == 0) {
                    points->vx = ((SVECTOR *)0x1F800000)->vx + rand_around(4096);
                    points->vy = ((SVECTOR *)0x1F800000)->vy + rand_around(4096);
                    points->vz = ((SVECTOR *)0x1F800000)->vz + rand_around(4096);
                }
                a = gv_frame_count + i * 16;
                if (i > 32) {
                    points->vx -= rsin(a << 6) / 128;
                    points->vy -= 15;
                    points->vz -= rcos(a << 6) / 128;
                } else {
                    points->vx += rsin(a << 6) / 128;
                    points->vy -= 15;
                    points->vz -= rcos(a << 6) / 128;
                }
            } else {
                moves->vx = moves->vx * 7 >> 3;
                moves->vy -= 5;
                moves->vz = moves->vz * 7 >> 3;
                points->vx += moves->vx;
                points->vy += moves->vy;
                points->vz += moves->vz;
            }
            *verts = *points;
        }
    }
    chaff_colour((TILE *)work->prim->packs[gv_buffer]);
}

// Two sets of moves, each up to 1,123 long in a random direction turned 256 to 767 up; a primitive of kind 9
// (tiles, flag 0x400) on the points in the current maps; 300 frames.
int chaff_init(chaff_work *work, MATRIX *m)
{
    SVECTOR v;
    SVECTOR rot;
    dg_prim *prim;
    int i, k, t, map;

    chaff_time = 300;
    t = mts_get_vbl_count();
    work->next = 64;
    work->spread = 0;
    work->spread_at = chaff_time - 60;
    map = GM_CurrentMap;
    work->map = map;
    work->pos.vx = m->t[0];
    work->pos.vy = m->t[1];
    work->pos.vz = m->t[2];
    chaff_tick = t;
    GM_CurrentMap = map;
    v.vx = 0;
    v.vy = 0;
    rot.vz = 0;
    prim = prim_make(1033, 64, 0, work->verts, 0);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    work->prim = prim;
    if (!prim) {
        return -1;
    }
    chaff_init_polys((TILE *)prim->packs[0]);
    chaff_init_polys((TILE *)prim->packs[1]);
    work->world = prim_identity;
    for (i = 0; i < 64; i++) {
        for (k = 0; k < 2; k++) {
            v.vz = rand_below(1024) + 100;
            rot.vx = -rand_below(512) - 256;
            rot.vy = rand_below(4096);
            geom_place(&zero_vector, &rot);
            geom_transform(&v, &work->moves[k][i], 1);
            work->points[k][i] = work->pos;
        }
        work->gone[i] = 0;
    }
    return 0;
}

// GM_GameStatus 0x1 cleared; the primitive freed.
void chaff_die(chaff_work *work)
{
    dg_prim *prim;

    GM_GameStatus &= ~1;
    prim = work->prim;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
}

// A noise unless a louder or longer one is on.
static __inline__ void chaff_noise(int level, int frames, SVECTOR *pos)
{
    if (level < gamed_noise_level) {
        return;
    }
    if (level == gamed_noise_level && frames < gamed_noise_frames) {
        return;
    }
    gamed_noise_level = level;
    gamed_noise_frames = frames;
    noise_pos = *pos;
}

// Level 5. A small explosion at m's place; while a chaff is on only its time started again (chaff_reset);
// sound 66 and a noise (100, 32 frames) either way. Returns the actor, or 0.
void *chaff_new(MATRIX *m)
{
    SVECTOR pos;
    chaff_work *work;
    int map;

    pos.vx = m->t[0];
    pos.vy = m->t[1];
    pos.vz = m->t[2];
    map = GM_CurrentMap;
    GM_CurrentMap = map;
    explosion_small(&pos);
    if (GM_GameStatus & 1) {
        chaff_time = 300;
        chaff_reset = 1;
        sound_play_kind(&pos, 66, 1);
        chaff_noise(100, 32, &pos);
        return 0;
    }
    work = actor_new(5, sizeof(chaff_work));
    if (work) {
        chaff_reset = 0;
        actor_set_routines(&work->head, (actor_routine)chaff_act, (actor_routine)chaff_die, "chafgrnd.c");
        work->dead = 0;
        if (chaff_init(work, m) < 0) {
            work->dead = 1;
        }
        sound_play_kind(&work->pos, 66, 1);
        chaff_noise(100, 32, &work->pos);
    }
    return work;
}
