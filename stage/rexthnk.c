// REX's moves and attacks (s17a, s17ar) for mgrex.c's fight: each frame the move asked for is played, and the fight's
// state picks an attack by the goal's distance and direction, or walks and turns to it, its corners kept in the hangar.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "prim.h"
#include "control.h"
#include "object.h"
#include "motion.h"
#include "target.h"
#include "geom.h"
#include "matrix.h"
#include "sound.h"
#include "gamed.h"
#include "approach.h"
#include "gcl.h"
#include "util.h"
#include "bullet.h"
#include "snake.h"
#include "mgrex.h"

extern int gamed_over_state;
extern SVECTOR gamed_player_pos;
extern SVECTOR zero_vector;
extern int mg_laser_near;
// In each stage's data: a step and its turn (pad) for each turning action, 20 to 31 (the 26th is rexthnk_ahead's)
extern SVECTOR rexthnk_turn_20;         // (-320, 0, -780), 113
extern SVECTOR rexthnk_turn_21;         // (-780, 0, -1490), 227
extern SVECTOR rexthnk_turn_22;         // (-1360, 0, -1970), 341
extern SVECTOR rexthnk_turn_23;         // (-2040, 0, -1960), 455
extern SVECTOR rexthnk_turn_24;         // (-2100, 0, -1550), 568
extern SVECTOR rexthnk_turn_25;         // (-1910, 0, -1200), 682
extern SVECTOR rexthnk_turn_27;         // (790, 0, -1530), -227
extern SVECTOR rexthnk_turn_28;         // (1380, 0, -1970), -341
extern SVECTOR rexthnk_turn_29;         // (2050, 0, -1960), -455
extern SVECTOR rexthnk_turn_30;         // (1620, 0, -1610), -568
extern SVECTOR rexthnk_turn_31;         // (2430, 0, -1460), -682
extern SVECTOR rexthnk_ahead;           // 5000 ahead
extern SVECTOR rexthnk_back;            // 5000 back
extern int rexthnk_other_way;           // 1 after turning the other way for want of room
extern SVECTOR rexthnk_corners[5];      // in REX's frame; kept inside x 13000, z 25000
extern SVECTOR rexthnk_feet[2];         // the feet, in REX's frame
extern SVECTOR rexthnk_stomp_size;      // 4000, 1000, 4000
extern VECTOR rexthnk_up;               // 0, -4096, 0
extern SVECTOR rexthnk_hatch_l;         // the missile hatches' turns
extern SVECTOR rexthnk_hatch_r;
extern SVECTOR rexthnk_launch_l[3];     // the missiles' places on each leg's part 1, by turns
extern SVECTOR rexthnk_launch_r[3];
extern VECTOR rexthnk_up_2;             // 0, -4096, 0
extern SVECTOR rexthnk_far_ahead;       // 20000 ahead, right and left
extern SVECTOR rexthnk_far_right;
extern SVECTOR rexthnk_far_left;
extern unsigned char rexthnk_hatch_name[];  // "l_hatch2" (both hatches)
extern target rexthnk_stomp_target;     // the stomp's blast, on difficulty 1 to 3

void *hmissile_new(MATRIX *m, SVECTOR *goal, int side);
void *mg_hatch_new(MATRIX *m);
void *mg_laser_new(MATRIX *base, int side, int damage, int time);
void *windcrcl_new(MATRIX *world, int size);

// State 2, to the goal: facing it (within 113, 568 once turning), under 10,000 it backs off (or turns, with no room
// behind), beyond 25,000 walks on (or turns); else turns to it, 113-682 a step, the other way with no room that side.
void rexthnk_approach(mgrex_work *work)
{
    MATRIX m;
    SVECTOR pos;
    SVECTOR dir[3];
    VECTOR end[3];
    SVECTOR out;
    long flag;
    SVECTOR *step;
    int turn;
    int dist;
    int n;
    int limit;
    int right;
    int left;
    int d0;
    int d1;
    int d2;

    if (work->move_done == 0) {
        return;
    }
    turn = work->goal_dir;
    dist = work->goal_dist;
    rcos(turn);
    limit = 568;
    n = abs(turn);
    if (!work->turning) {
        limit = 113;
    }
    if (n >= limit) {
        work->turning = 0;
        if (turn > 0) {
            if (turn >= 683) {
                step = &rexthnk_turn_25;
                n = 25;
            } else if (turn >= 569) {
                step = &rexthnk_turn_24;
                n = 24;
            } else if (turn >= 456) {
                step = &rexthnk_turn_23;
                n = 23;
            } else if (turn >= 342) {
                step = &rexthnk_turn_22;
                n = 22;
            } else if (turn >= 228) {
                step = &rexthnk_turn_21;
                n = 21;
            } else {
                step = &rexthnk_turn_20;
                n = 20;
            }
        } else {
            if (turn < -682) {
                n = 31;
                step = &rexthnk_turn_31;
            } else if (turn < -568) {
                n = 30;
                step = &rexthnk_turn_30;
            } else if (turn < -455) {
                n = 29;
                step = &rexthnk_turn_29;
            } else if (turn < -341) {
                n = 28;
                step = &rexthnk_turn_28;
            } else if (turn < -227) {
                n = 27;
                step = &rexthnk_turn_27;
            } else {
                n = 26;
                step = &rexthnk_ahead;
            }
        }
        if (rexthnk_can_move(work, step, step->pad) == 0 || dist > 17000) {
            rexthnk_ask(work, 3, n);
            return;
        }
        if (turn > 1024 && !rexthnk_other_way &&
            rexthnk_can_move(work, &rexthnk_turn_31, rexthnk_turn_31.pad) == 0) {
            rexthnk_ask(work, 3, 31);
            rexthnk_other_way = 1;
            return;
        }
        if (turn < 1024 && !rexthnk_other_way &&
            rexthnk_can_move(work, &rexthnk_turn_25, rexthnk_turn_25.pad) == 0) {
            rexthnk_ask(work, 3, 25);
            rexthnk_other_way = 1;
            return;
        }
        rexthnk_other_way = 0;
        if (rexthnk_can_move(work, &rexthnk_ahead, 0) == 0) {
            rexthnk_ask(work, 1, 0);
        } else if (work->move == 2) {
            rexthnk_ask(work, 1, 0);
        } else {
            rexthnk_ask(work, 2, 0);
        }
        return;
    }
    if (dist < 10000 && !(work->alert == 1 && work->move == 1)) {
        work->turning = 0;
        if (rexthnk_can_move(work, &rexthnk_back, 0) == 0) {
            rexthnk_ask(work, 2, 0);
            return;
        }
        right = 0;
        left = 0;
        dir[0] = rexthnk_far_ahead;
        dir[1] = rexthnk_far_right;
        dir[2] = rexthnk_far_left;
        ReadRotMatrix(&m);
        pos.vx = m.t[0];
        pos.vy = m.t[1];
        pos.vz = m.t[2];
        RotTrans(&dir[0], &end[0], &flag);
        RotTrans(&dir[1], &end[1], &flag);
        RotTrans(&dir[2], &end[2], &flag);
        end[0].vx <<= 2;
        end[0].vy <<= 2;
        end[0].vz <<= 2;
        end[1].vx <<= 2;
        end[1].vy <<= 2;
        end[1].vz <<= 2;
        end[2].vx <<= 2;
        end[2].vy <<= 2;
        end[2].vz <<= 2;
        d0 = rexthnk_clip(&pos, &end[0], &out, 80000);
        d1 = rexthnk_clip(&pos, &end[1], &out, 80000);
        d2 = rexthnk_clip(&pos, &end[2], &out, 80000);
        if (d2 < d1) {
            right = d0 < d1;
        } else if (d0 < d2) {
            left = 1;
        }
        if (right) {
            rexthnk_ask(work, 3, 22);
        } else if (left) {
            rexthnk_ask(work, 3, 28);
        } else if (work->move == 1) {
            rexthnk_ask(work, 2, 0);
        } else {
            rexthnk_ask(work, 1, 0);
        }
        return;
    }
    if (dist > 25000) {
        VECTOR end2[2];
        SVECTOR out2;
        long flag2;
        int right_room;
        int left_room;

        if (rexthnk_can_move(work, &rexthnk_ahead, 0) == 0) {
            rexthnk_ask(work, 1, 0);
            return;
        }
        dir[1] = rexthnk_far_right;
        dir[2] = rexthnk_far_left;
        work->turning = 1;
        ReadRotMatrix(&m);
        dir[0].vx = m.t[0];
        dir[0].vy = m.t[1];
        dir[0].vz = m.t[2];
        RotTrans(&dir[1], &end2[0], &flag2);
        RotTrans(&dir[2], &end2[1], &flag2);
        end2[0].vx <<= 2;
        end2[0].vy <<= 2;
        end2[0].vz <<= 2;
        end2[1].vx <<= 2;
        end2[1].vy <<= 2;
        end2[1].vz <<= 2;
        right_room = rexthnk_clip(&dir[0], &end2[0], &out2, 80000);
        left_room = rexthnk_clip(&dir[0], &end2[1], &out2, 80000);
        if (left_room < right_room) {
            rexthnk_ask(work, 3, 22);
        } else {
            rexthnk_ask(work, 3, 28);
        }
        return;
    }
    work->turning = 0;
    rexthnk_ask(work, 0, 0);
}

