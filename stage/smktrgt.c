// Smoke vents that hurt (up to 16): now and then a few puffs and then, mostly, a jet of smoke whose two targets hurt
// what is in it. Five 'smoke' presets: the vents use one, other code or nothing the rest.
#include "sdk.h"
#include "actor.h"
#include "target.h"
#include "geom.h"
#include "anime.h"
#include "sound.h"
#include "gcl.h"
#include "util.h"

typedef struct {
    actor head;
    target targets[32];                 // two a vent: 2i + 1 at it while it puffs and far along its jet, 2i near
    int n;
    int state[16];
    int phase[16];                      // 0 waits, 1 puffs, 2 a jet, 3 a jet that hurts
    int timer[16];
    int script[16];                     // which of the preset's scripts
    SVECTOR pos[16];
    SVECTOR dir[16];
    int period[16];                     // a vent waits until rand_below(1024) % period is 0
    SVECTOR far[16];
    SVECTOR near[16];
    SVECTOR step[16];
    int map;
} smktrgt_work;

extern int GM_CurrentMap;
extern int map_shown;
extern SVECTOR zero_vector;
// In each stage's data:
extern char smktrgt_file[];             // "smktrgt.c"
extern anime_def smktrgt_def_smoke8;    // "smoke" in 8 by 4 cells, eight parts, 300 across
extern anime_def smktrgt_def_smoke;     // the same, one part
extern anime_def smktrgt_def_coloured;  // the same, one part, its own script
extern anime_def smktrgt_def_light;     // the same, one part, blending 3
extern anime_def smktrgt_def_rise;      // the same, one part, 800 across
extern SVECTOR smktrgt_near_size;       // 200
extern SVECTOR smktrgt_far_size;        // 300

// Sets up each vent's two targets.
int smktrgt_set_targets(smktrgt_work *work)
{
    int i;

    for (i = 0; i < work->n; i++) {
        target_set(&work->targets[i * 2], 4, 0, &smktrgt_near_size);
        target_set_weapon(&work->targets[i * 2], 0, 3, 32, 0, &zero_vector);
        target_set(&work->targets[i * 2 + 1], 4, 0, &smktrgt_far_size);
        target_set_weapon(&work->targets[i * 2 + 1], 0, 3, 32, 0, &zero_vector);
    }
    return 0;
}

// The script's next vectors into out, while there are any; how many.
int smktrgt_parse_vectors(unsigned char *opt, SVECTOR *out)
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
int smktrgt_parse_ints(unsigned char *opt, int *out)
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

void smktrgt_smoke(SVECTOR *pos, SVECTOR *step, int script);

