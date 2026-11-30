// The stun grenade's flash (0x80076DC8-0x80077578): a lens flare of eight sprites on the line from the blast's
// place on the screen through the screen's centre, for 15 frames; two sprite effects (anime.c's kind) at the place;
// the screen's flash and GM_GameStatus 0x2 for the first frame; a sound and a noise. The effects' presets are kept
// by the build's data files.

#include "sdk.h"
#include "actor.h"
#include "anime.h"
#include "chanl.h"
#include "control.h"
#include "dg.h"
#include "gamed.h"
#include "prim.h"
#include "sound.h"
#include "util.h"
#include "stgfd_io.h"
#include "stngrnd.h"
#include "clutfx.h"

typedef struct {
    actor head;
    RECT rects[8];                      // each sprite's offset (half its size) and size
    dg_prim *prims[8];
    int speeds[8];                      // how far in, in sixteenths of the place's offset from the centre
    SVECTOR points[8];                  // on the screen
    SVECTOR pos;
    int time;                           // frames left
    int unknown_EC;
    int map;
    int ok;                             // 1 once set up
} stngrnd_work;

extern anime_def stngrnd_def_1;
extern anime_def stngrnd_def_2;
extern SVECTOR stngrnd_pos;             // where the last went off
extern int GM_GameStatus;               // gamed.c's
extern int gamed_blast_map;
extern SVECTOR noise_pos;
extern SVECTOR zero_vector;

void stngrnd_flash_2(SVECTOR *pos);