// To the 'p' option's place (the first after the pit, the third after the radome): walk_step 1-2 turn, 3-4 walk (5-8
// again within 15,000), 9 within 5,000 turns to its heading, -1 done (also with the place's or the heading's pad 0).
void rexthnk_walk_place(mgrex_work *work)
{
    SVECTOR p;
    VECTOR d;
    int dist;
    int a;
    int t;

    t = 0;
    if (work->move_done == 0) {
        return;
    }
    if (work->move != 0) {
        rexthnk_ask(work, 0, 0);
        return;
    }
    if (work->lost == 1) {
        p = work->places[0];
    } else if (work->lost == 2) {
        p = work->places[4];
    }
    d.vx = (p.vx - work->ctrl.pos.vx) >> 2;
    d.vy = (p.vy - work->ctrl.pos.vy) >> 2;
    d.vz = (p.vz - work->ctrl.pos.vz) >> 2;
    dist = SquareRoot0(d.vx * d.vx + d.vz * d.vz) << 2;
    a = ratan2(d.vx, d.vz) - work->heading;
    a &= 0xFFF;
    if (a < -2048) {
        a += 4096;
    }
    if (a > 2048) {
        a -= 4096;
    }
    if (work->walk_step == 0) {
        work->walk_step = abs(a) < 1024 ? 1 : 2;
    }
    if (dist <= 5000) {
        work->walk_step = 9;
    } else if (dist <= 15000) {
        if (work->walk_step == 3) {
            work->walk_step = 5;
        } else if (work->walk_step == 4) {
            work->walk_step = 6;
        }
    }
    if (work->lost == 1) {
        if (work->places[0].pad == 0) {
            work->walk_step = 9;
        }
        if (work->places[1].pad == 0) {
            work->walk_step = -1;
        }
    } else if (work->lost == 2) {
        if (work->places[4].pad == 0) {
            work->walk_step = 9;
        }
        if (work->places[5].pad == 0) {
            work->walk_step = -1;
        }
    }
    if (work->walk_step == 3 || work->walk_step == 7) {
        rexthnk_ask(work, 1, 0);
        return;
    }
    if (work->walk_step == 4 || work->walk_step == 8) {
        rexthnk_ask(work, 2, 0);
        return;
    }
    if (!(work->walk_step == 1 || work->walk_step == 2 || work->walk_step == 5 || work->walk_step == 6 ||
          work->walk_step == 9)) {
        return;
    }
    if (work->walk_step == 2 || work->walk_step == 6) {
        a = (a + 2048) & 0xFFF;
        if (a > 2048) {
            a -= 4096;
        }
    } else if (work->walk_step == 9) {
        if (work->lost == 1) {
            t = work->places[1].vy;
        } else if (work->lost == 2) {
            t = work->places[5].vy;
        }
        a = (t - work->heading) & 0xFFF;
        if (a > 2048) {
            a -= 4096;
        }
    }
    if (a >= 569) {
        rexthnk_ask(work, 3, 25);
    } else if (a >= 456) {
        rexthnk_ask(work, 3, 24);
    } else if (a >= 342) {
        rexthnk_ask(work, 3, 23);
    } else if (a >= 228) {
        rexthnk_ask(work, 3, 22);
    } else if (a >= 171) {
        rexthnk_ask(work, 3, 21);
    } else if (a >= 114) {
        rexthnk_ask(work, 3, 20);
    } else if (a < -568) {
        rexthnk_ask(work, 3, 31);
    } else if (a < -455) {
        rexthnk_ask(work, 3, 30);
    } else if (a < -341) {
        rexthnk_ask(work, 3, 29);
    } else if (a < -227) {
        rexthnk_ask(work, 3, 28);
    } else if (a < -170) {
        rexthnk_ask(work, 3, 27);
    } else if (a < -113) {
        rexthnk_ask(work, 3, 26);
    } else {
        if (work->walk_step == 1) {
            work->walk_step = 3;
        } else if (work->walk_step == 2) {
            work->walk_step = 4;
        } else if (work->walk_step == 5) {
            work->walk_step = 7;
        } else if (work->walk_step == 6) {
            work->walk_step = 8;
        } else if (work->walk_step == 9) {
            work->walk_step = -1;
        }
        rexthnk_ask(work, 0, 0);
    }
}