// Puffs: 16 to 23 frames, a puff and a hurt at the vent every 4th. Then 5 in 32 back to waiting, else a jet
// (sound 177): 14 frames of smoke along it, then up to 62 more that hurt 4 and 14 steps out.
void smktrgt_step(smktrgt_work *work, int i)
{
    MATRIX m;
    SVECTOR speed;
    SVECTOR v;
    SVECTOR rot;
    target *t0;
    target *t1;

    t0 = &work->targets[i * 2];
    t1 = &work->targets[i * 2 + 1];
    switch (work->state[i]) {
    case 0:
        switch (work->phase[i]) {
        case 0:
            work->phase[i] = 1;         // falls through
        case 1:
            work->state[i] = 1;
            work->phase[i] = 1;
            break;
        }
        break;
    case 1:
        switch (work->phase[i]) {
        case 0:
            if (rand_below(1024) % work->period[i] != 0) {
                break;
            }
            work->timer[i] = rand_below(8) + 16;
            work->phase[i] = 1;
            sound_play_kind(&work->pos[i], 176, 1);     // falls through
        case 1:
            if (work->timer[i] > 0) {
                if (!(work->timer[i] & 3)) {
                    v = zero_vector;
                    t1->life = 32;
                    GM_MoveTarget(t1, &work->pos[i]);
                    target_damage(t1);
                    smktrgt_smoke(&work->pos[i], &v, work->script[i]);
                }
            } else if (rand_below(32) < 5) {
                work->phase[i] = 0;
            } else {
                sound_play_kind(&work->pos[i], 177, 1);
                work->timer[i] = 15;
                work->phase[i] = 2;
                speed.vx = 0;
                speed.vy = 10;
                speed.vz = 100;
                rot.vx = work->dir[i].vx + rand_around(64);
                rot.vy = work->dir[i].vy + rand_around(64);
                rot.vz = work->dir[i].vz + rand_around(64);
                RotMatrixYXZ_gte(&rot, &m);
                ApplyMatrixSV(&m, &speed, &v);
                work->step[i].vx = v.vx + rand_around(8);
                work->step[i].vy = v.vy + rand_around(8);
                work->step[i].vz = v.vz + rand_around(8);
                work->far[i].vx = work->pos[i].vx + work->step[i].vx * 14;
                work->far[i].vy = work->pos[i].vy + work->step[i].vy * 14;
                work->far[i].vz = work->pos[i].vz + work->step[i].vz * 14;
                work->near[i].vx = work->pos[i].vx + work->step[i].vx * 4;
                work->near[i].vy = work->pos[i].vy + work->step[i].vy * 4;
                work->near[i].vz = work->pos[i].vz + work->step[i].vz * 4;
            }
            work->timer[i]--;
            break;
        case 2:
            if (work->timer[i] <= 0) {
                work->timer[i] = rand_below(64);
                work->phase[i] = 3;
            } else {
                smktrgt_smoke(&work->pos[i], &work->step[i], work->script[i]);
            }
            work->timer[i]--;
            break;
        case 3:
            if (work->timer[i] <= 0) {
                work->phase[i] = 0;
            } else {
                t1->life = 32;
                GM_MoveTarget(t1, &work->far[i]);
                target_damage(t1);
                t0->life = 32;
                GM_MoveTarget(t0, &work->near[i]);
                target_damage(t0);
                smktrgt_smoke(&work->pos[i], &work->step[i], work->script[i]);
            }
            work->timer[i]--;
            break;
        }
        break;
    case 2:
        break;
    }
}

void smktrgt_act(smktrgt_work *work)
{
    int i;

    if (work->map & map_shown) {
        GM_CurrentMap = work->map;
        for (i = 0; i < work->n; i++) {
            smktrgt_step(work, i);
        }
    }
}

// 'm' each vent's script (4 or more taken as 0; their count is the vents'), 'c' the places, 'v' the directions, 't'
// the periods (1 past those given).
int smktrgt_init(smktrgt_work *work, int name, int map)
{
    unsigned char *opt;
    int i;
    int k;

    work->map = map;
    GM_CurrentMap = map;
    opt = GCL_GetOption('m');
    if (opt) {
        work->n = smktrgt_parse_ints(opt, work->script);
        for (i = 0; i < work->n; i++) {
            if (work->script[i] >= 4) {
                work->script[i] = 0;
            }
        }
    }
    opt = GCL_GetOption('c');
    if (opt) {
        k = smktrgt_parse_vectors(opt, work->pos);
        if (k < work->n) {
            for (i = k; i < work->n; i++) {
                work->pos[i] = zero_vector;
            }
        }
    }
    opt = GCL_GetOption('v');
    if (opt) {
        k = smktrgt_parse_vectors(opt, work->dir);
        if (k < work->n) {
            for (i = k; i < work->n; i++) {
                work->dir[i] = zero_vector;
            }
        }
    }
    opt = GCL_GetOption('t');
    if (opt) {
        k = smktrgt_parse_ints(opt, work->period);
        if (k < work->n) {
            for (i = k; i < work->n; i++) {
                work->period[i] = 1;
            }
        }
    }
    for (i = 0; i < work->n; i++) {
        work->state[i] = 0;
        work->phase[i] = 0;
    }
    smktrgt_set_targets(work);
    return 0;
}

