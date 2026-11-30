// Five glows in a row, x -100 to +100 from pos (y +50, z -70): one shown at a time, swept along the row and back
// every 60 frames, 3 frames a step and 21 at each end.
#include "sdk.h"
#include "actor.h"
#include "geom.h"
#include "util.h"
#include "glow.h"

typedef struct {
    actor head;
    char unknown_20[4];
    SVECTOR points[5];
    char unknown_4C[8];
    int time;
} bombled_work;

extern SVECTOR zero_vector;
// In each stage's data:
extern SVECTOR bombled_left;            // -100, 50, -70
extern SVECTOR bombled_right;           // 100, 50, -70
extern char bombled_file[];             // "bombled.c"

void bombled_glow(bombled_work *work)
{
    int i;

    i = 0;
    switch (work->time % 60 / 3) {
    case 0:
    case 1:
    case 2:
    case 3:
    case 4:
    case 5:
    case 6:
        i = 0;
        break;
    case 7:
    case 19:
        i = 1;
        break;
    case 8:
    case 18:
        i = 2;
        break;
    case 9:
    case 17:
        i = 3;
        break;
    case 10:
    case 11:
    case 12:
    case 13:
    case 14:
    case 15:
    case 16:
        i = 4;
        break;
    }
    glow_at(&work->points[i]);
}

void bombled_act(bombled_work *work)
{
    bombled_glow(work);
    work->time++;
}

void bombled_die(bombled_work *work)
{
}

int bombled_init(bombled_work *work, SVECTOR *pos)
{
    MATRIX m;
    SVECTOR left;
    SVECTOR right;
    SVECTOR step;

    left = bombled_left;
    right = bombled_right;
    geom_place(pos, &zero_vector);
    geom_move(&left);
    ReadRotMatrix(&m);
    work->points[0].vx = m.t[0];
    work->points[0].vy = m.t[1];
    work->points[0].vz = m.t[2];
    geom_place(pos, &zero_vector);
    geom_move(&right);
    ReadRotMatrix(&m);
    work->points[4].vx = m.t[0];
    work->points[4].vy = m.t[1];
    work->points[4].vz = m.t[2];
    vec_sub(&work->points[4], &work->points[0], &step);
    step.vx /= 4;
    step.vy /= 4;
    step.vz /= 4;
    vec_add(&work->points[0], &step, &work->points[1]);
    vec_add(&work->points[1], &step, &work->points[2]);
    vec_add(&work->points[2], &step, &work->points[3]);
    work->time = 0;
    return 0;
}

// Liquid's code (s18a) passes the place. d18a's table also lists it (0x004A); the script would pass a name.
void *bombled_new(SVECTOR *pos)
{
    bombled_work *work;

    work = actor_new(5, sizeof(bombled_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)bombled_act, (actor_routine)bombled_die, bombled_file);
        if (bombled_init(work, pos) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}