// As rexthnk_walk_place with moves 10 and 11 for the walks and the turns 42 and 43 (at 114 either way).
void rexthnk_walk_place_2(mgrex_work *work)
{
    SVECTOR p;
    VECTOR d;
    int dist;
    int a;
    int t;

    t = 0;
    if (work->move_done == 0) {
        return;
    }
    if (work->lost == 1) {
        p = work->places[0];
    } else if (work->lost == 2) {
        p = work->places[4];
    }
    d.vx = (p.vx - work->ctrl.pos.vx) >> 2;
    d.vy = (p.vy - work->ctrl.pos.vy) >> 2;
    d.vz = (p.vz - work->ctrl.pos.vz) >> 2;
    dist = SquareRoot0(d.vx * d.vx + d.vz * d.vz) << 2;
    a = ratan2(d.vx, d.vz) - work->heading;
    a &= 0xFFF;
    if (a < -2048) {
        a += 4096;
    }
    if (a > 2048) {
        a -= 4096;
    }
    if (work->walk_step == 0) {
        work->walk_step = abs(a) < 1024 ? 1 : 2;
    }
    if (dist <= 5000) {
        work->walk_step = 9;
    } else if (dist <= 15000) {
        if (work->walk_step == 3) {
            work->walk_step = 5;
        } else if (work->walk_step == 4) {
            work->walk_step = 6;
        }
    }
    if (work->lost == 1) {
        if (work->places[0].pad == 0) {
            work->walk_step = 9;
        }
        if (work->places[1].pad == 0) {
            work->walk_step = -1;
        }
    } else if (work->lost == 2) {
        if (work->places[4].pad == 0) {
            work->walk_step = 9;
        }
        if (work->places[5].pad == 0) {
            work->walk_step = -1;
        }
    }
    if (work->walk_step == 3 || work->walk_step == 7) {
        rexthnk_ask(work, 10, 0);
        return;
    }
    if (work->walk_step == 4 || work->walk_step == 8) {
        rexthnk_ask(work, 11, 0);
        return;
    }
    if (!(work->walk_step == 1 || work->walk_step == 2 || work->walk_step == 5 || work->walk_step == 6 ||
          work->walk_step == 9)) {
        return;
    }
    if (work->walk_step == 2 || work->walk_step == 6) {
        a = (a + 2048) & 0xFFF;
        if (a > 2048) {
            a -= 4096;
        }
    } else if (work->walk_step == 9) {
        if (work->lost == 1) {
            t = work->places[1].vy;
        } else if (work->lost == 2) {
            t = work->places[5].vy;
        }
        a = (t - work->heading) & 0xFFF;
        if (a > 2048) {
            a -= 4096;
        }
    }
    if (a >= 114) {
        rexthnk_ask(work, 3, 42);
    } else if (a < -113) {
        rexthnk_ask(work, 3, 43);
    } else {
        if (work->walk_step == 1) {
            work->walk_step = 3;
        } else if (work->walk_step == 2) {
            work->walk_step = 4;
        } else if (work->walk_step == 5) {
            work->walk_step = 7;
        } else if (work->walk_step == 6) {
            work->walk_step = 8;
        } else if (work->walk_step == 9) {
            work->walk_step = -1;
        }
        rexthnk_ask(work, 0, 0);
    }
}

// 0 if REX's corners stay inside x 13,000 and z 25,000 at pos turned by yaw + turn and moved by step; else -1.
int rexthnk_fits(SVECTOR *pos, int yaw, SVECTOR *step, int turn)
{
    MATRIX *m;
    SVECTOR *p;
    int r;
    int i;
    int x;
    int z;

    m = (MATRIX *)0x1F800028;
    *m = prim_identity;
    m->t[0] = pos->vx;
    m->t[2] = pos->vz;
    RotMatrixY(yaw + turn, m);
    geom_set_matrix(m);
    geom_move(step);
    geom_transform(rexthnk_corners, (SVECTOR *)0x1F800000, 5);
    r = 0;
    p = (SVECTOR *)0x1F800000;
    for (i = 5; i > 0; i--, p++) {
        x = p->vx;
        z = p->vz;
        if (x > 13000) {
            r = -1;
        }
        if (x < -13000) {
            r = -1;
        }
        if (z > 25000) {
            r = -1;
        }
        if (z < -25000) {
            r = -1;
        }
    }
    return r;
}

// rexthnk_fits from where REX is.
int rexthnk_can_move(mgrex_work *work, SVECTOR *step, int turn)
{
    return rexthnk_fits(&work->ctrl.pos, work->ctrl.rot.vy, step, turn);
}

// The line from a towards b, cut where it leaves x -13,000 to 13,000 or z -25,000 to 25,000, into out; its length (len
// given, unless cut or len is -1).
int rexthnk_clip(SVECTOR *a, VECTOR *b, SVECTOR *out, int len)
{
    VECTOR v;
    VECTOR d;
    int cut;
    int t;
    int x;
    int n;

    v = *b;
    cut = 0;
    t = v.vx;
    if (t < -13000) {
        x = -13000;
        v.vx = x;
        n = (x - a->vx) >> 4;
        t = (t - a->vx) >> 4;
        v.vy = (v.vy - a->vy) * n / t + a->vy;
        v.vz = (v.vz - a->vz) * n / t + a->vz;
        cut = 1;
    } else if (t > 13000) {
        x = 13000;
        v.vx = x;
        n = (x - a->vx) >> 4;
        t = (t - a->vx) >> 4;
        v.vy = (v.vy - a->vy) * n / t + a->vy;
        v.vz = (v.vz - a->vz) * n / t + a->vz;
        cut = 1;
    }
    t = v.vz;
    if (t < -25000) {
        x = -25000;
        v.vz = x;
        n = (x - a->vz) >> 4;
        t = (t - a->vz) >> 4;
        v.vy = (v.vy - a->vy) * n / t + a->vy;
        v.vx = (v.vx - a->vx) * n / t + a->vx;
        cut = 1;
    } else if (t > 25000) {
        x = 25000;
        v.vz = x;
        n = (x - a->vz) >> 4;
        t = (t - a->vz) >> 4;
        v.vy = (v.vy - a->vy) * n / t + a->vy;
        v.vx = (v.vx - a->vx) * n / t + a->vx;
        cut = 1;
    }
    if (cut == 1 || len == -1) {
        d.vx = (v.vx - a->vx) >> 4;
        d.vy = (v.vy - a->vy) >> 4;
        d.vz = (v.vz - a->vz) >> 4;
        Square0(&d, &d);
        len = SquareRoot0(d.vx + d.vy + d.vz) << 4;
    }
    out->vx = v.vx;
    out->vy = v.vy;
    out->vz = v.vz;
    return len;
}