int smktrgt_check(smktrgt_work *work, int map)
{
    return 0;
}

void smktrgt_die(smktrgt_work *work)
{
}

void *smktrgt_new(int name, int map)
{
    smktrgt_work *work;

    work = actor_new(4, sizeof(smktrgt_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)smktrgt_act, (actor_routine)smktrgt_die, smktrgt_file);
        if (smktrgt_check(work, map) < 0 || smktrgt_init(work, name, map) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}

// Eight from eight points, each 50 to 81 a frame along dir (a turn about y) give or take 32.
void smktrgt_smoke8(SVECTOR *pos, int dir)
{
    SVECTOR rot;
    SVECTOR v;
    MATRIX mat;                         // never used; the original's frame has room for it
    anime_part parts[8];
    int i;
    anime_def *def;

    rot.vx = 0;
    rot.vz = 0;
    for (i = 0; i < 8; i++, pos++) {
        parts[i].pos = *pos;
        parts[i].script = 0;
        parts[i].frame = 0;
        v.vx = 0;
        v.vy = 0;
        v.vz = rand_below(32) + 50;
        rot.vy = dir + rand_around(32);
        geom_place(&zero_vector, &rot);
        geom_transform(&v, &parts[i].step, 1);
    }
    def = &smktrgt_def_smoke8;
    def->parts = parts;
    anime_new(0, 0, def);
}

void smktrgt_smoke(SVECTOR *pos, SVECTOR *step, int script)
{
    anime_part part;
    anime_def *def;

    part.pos.vx = pos->vx + rand_around(32);
    part.pos.vy = pos->vy + rand_around(32);
    part.pos.vz = pos->vz + rand_around(32);
    part.step = *step;
    part.script = script;
    part.frame = rand_below(1024) % 30;
    def = &smktrgt_def_smoke;
    def->parts = &part;
    anime_new(0, 0, def);
}

// The colour written into the preset's script (bytes 6 to 8), and bytes 34 to 36 each -(c - 1) / 10.
void smktrgt_smoke_coloured(SVECTOR *pos, SVECTOR *step, unsigned char r, unsigned char g, unsigned char b)
{
    anime_part part;
    anime_def *def;

    part.pos.vx = pos->vx + rand_around(32);
    part.pos.vy = pos->vy + rand_around(32);
    part.pos.vz = pos->vz + rand_around(32);
    part.script = 0;
    part.step = *step;
    part.frame = rand_below(1024) % 30;
    def = &smktrgt_def_coloured;
    def->parts = &part;
    def->scripts[6] = r;
    def->scripts[7] = g;
    def->scripts[8] = b;
    def->scripts[34] = -((r - 1) / 10);
    def->scripts[35] = -((g - 1) / 10);
    def->scripts[36] = -((b - 1) / 10);
    anime_new(0, 0, def);
}

void smktrgt_smoke_light(SVECTOR *pos, SVECTOR *step)
{
    anime_part part;
    anime_def *def;

    part.pos.vx = pos->vx + rand_around(32);
    part.pos.vy = pos->vy + rand_around(32);
    part.pos.vz = pos->vz + rand_around(32);
    part.step = *step;
    part.script = 0;
    part.frame = rand_below(1024) % 30;
    def = &smktrgt_def_light;
    def->parts = &part;
    anime_new(0, 0, def);
}

// Rising 64 to 191 a frame, script 1; melt_die.c's.
void smktrgt_smoke_rise(SVECTOR *pos)
{
    anime_part part;
    anime_def *def;

    part.pos = *pos;
    part.step.vx = 0;
    part.step.vy = rand_below(128) + 64;
    part.step.vz = 0;
    part.script = 1;
    part.frame = 0;
    def = &smktrgt_def_rise;
    def->parts = &part;
    anime_new(0, 0, def);
}
