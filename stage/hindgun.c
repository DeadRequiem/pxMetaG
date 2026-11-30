// The Hind D's gun (s11b, s11g, s11h): turned towards where it aims within the 'g' limits, a half step a frame, and
// with 'b' 2 or 3 firing every g[0] frames (in bursts with 'b' 2), harder by the difficulty.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "geom.h"
#include "approach.h"
#include "bullet.h"
#include "gcl.h"
#include "util.h"
#include "hind.h"

#define ABS(x) ((x) >= 0 ? (x) : -(x))
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))

extern int gv_frame_count;
extern SVECTOR gamed_player_pos;

// Turns the gun (the body's parts 3 and 4) towards aim, clamped to g[1] and g[2]; with 'b' 2 or 3 and firing 1 a
// bullet every g[0] frames. 1 within the limits, 0 past them; 2 on a frame it does not fire, 1 between bursts.
// Not built: kept as assembly until it matches (open-items.md).
int hindgun_aim(hind_work *work)
{
    MATRIX m;
    VECTOR d1;
    VECTOR d2;
    SVECTOR a;
    SVECTOR b;
    SVECTOR rot;
    SVECTOR pos;                        // set, never read
    int ok;
    int k;
    int damage;

    geom_set_matrix(&work->body.head.objs->parts[0].world);
    a.vx = work->body.head.objs->parts[3].model->pos[0];
    a.vy = work->body.head.objs->parts[3].model->pos[1];
    a.vz = work->body.head.objs->parts[3].model->pos[2];
    geom_move(&a);
    ReadRotMatrix(&m);
    memset(&a, 0, 8);
    geom_transform(&a, &a, 1);
    b.vx = (a.vx - work->aim.vx) >> 2;
    b.vy = (a.vy - work->aim.vy) >> 2;
    b.vz = (a.vz - work->aim.vz) >> 2;
    d1.vy = ratan2(b.vx, b.vz);
    SquareRoot0(b.vx * b.vx + b.vy * b.vy + b.vz * b.vz);
    b.vx = 0;
    b.vy = 0;
    b.vz = work->body.head.objs->parts[4].model->box[5] - work->body.head.objs->parts[4].model->box[2];
    geom_move(&b);
    memset(&b, 0, 8);
    geom_transform(&b, &b, 1);
    b.vx = a.vx - b.vx;
    b.vz = a.vz - b.vz;
    b.vy = a.vy - b.vy;
    d2.vy = ratan2(b.vx, b.vz);
    rot.vx = 0;
    rot.vz = 0;
    rot.vy = d1.vy - d2.vy;
    if (rot.vy < -2048) {
        rot.vy += 4096;
    }
    if (rot.vy > 2048) {
        rot.vy -= 4096;
    }
    geom_set_matrix(&m);
    geom_turn(&rot);
    a.vx = work->body.head.objs->parts[4].model->pos[0];
    a.vy = work->body.head.objs->parts[4].model->pos[1];
    a.vz = work->body.head.objs->parts[4].model->pos[2];
    geom_move(&a);
    memset(&a, 0, 8);
    geom_transform(&a, &a, 1);
    b.vx = (a.vx - work->aim.vx) >> 2;
    b.vy = (a.vy - work->aim.vy) >> 2;
    b.vz = (a.vz - work->aim.vz) >> 2;
    d1.vx = ratan2(b.vy, SquareRoot0(b.vx * b.vx + b.vz * b.vz));
    b.vx = 0;
    b.vy = 0;
    b.vz = work->body.head.objs->parts[4].model->box[5] - work->body.head.objs->parts[4].model->box[2];
    geom_move(&b);
    memset(&b, 0, 8);
    geom_transform(&b, &b, 1);
    b.vx = a.vx - b.vx;
    b.vz = a.vz - b.vz;
    b.vy = a.vy - b.vy;
    d2.vx = ratan2(b.vy, SquareRoot0(b.vx * b.vx + b.vz * b.vz));
    rot.vx = d1.vx - d2.vx;
    if (ABS(rot.vx) > work->g[1] + work->g[3] || ABS(rot.vy) > work->g[2] + work->g[4]) {
        ok = 0;
        rot.vx = 0;
        rot.vy = 0;
    } else {
        ok = 1;
        rot.vx = MIN(rot.vx, work->g[1]);
        rot.vx = MAX(rot.vx, -work->g[1]);
        rot.vy = MIN(rot.vy, work->g[2]);
        rot.vy = MAX(rot.vy, -work->g[2]);
    }
    k = SquareRoot0(m.m[0][0] * m.m[0][0] + m.m[1][0] * m.m[1][0] + m.m[2][0] * m.m[2][0]);
    if (k == 0) {
        return 1;
    }
    k = 0x1000000 / k;
    d1.vx = k;
    d1.vy = k;
    d1.vz = k;
    ScaleMatrix(&m, &d1);
    work->body.rots[3].vy = approach_angle_half(work->body.rots[3].vy, rot.vy);
    work->body.rots[4].vx = approach_angle_half(work->body.rots[4].vx, rot.vx);
    geom_set_matrix(&m);
    a.vx = 0;
    a.vy = work->body.rots[3].vy;
    a.vz = 0;
    geom_turn(&a);
    a.vx = work->body.head.objs->parts[4].model->pos[0];
    a.vy = work->body.head.objs->parts[4].model->pos[1];
    a.vz = work->body.head.objs->parts[4].model->pos[2];
    geom_move(&a);
    a.vx = work->body.rots[4].vx;
    a.vy = 0;
    a.vz = 0;
    geom_turn(&a);
    a.vx = 0;
    a.vy = 0;
    a.vz = work->body.head.objs->parts[4].model->box[5] - work->body.head.objs->parts[4].model->box[2];
    geom_move(&a);
    ReadRotMatrix(&m);
    if (work->guns_off) {
        return ok;
    }
    if (work->b == 2 || work->b == 3) {
        if (work->firing != 1) {
            return 2;
        }
        if (gv_frame_count % work->g[0]) {
            return 2;
        }
        if (work->b == 2) {
            if (--work->f954 < 0) {
                work->f954 = rand_below(8) + 4;
                work->f958 = 1 - work->f958;
            }
            if (work->f958) {
                return 1;
            }
        }
        work->g_half = work->g[0];
        pos.vx = gamed_player_pos.vx + (work->shown.vx - gamed_player_pos.vx) / 4;
        pos.vy = gamed_player_pos.vy + (work->shown.vy - gamed_player_pos.vy) / 4;
        pos.vz = gamed_player_pos.vz + (work->shown.vz - gamed_player_pos.vz) / 4;
        switch (var_link[1]) {
        case 0:
            damage = 90;
            break;
        case 1:
            damage = 135;
            break;
        case 2:
            damage = 135;
            break;
        case 3:
            damage = 180;
            break;
        }
        bullet_new_full(544, &m, 2, 1, 0, work->g[5], damage, work->g[7], work->g[8]);
        return ok;
    } else {
        return ok;
    }
}
