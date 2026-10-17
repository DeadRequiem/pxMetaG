// Homing targets: up to eight things a homing weapon can aim at, each a matrix to aim at and its control's map.
#include "sdk.h"
#include "control.h"
#include "util.h"
#include "homing.h"

homing_target homing_targets[8];

void homing_clear(void)
{
    homing_target *t;
    int i;

    t = homing_targets;
    for (i = 8; i > 0; i--) {
        t->used = 0;
        t++;
    }
}

homing_target *GM_SetHomingTarget(MATRIX *world, control *ctrl)
{
    homing_target *t;
    int i;

    t = homing_targets;
    for (i = 8; i > 0; i--) {
        if (t->used == 0) {
            break;
        }
        t++;
    }
    if (i == 0) {
        printf("Homing target over !!!\n");
        return 0;
    }
    t->world = world;
    t->ctrl = ctrl;
    t->flag = 0;
    t->used = 1;
    return t;
}

void GM_ResetHomingTarget(homing_target *t)
{
    if (t) {
        t->used = 0;
    }
}

void homing_find(MATRIX *from, int dir, int *out_dir, int *out_pitch, int maps)
{
    SVECTOR pos;
    SVECTOR at;
    SVECTOR diff;
    homing_target *t;
    int i, best, len, d;

    best = 6100;
    t = homing_targets;
    pos.vx = from->t[0];
    pos.vy = from->t[1];
    pos.vz = from->t[2];
    *out_dir = -1;
    *out_pitch = 0;
    for (i = 8; i > 0; i--) {
        if (t->used && (t->ctrl->map->bits & maps) && t->flag == 1) {
            at.vx = t->world->t[0];
            at.vy = t->world->t[1];
            at.vz = t->world->t[2];
            vec_sub(&at, &pos, &diff);
            len = vec_length(&diff);
            if (len < best) {
                d = vec_dir(&diff);
                if (angle_dist(dir, d) < 512) {
                    best = len;
                    *out_dir = d;
                    *out_pitch = (ratan2(best, at.vy - pos.vy) & 0xFFF) - 1024;
                }
            }
        }
        t++;
    }
}

void homing_find_within(MATRIX *from, int dir, int *out_dir, int *out_pitch, int maps, int range, int limit)
{
    SVECTOR pos;
    SVECTOR at;
    SVECTOR diff;
    homing_target *t;
    int i, best, len, d;

    t = homing_targets;
    best = range + 100;
    pos.vx = from->t[0];
    pos.vy = from->t[1];
    pos.vz = from->t[2];
    *out_dir = -1;
    *out_pitch = 0;
    for (i = 8; i > 0; i--) {
        if (t->used && (t->ctrl->map->bits & maps) && t->flag == 1) {
            at.vx = t->world->t[0];
            at.vy = t->world->t[1];
            at.vz = t->world->t[2];
            vec_sub(&at, &pos, &diff);
            len = vec_length(&diff);
            if (len < best) {
                d = vec_dir(&diff);
                if (angle_dist(dir, d) < limit) {
                    best = len;
                    *out_dir = d;
                    *out_pitch = (ratan2(best, at.vy - pos.vy) & 0xFFF) - 1024;
                }
            }
        }
        t++;
    }
}