// Asks for move n (with its argument) once the move played is done and n is another: 1 if asked.
int rexthnk_ask(mgrex_work *work, int n, int arg)
{
    if (work->move_done == 1) {
        if (work->next_move != n) {
            work->next_move = n;
            work->next_arg = arg;
            work->move_done = 0;
            return 1;
        }
        return 0;
    }
    return 0;
}

// The body's and both legs' action, unless the body's is already it.
void rexthnk_action(mgrex_work *work, int action, int blend)
{
    if (work->body.head.action != action) {
        work->action = action;
        GM_ConfigObjectAction(&work->body.head, action, 0, blend);
        GM_ConfigObjectAction(&work->lleg.head, action, 0, blend);
        GM_ConfigObjectAction(&work->rleg.head, action, 0, blend);
    }
}

// The body's and legs' actions no longer repeated.
void rexthnk_repeat_off(mgrex_work *work)
{
    if (work->body.head.m_ctrl->a.repeat == 1) {
        work->body.head.m_ctrl->a.repeat = 0;
        work->lleg.head.m_ctrl->a.repeat = 0;
        work->rleg.head.m_ctrl->a.repeat = 0;
    }
}

// The body's and legs' actions repeated, unless the body's first slot's word at its start is 1 (open-items.md).
void rexthnk_repeat_on(mgrex_work *work)
{
    if (*(int *)&work->body.head.m_ctrl->a != 1) {
        work->body.head.m_ctrl->a.repeat = 1;
        work->lleg.head.m_ctrl->a.repeat = 1;
        work->rleg.head.m_ctrl->a.repeat = 1;
    }
}