// A textured four-cornered polygon, half see-through, of colour (r, g, b).
void stngrnd_init_poly(POLY_FT4 *p, dg_texture *tex, int r, int g, int b)
{
    int u, w, v, h;

    setlen(p, 9);
    setcode(p, 0x2E);
    p->r0 = r;
    p->g0 = g;
    p->b0 = b;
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

// Sprite i on the line from the blast's place on the screen (the GTE's origin is the screen's centre) through
// the centre, speeds[i] sixteenths of the way in: past the centre above 16, outside below 0.
void stngrnd_place(stngrnd_work *work, int i, DVECTOR at)
{
    work->points[i].vx = at.vx - at.vx * work->speeds[i] / 16;
    work->points[i].vy = at.vy - at.vy * work->speeds[i] / 16;
    work->points[i].vz = 320;
}

// The screen's flash and GM_GameStatus 0x2 at the first frame, put back at the second; the sprites placed
// again (channel 1's view) each frame, 15 in all.
void stngrnd_act(stngrnd_work *work)
{
    DVECTOR at;
    long p, flag;
    int i;

    GM_CurrentMap = work->map;
    if (work->time == 15) {
        clutfx_flash_on();
        GM_GameStatus |= 2;
    }
    if (work->time == 14) {
        clutfx_flash_off();
        GM_GameStatus &= ~2;
    }
    work->time--;
    SetRotMatrix(&chanl_channels[1].view);
    SetTransMatrix(&chanl_channels[1].view);
    RotTransPers(&work->pos, (long *)&at, &p, &flag);
    for (i = 0; i < 8; i++) {
        stngrnd_place(work, i, at);
    }
    if (work->time <= 0) {
        GV_DestroyActor(&work->head);
    }
}

// The first n sprites' primitives out of their channel and freed.
void stngrnd_free(stngrnd_work *work, int n)
{
    dg_prim *prim;
    int i;

    for (i = 0; i < n; i++) {
        prim = work->prims[i];
        if (prim) {
            chanl_dequeue_prim(prim);
            prim_free(prim);
        }
    }
}

void stngrnd_die(stngrnd_work *work)
{
    stngrnd_free(work, 8);
}

static __inline__ dg_prim *stngrnd_get_prim(int flags, int n, int chanl, SVECTOR *v, void *extra)
{
    dg_prim *prim;

    prim = prim_make(flags, n, chanl, v, extra);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    return prim;
}

// At m's place: the two effects, the screen's flash (stgfd_new), then the eight sprites (sizes 6 to 70; 8 to 50
// sixteenths in, two at -7 and -9), primitives of kind 18 with flags 0x600, texture 'refrection6', 30 grey in
// one buffer and 25 in the other. On failure it frees i - 1 of the i made and leaves their pointers
// (docs/open-items.md). The two failures are separate blocks in the original (the compiler joins them).
int stngrnd_init(stngrnd_work *work, MATRIX *m)
{
    DVECTOR at;
    int sizes[8][2];
    long p, flag;
    dg_prim *prim;
    dg_texture *tex;
    int i, size;
    int map;

    work->ok = 0;
    sizes[0][0] = 8;
    sizes[0][1] = 8;
    sizes[1][0] = 34;
    sizes[1][1] = 11;
    sizes[2][0] = 6;
    sizes[2][1] = 20;
    sizes[3][0] = 25;
    sizes[3][1] = 33;
    sizes[4][0] = 12;
    sizes[4][1] = 37;
    sizes[5][0] = 70;
    sizes[5][1] = 50;
    sizes[6][0] = 11;
    sizes[6][1] = -7;
    sizes[7][0] = 50;
    sizes[7][1] = -9;
    map = GM_CurrentMap;
    work->map = map;
    work->pos.vx = m->t[0];
    work->pos.vy = m->t[1];
    work->pos.vz = m->t[2];
    GM_CurrentMap = map;
    stngrnd_flash_1(&work->pos);
    stngrnd_flash_2(&work->pos);
    stgfd_new();
    SetRotMatrix(&chanl_channels[1].view);
    SetTransMatrix(&chanl_channels[1].view);
    RotTransPers(&work->pos, (long *)&at, &p, &flag);
    for (i = 0; i < 8; i++) {
        size = sizes[i][0];
        work->rects[i].x = size / 2;
        work->rects[i].y = size / 2;
        work->rects[i].w = size;
        work->rects[i].h = size;
        work->speeds[i] = sizes[i][1];
        stngrnd_place(work, i, at);
        prim = stngrnd_get_prim(1554, 1, 0, &work->points[i], &work->rects[i]);
        work->prims[i] = prim;
        if (!prim) {
            if (i) {
                stngrnd_free(work, i - 1);
            }
            return -1;
        }
        prim->follow = 0;
        prim->ot_offset = 320;
        tex = text_get(name_code("refrection6"));
        if (!tex) {
            if (i) {
                stngrnd_free(work, i - 1);
            }
            return -1;
        }
        stngrnd_init_poly((POLY_FT4 *)prim->packs[0], tex, 30, 30, 30);
        stngrnd_init_poly((POLY_FT4 *)prim->packs[1], tex, 25, 25, 25);
    }
    work->time = 15;
    work->ok = 1;
    return 0;
}

// A noise unless a louder or longer one is on.
static __inline__ void stngrnd_noise(int level, int frames, SVECTOR *pos)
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

// Level 5. None while a flash is on (GM_GameStatus 0x2); stngrnd_pos set, sound 41, a noise (255, 32 frames).
void *stngrnd_new(MATRIX *m)
{
    stngrnd_work *work;

    if (GM_GameStatus & 2) {
        return 0;
    }
    work = actor_new(5, sizeof(stngrnd_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)stngrnd_act, (actor_routine)stngrnd_die, "stngrnd.c");
        gamed_blast_map = GM_CurrentMap;
        if (stngrnd_init(work, m) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        stngrnd_pos = work->pos;
        sound_play_at(&work->pos, 41);
        stngrnd_noise(255, 32, &work->pos);
    }
    return work;
}

// One sprite of stngrnd_def_1 at pos.
void stngrnd_flash_1(SVECTOR *pos)
{
    anime_part part;
    anime_def *def;

    part.pos = *pos;
    part.step = zero_vector;
    part.frame = 0;
    part.script = 0;
    def = &stngrnd_def_1;
    def->parts = &part;
    anime_new(0, 0, def);
}

// One sprite of stngrnd_def_2 at pos.
void stngrnd_flash_2(SVECTOR *pos)
{
    anime_part part;
    anime_def *def;

    part.pos = *pos;
    part.step = zero_vector;
    part.frame = 0;
    part.script = 0;
    def = &stngrnd_def_2;
    def->parts = &part;
    anime_new(0, 0, def);
}
