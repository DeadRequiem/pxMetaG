// Crash smoke: four points thrown up and out from a place, turned, their upward speed falling by 15 a frame, each
// leaving smoke of one of three kinds for 15 or 30 frames by style (1 and 3 the longer); styles 2 and 3 add sparks.
#include "sdk.h"
#include "actor.h"
#include "geom.h"
#include "util.h"
#include "shotfx.h"

typedef struct {
    actor head;
    int map;
    SVECTOR pos;
    int script;
    int kind;
    int style;
    int time;
    int count;
    SVECTOR speeds[4];
    SVECTOR points[4];
    char unknown_80[128];
    unsigned char r;
    unsigned char g;
    unsigned char b;
} crsh_smk_work;

extern int GM_CurrentMap;
extern SVECTOR zero_vector;
// In each stage's data:
extern char crsh_smk_file[];            // "crsh_smk.c"

// In spark2.c:
void *spark2_new(MATRIX *m);

void crsh_smk_act(crsh_smk_work *work)
{
    MATRIX m;
    SVECTOR rot;
    int i;

    GM_CurrentMap = work->map;
    for (i = 0; i < 4; i++) {
        work->speeds[i].vy -= 15;
        work->points[i].vx += work->speeds[i].vx;
        work->points[i].vy += work->speeds[i].vy;
        work->points[i].vz += work->speeds[i].vz;
        switch (work->kind) {
        case 0:
            shotfx_smoke2(&work->points[i]);
            break;
        case 1:
            shotfx_smoke_dark(&work->points[i], work->script);
            break;
        case 2:
            shotfx_smoke_coloured(&work->points[i], work->r, work->g, work->b);
            break;
        }
        if (work->style < 4) {
            if (work->style >= 2) {
                if (rand_below(16) == 0 || work->time == 0) {
                    rot.vx = rand_below(2048);
                    rot.vy = rand_below(4096);
                    rot.vz = 0;
                    geom_place(&work->points[i], &rot);
                    ReadRotMatrix(&m);
                    spark2_new(&m);
                }
            }
        }
    }
    if (--work->time < 0) {
        GV_DestroyActor(&work->head);
    }
    if (!(work->time & 1)) {
        work->count++;
    }
}

void crsh_smk_die(crsh_smk_work *work)
{
}

int crsh_smk_init(crsh_smk_work *work, SVECTOR *pos, SVECTOR *rot, int speed, int script, int kind, int style,
                  unsigned char r, unsigned char g, unsigned char b)
{
    SVECTOR v;
    SVECTOR turn;
    int time;
    int i;

    work->map = GM_CurrentMap;
    work->style = style;
    time = 15;
    switch (style) {
    case 0:
    case 2:
        time = 15;
        break;
    case 1:
    case 3:
        time = 30;
        break;
    }
    work->pos = *pos;
    turn = zero_vector;
    for (i = 0; i < 4; i++) {
        v.vx = 0;
        v.vy = rand_below(256) + 128;
        v.vz = speed * (rand_below(2048) + 2048) / time / 4096;
        turn.vy = rand_below(4096);
        geom_place(&zero_vector, &turn);
        geom_transform(&v, &v, 1);
        geom_place(&zero_vector, rot);
        geom_transform(&v, &work->speeds[i], 1);
        work->points[i] = work->pos;
    }
    work->script = script;
    work->kind = kind;
    work->r = r;
    work->g = g;
    work->b = b;
    work->time = time;
    work->count = 0;
    return 0;
}

void *crsh_smk_new(SVECTOR *pos, SVECTOR *rot, int speed, int script, int kind, int style, unsigned char r,
                   unsigned char g, unsigned char b)
{
    crsh_smk_work *work;

    work = actor_new(4, sizeof(crsh_smk_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)crsh_smk_act, (actor_routine)crsh_smk_die, crsh_smk_file);
        crsh_smk_init(work, pos, rot, speed, script, kind, style, r, g, b);
    }
    return work;
}