// The move (0 to 13) at each action's end (or at actions 0, 47, 49, the stomps' frames 24 and 23): start, loop, and
// asked another, its end. 0 stands, 1 walks, 2 back, 3 turns (by next_arg), 4-6 attack poses, 7-8 stomps, 9-13 others.
int rexthnk_move(mgrex_work *work)
{
    int blend;
    int action;
    int step;

    blend = 2;
    action = work->body.head.action;
    if (action != 0 && action != 47 && action != 49) {
        if (action == 13) {
            if (work->body.head.m_ctrl->a.frame != 24 && !work->body.head.action_state) {
                return 0;
            }
        } else if (action == 14) {
            if (work->body.head.m_ctrl->a.frame != 23 && !work->body.head.action_state) {
                return 0;
            }
        } else if (!work->body.head.action_state) {
            return 0;
        }
    }
    switch (work->move) {
    case 0:
        rexthnk_action(work, 0, blend);
        if (work->next_move) {
            work->move = work->next_move;
            work->move_step = 0;
            work->move_done = 0;
        } else {
            work->move_step = 1;
            work->move_done = 1;
        }
        break;
    case 1:
        step = work->next_move;
        if (step != 1) {
            if (work->body.head.action == 1 || work->body.head.action == 2) {
                rexthnk_action(work, 5, blend);
                work->move = work->next_move;
                work->move_step = 0;
                work->move_done = 0;
                break;
            }
            rexthnk_action(work, 4, blend);
            work->move = work->next_move;
            work->move_step = 0;
            work->move_done = 0;
            break;
        }
        if (work->move_step != step) {
            rexthnk_action(work, 1, blend);
            work->move_step = step;
            work->move_done = step;
            break;
        }
        if (work->body.head.action == 1 || work->body.head.action == 2) {
            rexthnk_action(work, 3, blend);
        } else {
            rexthnk_action(work, 2, blend);
        }
        break;
    case 2:
        if (work->next_move != 2) {
            if (work->body.head.action == 15 || work->body.head.action == 17) {
                rexthnk_action(work, 18, blend);
                work->move = work->next_move;
                work->move_step = 0;
                work->move_done = 0;
                break;
            }
            rexthnk_action(work, 19, blend);
            work->move = work->next_move;
            work->move_step = 0;
            work->move_done = 0;
            break;
        }
        step = 1;
        if (work->move_step != step) {
            rexthnk_action(work, 15, blend);
            work->move_step = step;
            work->move_done = step;
            break;
        }
        if (work->body.head.action == 15 || work->body.head.action == 17) {
            rexthnk_action(work, 16, 0);
        } else {
            rexthnk_action(work, 17, 0);
        }
        break;
    case 3:
        step = 1;
        if (work->move_step != step) {
            rexthnk_action(work, work->next_arg, blend);
            sound_play_kind(&work->ctrl.pos, 188, 1);
            work->move_step = step;
            work->move_done = 0;
            break;
        }
        work->ctrl.rot.vy += work->body_rots[0].vy;
        work->ctrl.turn.vy += work->body_rots[0].vy;
        if (work->ctrl.rot.vy < -2048) {
            work->ctrl.rot.vy += 4096;
        }
        if (work->ctrl.rot.vy > 2048) {
            work->ctrl.rot.vy -= 4096;
        }
        if (work->ctrl.turn.vy < -2048) {
            work->ctrl.turn.vy += 4096;
        }
        if (work->ctrl.turn.vy > 2048) {
            work->ctrl.turn.vy -= 4096;
        }
        rexthnk_action(work, 0, 0);
        work->next_move = 0;
        work->move = 0;
        work->move_step = 0;
        break;
    case 4:
        if (work->next_move != 4) {
            rexthnk_action(work, 9, blend);
            sound_play_kind(&work->ctrl.pos, 191, 1);
            work->move = work->next_move;
            work->move_step = 0;
            work->move_done = 0;
            break;
        }
        step = work->move_step;
        if (step != 1) {
            rexthnk_action(work, 6, blend);
            sound_play_kind(&work->ctrl.pos, 189, 1);
            work->move_step = 1;
            break;
        }
        rexthnk_action(work, 8, blend);
        work->move_done = step;
        break;
    case 5:
        if (work->next_move != 5) {
            rexthnk_action(work, 12, blend);
            work->move = work->next_move;
            work->move_step = 0;
            work->move_done = 0;
            break;
        }
        step = work->move_step;
        if (step != 1) {
            rexthnk_action(work, 10, blend);
            work->move_step = 1;
            break;
        }
        rexthnk_action(work, 11, blend);
        work->move_done = step;
        break;
    case 6:
        if (work->next_move != 6) {
            rexthnk_action(work, 0, blend);
            work->move = work->next_move;
            work->move_step = 0;
            work->move_done = 0;
            break;
        }
        step = work->move_step;
        if (step != 1) {
            rexthnk_action(work, 0, blend);
            work->move_step = 1;
            break;
        }
        rexthnk_action(work, 0, blend);
        work->move_done = step;
        break;
    case 7:
        if (work->next_move != 7) {
            rexthnk_repeat_on(work);
            work->move = work->next_move;
            work->move_step = 0;
            work->move_done = 0;
            break;
        }
        step = work->move_step;
        if (step != 1) {
            rexthnk_action(work, 13, blend);
            work->move_step = 1;
            break;
        }
        rexthnk_repeat_off(work);
        work->move_done = step;
        break;
    case 8:
        if (work->next_move != 8) {
            rexthnk_repeat_on(work);
            work->move = work->next_move;
            work->move_step = 0;
            work->move_done = 0;
            break;
        }
        step = work->move_step;
        if (step != 1) {
            rexthnk_action(work, 14, blend);
            work->move_step = 1;
            break;
        }
        rexthnk_repeat_off(work);
        work->move_done = step;
        break;
    case 9:
        step = 1;
        if (work->move_step != step) {
            rexthnk_action(work, 44, blend);
            work->move_step = step;
            work->move_done = 0;
            work->next_move = 0;
            break;
        }
        rexthnk_action(work, 0, blend);
        work->move = work->next_move;
        work->move_step = 0;
        work->move_done = 0;
        break;
    case 10:
        if (work->next_move != 10) {
            if (work->body.head.action == 32 || work->body.head.action == 33) {
                rexthnk_action(work, 36, blend);
                work->move = work->next_move;
                work->move_step = 0;
                work->move_done = 0;
                break;
            }
            rexthnk_action(work, 35, blend);
            work->move = work->next_move;
            work->move_step = 0;
            work->move_done = 0;
            break;
        }
        sound_play_kind(&work->ctrl.pos, 180, 1);
        step = 1;
        if (work->move_step != step) {
            rexthnk_action(work, 32, blend);
            work->move_step = step;
            work->move_done = step;
            break;
        }
        if (work->body.head.action == 32 || work->body.head.action == 33) {
            rexthnk_action(work, 34, blend);
        } else {
            rexthnk_action(work, 33, blend);
        }
        break;
    case 11:
        if (work->next_move != 11) {
            if (work->body.head.action == 37 || work->body.head.action == 39) {
                rexthnk_action(work, 40, blend);
                work->move = work->next_move;
                work->move_step = 0;
                work->move_done = 0;
                break;
            }
            rexthnk_action(work, 41, blend);
            work->move = work->next_move;
            work->move_step = 0;
            work->move_done = 0;
            break;
        }
        sound_play_kind(&work->ctrl.pos, 180, 1);
        step = 1;
        if (work->move_step != step) {
            rexthnk_action(work, 37, blend);
            work->move_step = step;
            work->move_done = step;
            break;
        }
        if (work->body.head.action == 37 || work->body.head.action == 39) {
            rexthnk_action(work, 38, 0);
        } else {
            rexthnk_action(work, 39, 0);
        }
        break;
    case 12:
        if (work->next_move != 12) {
            rexthnk_action(work, 48, blend);
            sound_play_kind(&work->ctrl.pos, 191, 1);
            work->move = work->next_move;
            work->move_step = 0;
            work->move_done = 0;
            break;
        }
        step = 1;
        if (work->move_step != step) {
            work->move_step = step;
        }
        rexthnk_action(work, 47, 0);
        work->move_done = step;
        break;
    case 13:
        if (work->next_move != 13) {
            rexthnk_action(work, 0, blend);
            sound_play_kind(&work->ctrl.pos, 191, 1);
            work->move = work->next_move;
            work->move_step = 0;
            work->move_done = 0;
            break;
        }
        step = 1;
        if (work->move_step != step) {
            work->move_step = step;
        }
        rexthnk_action(work, 49, 0);
        work->move_done = step;
        break;
    }
    return 0;
}

// Next state once the move is done (not in 3-6), by the goal: a foot within 2,500, a stomp (6); the laser (4, 3,001 to
// 14,999, within 113), guns (5, 13,001-19,999), missiles (3, 15,001-24,999, within 227) as their timers end; else 2.
// Not built: kept as assembly until it matches (open-items.md).
int rexthnk_choose(mgrex_work *work)
{
    SVECTOR goal;
    SVECTOR feet[2];
    SVECTOR d;
    int d0;
    int d1;
    int dist;
    int dir;

    if (!work->alert_hold) {
        goal = gamed_player_pos;
    } else {
        goal = work->goal;
    }
    if (work->move_done != 1) {
        return -1;
    }
    if ((unsigned)(work->state - 3) < 2 || (unsigned)(work->state - 5) < 2) {
        return -1;
    }
    geom_place(&work->ctrl.pos, &work->ctrl.rot);
    geom_transform(rexthnk_feet, feet, 2);
    d.vx = (goal.vx - feet[0].vx) >> 2;
    d.vy = 0;
    d.vz = (goal.vz - feet[0].vz) >> 2;
    d0 = vec_length(&d) << 2;
    d.vx = (goal.vx - feet[1].vx) >> 2;
    d.vy = 0;
    d.vz = (goal.vz - feet[1].vz) >> 2;
    d1 = vec_length(&d) << 2;
    if (d0 < 2500 || d1 < 2500) {
        if (d0 < d1) {
            rexthnk_ask(work, 7, 0);
        } else {
            rexthnk_ask(work, 8, 0);
        }
        work->attack_time = 26;
        work->attack = 4;
        work->attack_step = 0;
        work->state = 6;
        return 0;
    }
    if (!work->timers[3] && !work->seen) {
        dist = work->goal_dist;
        dir = work->goal_dir;
        if ((unsigned)(dist - 3001) < 11999) {
            if (abs(dir) < 113) {
                rexthnk_ask(work, 5, 0);
                work->attack_step = 0;
                work->attack_time = !var_link[1] ? 40 : 25;
                work->attack = 2;
                work->state = 4;
                return 0;
            }
        }
    }
    if (!work->timers[1] && !work->seen) {
        dist = work->goal_dist;
        dir = work->goal_dir;
        if ((unsigned)(dist - 13001) < 6999) {
            if (abs(dir) < 113) {
                rexthnk_ask(work, 6, 0);
                work->attack = 1;
                work->attack_step = 0;
                work->state = 5;
                work->attack_time = work->opt_g[0] * 2;
                return 0;
            }
        }
    }
    if (!work->timers[4] || work->seen) {
        dist = work->goal_dist;
        dir = work->goal_dir;
        if ((unsigned)(dist - 15001) < 9999) {
            if (abs(dir) < 227) {
                rexthnk_ask(work, 4, 0);
                work->attack_time = 120;
                work->attack_step = 0;
                work->attack = 3;
                work->state = 3;
                return 0;
            }
        }
    }
    work->state = 2;
    return 0;
}

// State 6, a stomp (move 7 left, 8 right): the foot's target hurts in the first frames; at 25 a wind ring, 24 the feet
// push again (and a blast target, difficulty 1-3); the leg's action again at -20, -60, -70 and -100; then state 2.
int rexthnk_stomp(mgrex_work *work)
{
    target *t;
    MATRIX *foot;
    SVECTOR at;
    MATRIX m;
    int life;
    int hit;
    int n;

    if (work->attack_time == 0) {
        work->state = 2;
        rexthnk_ask(work, 0, 0);
        return -1;
    }
    if ((unsigned)(work->move - 7) >= 2 || work->move_done != 1) {
        if (work->attack_step == 0) {
            if (work->body.head.action == 13) {
                work->feet_push[0]->class &= ~8;
            } else if (work->body.head.action == 14) {
                work->feet_push[1]->class &= ~8;
            }
            return 0;
        }
        work->state = 2;
        rexthnk_ask(work, 0, 0);
        return -1;
    }
    if (work->move == 7) {
        t = &work->feet[0];
        foot = &work->lleg.head.objs->parts[8].world;
    } else {
        t = &work->feet[1];
        foot = &work->rleg.head.objs->parts[8].world;
    }
    if (work->attack_step == 0) {
        work->attack_step = 1;
    }
    if (--work->attack_time >= 25) {
        at.vx = foot->t[0];
        at.vy = foot->t[1];
        at.vz = foot->t[2];
        GM_MoveTarget(t, &at);
        life = t->life;
        hit = target_damage(t);
        t->life = life;
    } else {
        hit = 0;
    }
    if (hit && gamed_over_state == 0) {
        work->attack_step = 2;
    }
    n = work->attack_time;
    if (n == 25) {
        SetRotMatrix(&prim_identity);
        if (work->move == 7) {
            SetTransMatrix(&work->lleg.head.objs->parts[8].world);
        } else {
            SetTransMatrix(&work->rleg.head.objs->parts[8].world);
        }
        ReadRotMatrix(&m);
        m.t[1] = 0;
        windcrcl_new(&m, 4000);
        return 0;
    }
    if (n == 24) {
        work->feet_push[0]->class |= 8;
        work->feet_push[1]->class |= 8;
        if (work->attack_step == 2) {
            work->attack_time = -1;
        }
        if (var_link[1]) {
            target_set(&rexthnk_stomp_target, 4, 0, &rexthnk_stomp_size);
            target_set_weapon(&rexthnk_stomp_target, 1, -1, 0, 0, &zero_vector);
            rexthnk_stomp_target.center.vx = foot->t[0];
            rexthnk_stomp_target.center.vy = foot->t[1];
            rexthnk_stomp_target.center.vz = foot->t[2];
            target_damage(&rexthnk_stomp_target);
            return 0;
        }
        return 0;
    }
    if (n == -20 || n == -60 || n == -70) {
        if (work->move == 7) {
            if (work->lleg.head.override == 45) {
                return 0;
            }
            GM_ConfigObjectOverride(&work->lleg.head, 45, 0, 4, 3840);
        } else {
            if (work->rleg.head.override == 46) {
                return 0;
            }
            GM_ConfigObjectOverride(&work->rleg.head, 46, 0, 4, 3840);
        }
        return 0;
    }
    if (n == -100) {
        if (gamed_over_state != 0) {
            return 0;
        }
        work->attack_time = 3;
        return 0;
    }
    if (work->move == 7) {
        if (work->lleg.head.override_state == 0) {
            return 0;
        }
        work->lleg.head.override = 0;
        work->lleg.head.m_ctrl->a.mask = 0;
        work->lleg.head.m_ctrl->b.mask = 0xFFFF;
    } else {
        if (work->rleg.head.override_state == 0) {
            return 0;
        }
        work->rleg.head.override = 0;
        work->rleg.head.m_ctrl->a.mask = 0;
        work->rleg.head.m_ctrl->b.mask = 0xFFFF;
    }
    return 0;
}

// The scratchpad while the laser's turn is worked out.
typedef struct rexthnk_aim {
    MATRIX aim;   // columns side, up and to; at part 9
    VECTOR to;    // part 9 to the point, then its unit
    VECTOR up;
    VECTOR side;
    MATRIX body;  // part 0's world, transposed
    MATRIX local; // aim in the body's frame
} rexthnk_aim;

#define REXTHNK_AIM ((rexthnk_aim *)0x1F800000)

// State 4, the laser (move 5): its point from 6,000 to the goal's side along aim_dir at 200 up to 300 by 20 (600 by 40
// on difficulty 1-3), part 9 turned to it and the laser with opt_l[8]'s damage; then state 2 and timers[3] opt_l[1].
int rexthnk_laser(mgrex_work *work)
{
    SVECTOR goal;
    SVECTOR start;
    dg_obj *objs;
    int yaw;
    int pitch;
    int x;
    int z;
    int y;
    int a;
    int speed;

    goal = work->goal;
    goal.vy = 0;
    if (work->attack_step == 0) {
        start = zero_vector;
        geom_place(&goal, &work->ctrl.rot);
        if (work->goal_dir > 0) {
            start.vx = -6000;
            start.vz = 0;
            work->aim_speed = 200;
            work->aim_dir = work->heading + 1024;
        } else {
            start.vx = 6000;
            start.vz = 0;
            work->aim_speed = 200;
            work->aim_dir = work->heading - 1024;
        }
        geom_transform(&start, &work->aim_point, 1);
        work->laser = 0;
        work->attack_step = 1;
    }
    objs = work->body.head.objs;
    REXTHNK_AIM->to.vx = (work->aim_point.vx - objs->parts[9].world.t[0]) >> 2;
    REXTHNK_AIM->to.vy = (work->aim_point.vy - objs->parts[9].world.t[1]) >> 2;
    REXTHNK_AIM->to.vz = (work->aim_point.vz - objs->parts[9].world.t[2]) >> 2;
    OuterProduct12(&rexthnk_up, &REXTHNK_AIM->to, &REXTHNK_AIM->side);
    VectorNormal(&REXTHNK_AIM->side, &REXTHNK_AIM->side);
    VectorNormal(&REXTHNK_AIM->to, &REXTHNK_AIM->to);
    OuterProduct12(&REXTHNK_AIM->to, &REXTHNK_AIM->side, &REXTHNK_AIM->up);
    REXTHNK_AIM->aim.m[0][0] = REXTHNK_AIM->side.vx;
    REXTHNK_AIM->aim.m[0][1] = REXTHNK_AIM->up.vx;
    REXTHNK_AIM->aim.m[0][2] = REXTHNK_AIM->to.vx;
    REXTHNK_AIM->aim.m[1][0] = REXTHNK_AIM->side.vy;
    REXTHNK_AIM->aim.m[1][1] = REXTHNK_AIM->up.vy;
    REXTHNK_AIM->aim.m[1][2] = REXTHNK_AIM->to.vy;
    REXTHNK_AIM->aim.m[2][0] = REXTHNK_AIM->side.vz;
    REXTHNK_AIM->aim.m[2][1] = REXTHNK_AIM->up.vz;
    REXTHNK_AIM->aim.m[2][2] = REXTHNK_AIM->to.vz;
    REXTHNK_AIM->aim.t[0] = objs->parts[9].world.t[0];
    REXTHNK_AIM->aim.t[1] = objs->parts[9].world.t[1];
    REXTHNK_AIM->aim.t[2] = objs->parts[9].world.t[2];
    REXTHNK_AIM->body = work->body.head.objs->parts[0].world;
    matrix_transpose(&REXTHNK_AIM->body, &REXTHNK_AIM->body);
    MulMatrix0(&REXTHNK_AIM->body, &REXTHNK_AIM->aim, &REXTHNK_AIM->local);
    x = REXTHNK_AIM->local.m[0][2];
    z = REXTHNK_AIM->local.m[2][2];
    y = REXTHNK_AIM->local.m[1][2];
    yaw = ratan2(x, z) & 0xFFF;
    pitch = ratan2(-y, SquareRoot0(x * x + z * z)) & 0xFFF;
    if (pitch > 2048) {
        pitch -= 4096;
    }
    if (yaw > 2048) {
        yaw -= 4096;
    }
    work->aim_turn.vx = pitch;
    work->aim_turn.vy = yaw;
    work->aim_turn.vz = 0;
    if (work->attack_time == 0) {
        work->state = 2;
        work->aim_turn = zero_vector;
        work->aim_turn.pad = 0;
        work->timers[3] = work->opt_l[1];
        return -1;
    }
    if (work->move != 5 || work->move_done != 1) {
        if (work->attack_step == 1) {
            work->aim_dir = ratan2(work->goal.vx - work->aim_point.vx, work->goal.vz - work->aim_point.vz);
            return 0;
        }
        work->state = 2;
        work->aim_turn = zero_vector;
        work->aim_turn.pad = 0;
        work->timers[3] = work->opt_l[1];
        return -1;
    }
    a = work->aim_dir;
    speed = work->aim_speed;
    work->attack_step = 2;
    work->aim_point.vx += rsin(a) * speed / 4096;
    work->aim_point.vz += rcos(a) * speed / 4096;
    work->aim_turn.pad = 1;
    if (var_link[1] == 0) {
        work->aim_speed = approach_step(work->aim_speed, 300, 20);
    } else {
        work->aim_speed = approach_step(work->aim_speed, 600, 40);
    }
    if (work->laser == 0) {
        work->laser = mg_laser_new(&work->body.head.objs->parts[9].world, 2, work->opt_l[8], work->attack_time - 1);
    }
    work->attack_time--;
    return 0;
}

// State 5, the guns (move 6): their point from 5,000 short of the goal along aim_dir (200, 400 on difficulty 1-3); each
// (opt_g[2] + 1) / 2 frames a shot by turns (sound 196, opt_g[9] to [12]); then state 2 and timers[1] opt_g[1].
int rexthnk_guns(mgrex_work *work)
{
    SVECTOR start;
    SVECTOR turn;
    SVECTOR muzzle;
    SVECTOR aim;
    MATRIX m;
    int a;
    int speed;
    int dx;
    int dz;

    if (work->attack_time == 0) {
        work->state = 2;
        work->timers[1] = work->opt_g[1];
        return -1;
    }
    if (work->move != 6 || work->move_done != 1) {
        if (work->attack_step == 0) {
            return 0;
        }
        work->state = 2;
        work->timers[1] = work->opt_g[1];
        return -1;
    }
    if (work->attack_step == 0) {
        turn = zero_vector;
        turn.vy = work->goal_dir + work->heading;
        geom_place(&work->ctrl.pos, &turn);
        start = zero_vector;
        start.vz = work->goal_dist - 5000;
        geom_transform(&start, &work->aim_point, 1);
        work->aim_speed = !var_link[1] ? 200 : 400;
        work->aim_dir = turn.vy;
        work->attack_step = 1;
        work->aim_point.vy = work->goal.vy;
        work->opt_g[5] = work->body_adjust[2].vy;
    }
    if (work->attack_step == 1) {
        geom_set_matrix(&work->body.head.objs->parts[2].world);
        if (work->attack_time & 1) {
            geom_transform(&work->g_at[0], &muzzle, 1);
            aim = zero_vector;
            aim.vx = var_link[1] == 0 ? 800 : 0;
        } else {
            geom_transform(&work->g_at[1], &muzzle, 1);
            aim = zero_vector;
            aim.vx = var_link[1] == 0 ? -800 : 0;
        }
        geom_place(&work->aim_point, &work->ctrl.rot);
        geom_transform(&aim, &aim, 1);
        rexthnk_look_at(&muzzle, &aim, &m);
        RotMatrixY(work->body_adjust[2].vy - work->opt_g[5], &m);
        sound_play_kind(&muzzle, 196, 1);
        bullet_new_full(1312, &m, 2, 1, 0, work->opt_g[9], work->opt_g[10], work->opt_g[11], work->opt_g[12]);
        work->attack_time--;
        if (work->attack_step == 1) {
            a = work->aim_dir;
            speed = work->aim_speed;
            work->aim_point.vx += rsin(a) * speed / 4096;
            work->aim_point.vz += rcos(a) * speed / 4096;
            dx = gamed_player_pos.vx - work->aim_point.vx;
            dz = gamed_player_pos.vz - work->aim_point.vz;
            if (abs(dx) < 5000 && abs(dz) < 5000) {
                mg_laser_near = 45;
            }
        }
    }
    if (++work->attack_step >= (work->opt_g[2] + 1) / 2) {
        work->attack_step = 1;
    }
    return 0;
}

// State 3, the missiles (move 4) from the goal's side: at count 110 a hatch blown off (three a side), at 100, 80 and 60
// a homing missile at aim_point (the goal at the start) from the next of three places; then state 2 and timers[4] 60.
int rexthnk_missiles(mgrex_work *work)
{
    MATRIX m;
    MATRIX rot;
    SVECTOR turn;
    SVECTOR *at;
    MATRIX *part;
    SVECTOR *place;

    if (work->attack_time == 0) {
        work->state = 2;
        work->timers[4] = 60;
        return -1;
    }
    if (work->move != 4 || work->move_done != 1) {
        if (work->attack_step == 0) {
            return 0;
        }
        work->state = 2;
        work->timers[4] = 60;
        return -1;
    }
    if (work->attack_step == 0) {
        work->aim_point = work->goal;
        if (work->goal_dir > 0) {
            work->attack_step = 1;
            if (++work->hatches[2] >= 3) {
                work->hatches[2] = 0;
            }
        } else {
            work->attack_step = 2;
            if (++work->hatches[3] >= 3) {
                work->hatches[3] = 0;
            }
        }
    }
    if (work->attack_time == 110 || work->attack_time == 100 || work->attack_time == 80 || work->attack_time == 60) {
        if (work->attack_step == 1) {
            at = &rexthnk_hatch_l;
            part = &work->lleg.head.objs->parts[1].world;
            place = &rexthnk_launch_l[work->hatches[2]];
        } else {
            at = &rexthnk_hatch_r;
            part = &work->rleg.head.objs->parts[1].world;
            place = &rexthnk_launch_r[work->hatches[3]];
        }
        if (work->attack_time == 110) {
            if (work->attack_step == 1) {
                if (work->hatches[0] < 3) {
                    GM_FreeObject(&work->l_hatch);
                    object_init(&work->l_hatch, name_code(rexthnk_hatch_name) + work->hatches[0], 349, 0);
                    GM_ConfigObjectLight(&work->l_hatch, work->light);
                    GM_ConfigObjectRoot(&work->l_hatch, &work->lleg.head, 1);
                    turn = *at;
                    if (work->hatches[0]) {
                        turn.vy = 400;
                    } else {
                        turn.vy = -400;
                    }
                    RotMatrix_gte(&turn, &rot);
                    geom_set_matrix(part);
                    geom_move(place);
                    ReadRotMatrix(&m);
                    MulMatrix0(&m, &rot, &m);
                    mg_hatch_new(&m);
                    work->hatches[0]++;
                }
            } else {
                if (work->hatches[1] < 3) {
                    GM_FreeObject(&work->r_hatch);
                    object_init(&work->r_hatch, name_code(rexthnk_hatch_name) + work->hatches[1], 349, 0);
                    GM_ConfigObjectLight(&work->r_hatch, work->light);
                    GM_ConfigObjectRoot(&work->r_hatch, &work->rleg.head, 1);
                    turn = *at;
                    if (work->hatches[1]) {
                        turn.vy = -400;
                    } else {
                        turn.vy = 400;
                    }
                    RotMatrix_gte(&turn, &rot);
                    geom_set_matrix(part);
                    geom_move(place);
                    ReadRotMatrix(&m);
                    MulMatrix0(&m, &rot, &m);
                    mg_hatch_new(&m);
                    work->hatches[1]++;
                }
            }
        } else {
            RotMatrix_gte(at, &rot);
            geom_set_matrix(part);
            geom_move(place);
            ReadRotMatrix(&m);
            MulMatrix0(&m, &rot, &m);
            hmissile_new(&m, &work->goal, 2);
        }
    }
    work->attack_time--;
    return 0;
}

// Both feet stomping at once (move 0 done: the state 2, the feet pushing (class 8)); each foot's target hurts with its
// place; a hit, unless the game is over or a ration is about to be used, ends it. No caller found (open-items.md).
int rexthnk_stomp_both(mgrex_work *work)
{
    SVECTOR at;
    MATRIX *m;
    int hit;

    if (work->move == 0 && work->move_done == 1) {
        work->state = 2;
        work->feet_push[0]->class = 8;
        work->feet_push[1]->class = 8;
        rexthnk_ask(work, 0, 0);
        return -1;
    }
    if (work->attack_step == 0) {
        work->attack_step = 1;
    }
    work->attack_time--;
    m = &work->lleg.head.objs->parts[8].world;
    at.vx = m->t[0];
    at.vy = m->t[1];
    at.vz = m->t[2];
    GM_MoveTarget(&work->feet[0], &at);
    m = &work->rleg.head.objs->parts[8].world;
    at.vx = m->t[0];
    at.vy = m->t[1];
    at.vz = m->t[2];
    GM_MoveTarget(&work->feet[1], &at);
    hit = target_damage(&work->feet[0]);
    hit += target_damage(&work->feet[1]);
    if (hit && gamed_over_state == 0 && !snake_ration_ready()) {
        work->attack_time = -1;
    }
    return 0;
}

// m at from, its z towards to (its y up).
void rexthnk_look_at(SVECTOR *from, SVECTOR *to, MATRIX *m)
{
    VECTOR z;
    VECTOR y;
    VECTOR x;

    m->t[0] = from->vx;
    m->t[1] = from->vy;
    m->t[2] = from->vz;
    z.vx = to->vx - from->vx;
    z.vy = to->vy - from->vy;
    z.vz = to->vz - from->vz;
    OuterProduct12(&rexthnk_up_2, &z, &x);
    VectorNormal(&x, &x);
    VectorNormal(&z, &z);
    OuterProduct12(&z, &x, &y);
    m->m[0][0] = x.vx;
    m->m[0][1] = y.vx;
    m->m[0][2] = z.vx;
    m->m[1][0] = x.vy;
    m->m[1][1] = y.vy;
    m->m[1][2] = z.vy;
    m->m[2][0] = x.vz;
    m->m[2][1] = y.vz;
    m->m[2][2] = z.vz;
}
