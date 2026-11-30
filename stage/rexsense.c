// REX's senses (s17a, s17ar), for mgrex.c: its search for the player (the radar cone, sight, the alert and its
// search route), its head's and guns' aim, a Stinger missile's hits on its boxes, and its walls in the map.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "prim.h"
#include "control.h"
#include "map.h"
#include "object.h"
#include "motion.h"
#include "target.h"
#include "hzd.h"
#include "line.h"
#include "geom.h"
#include "matrix.h"
#include "sound.h"
#include "gamed.h"
#include "approach.h"
#include "gcl.h"
#include "util.h"
#include "amissile.h"
#include "stagegeom.h"
#include "mgrex.h"

extern int GM_GameStatus;
extern SVECTOR gamed_player_pos;
extern SVECTOR zero_vector;

// A box of REX's a Stinger missile blows up in: its middle (moved from its part, turned by rot) and half its size.
typedef struct {
    SVECTOR move;
    SVECTOR size;
    SVECTOR rot;
    int part;
} rexsense_box;

// A box's matrix, made in the scratchpad.
typedef struct {
    SVECTOR *size;
    MATRIX m;
} rexsense_box_matrix;

// In each stage's data:
extern rexsense_box rexsense_boxes_l[2];        // on the left leg, the right, the body
extern rexsense_box rexsense_boxes_r[2];
extern rexsense_box rexsense_boxes_body[7];
extern SVECTOR rexsense_walls_2[8];             // the walls' corners: on the body's parts 2, 4, 6 and 8, the legs'
extern SVECTOR rexsense_walls_4[4];             // parts 1 and 7 (pad their y) and the feet (part 8)
extern SVECTOR rexsense_walls_6[5];
extern SVECTOR rexsense_walls_8[4];
extern SVECTOR rexsense_walls_l1[4];
extern SVECTOR rexsense_walls_l7[4];
extern SVECTOR rexsense_walls_r1[4];
extern SVECTOR rexsense_walls_r7[4];
extern SVECTOR rexsense_walls_lf[4];
extern SVECTOR rexsense_walls_rf[4];
extern SVECTOR rexsense_view_a;                 // the radar's turn from its part: 0, 0, 0 (both)
extern SVECTOR rexsense_view_b;
extern SVECTOR rexsense_places[14];             // the search route

// 1 if the line from a to b is blocked anywhere (line_test in pieces of 20,000 / 4, the last to b); else 0.
int rexsense_line_test(hzd_handler *hzd, SVECTOR *a, SVECTOR *b, int flags, int mask)
{
    SVECTOR p;
    SVECTOR q;
    SVECTOR step;
    int dx;
    int dy;
    int dz;
    int len;
    int n;
    int done;
    int i;

    dx = (b->vx - a->vx) / 4;
    dy = (b->vy - a->vy) / 4;
    dz = (b->vz - a->vz) / 4;
    len = SquareRoot0(dx * dx + dy * dy + dz * dz) * 4;
    n = len / 20000 + 1;
    step.vx = dx / n;
    step.vy = dy / n;
    step.vz = dz / n;
    done = 0;
    p = *a;
    q = *a;
    q.vx += step.vx;
    q.vy += step.vy;
    q.vz += step.vz;
    for (i = 0; i < n; i++) {
        done += 20000;
        if (len < done) {
            q = *b;
        }
        if (line_test(hzd, &p, &q, flags, mask)) {
            return 1;
        }
        p.vx += step.vx;
        p.vy += step.vy;
        p.vz += step.vz;
        q.vx += step.vx;
        q.vy += step.vy;
        q.vz += step.vz;
    }
    return 0;
}

// rexsense_line_test, but 0 while the player is within x -16,000 to 16,000, y 0 up and z -28,000 to 27,000. No
// caller found (open-items.md).
int rexsense_line_test_out(hzd_handler *hzd, SVECTOR *a, SVECTOR *b, int flags, int mask)
{
    if ((unsigned short)(gamed_player_pos.vx + 16000) <= 32000 && gamed_player_pos.vy >= 0 &&
        (unsigned short)(gamed_player_pos.vz + 28000) <= 55000) {
        return 0;
    }
    return rexsense_line_test(hzd, a, b, flags, mask);
}

// A Stinger missile in flight inside one of REX's eleven boxes blows up; on difficulty 1 to 3 REX is then alert
// with the player's place as its goal.
void rexsense_stinger_hits(mgrex_work *work)
{
    rexsense_box_matrix *b;
    rexsense_box *e;
    dg_obj *objs;
    MATRIX *world;
    SVECTOR *size;
    VECTOR *v;
    int sx;
    int sy;
    int sz;
    int i;
    int n;

    amissile_blow = 0;
    if (!amissile_flying) {
        return;
    }
    v = (VECTOR *)0x1F800000;
    b = (rexsense_box_matrix *)(v + 1);
    n = 0;
    objs = work->lleg.head.objs;
    for (e = rexsense_boxes_l, i = 0; i < 2; i++, b++, e++) {
        world = &objs->parts[e->part].world;
        RotMatrix_gte(&e->rot, &b->m);
        b->m.t[0] = b->m.t[1] = b->m.t[2] = 0;
        CompMatrix(world, &b->m, &b->m);
        geom_set_matrix(&b->m);
        geom_move(&e->move);
        ReadRotMatrix(&b->m);
        b->size = &e->size;
        n++;
    }
    objs = work->rleg.head.objs;
    for (e = rexsense_boxes_r, i = 0; i < 2; i++, b++, e++) {
        world = &objs->parts[e->part].world;
        RotMatrix_gte(&e->rot, &b->m);
        b->m.t[0] = b->m.t[1] = b->m.t[2] = 0;
        CompMatrix(world, &b->m, &b->m);
        geom_set_matrix(&b->m);
        geom_move(&e->move);
        ReadRotMatrix(&b->m);
        b->size = &e->size;
        n++;
    }
    objs = work->body.head.objs;
    for (e = rexsense_boxes_body, i = 0; i < 7; i++, b++, e++) {
        world = &objs->parts[e->part].world;
        RotMatrix_gte(&e->rot, &b->m);
        b->m.t[0] = b->m.t[1] = b->m.t[2] = 0;
        CompMatrix(world, &b->m, &b->m);
        geom_set_matrix(&b->m);
        geom_move(&e->move);
        ReadRotMatrix(&b->m);
        b->size = &e->size;
        n++;
    }
    b = (rexsense_box_matrix *)(v + 1);
    for (i = n; i > 0; b++, i--) {
        matrix_transpose(&b->m, &b->m);
        v->vx = amissile_pos.vx - b->m.t[0];
        v->vy = amissile_pos.vy - b->m.t[1];
        v->vz = amissile_pos.vz - b->m.t[2];
        ApplyMatrixLV(&b->m, v, v);
        size = b->size;
        sx = size->vx;
        sy = size->vy;
        sz = size->vz;
        if (v->vx < sx && -sx < v->vx && v->vy < sy && -sy < v->vy && v->vz < sz && -sz < v->vz) {
            amissile_blow = 1;
            if (var_link[1]) {
                rexsense_alert(work, 2);
                work->goal = gamed_player_control->pos;
            }
        }
    }
}

// n walls from n corners (src, turned into pts): each to the next and the last back to the first, y each corner's
// pad, 2,000 high.
void rexsense_walls_up(hzd_rec *out, SVECTOR *pts, SVECTOR *src, int n)
{
    SVECTOR *p;
    SVECTOR *next;
    int i;

    p = pts;
    for (i = n; i > 0; i--) {
        *p++ = *src++;
    }
    geom_transform(pts, pts, n);
    p = pts;
    next = pts + 1;
    for (i = n; i > 0; p++, i--, out++, next++) {
        if (i == 1) {
            next = pts;
        }
        out->x0 = p->vx;
        out->z0 = p->vz;
        out->y0 = p->pad;
        out->h0 = 2000;
        out->x1 = next->vx;
        out->z1 = next->vz;
        out->y1 = next->pad;
        out->h1 = 2000;
    }
}

// hzd_order_wall for n walls.
void rexsense_walls_order(hzd_rec *in, hzd_rec *out, int n)
{
    for (; n > 0; in++, n--, out++) {
        hzd_order_wall(in, out);
    }
}

// REX's 37 walls in walls, from its body's parts 2, 4, 6 and 8 and each leg's parts 1 and 7.
void rexsense_walls(mgrex_work *work, hzd_rec *walls)
{
    geom_set_matrix(&work->body.head.objs->parts[2].world);
    rexsense_walls_up((hzd_rec *)0x1F800040, (SVECTOR *)0x1F800000, rexsense_walls_2, 8);
    rexsense_walls_order((hzd_rec *)0x1F800040, walls, 8);
    walls += 8;
    geom_set_matrix(&work->body.head.objs->parts[4].world);
    rexsense_walls_up((hzd_rec *)0x1F800040, (SVECTOR *)0x1F800000, rexsense_walls_4, 4);
    rexsense_walls_order((hzd_rec *)0x1F800040, walls, 4);
    walls += 4;
    geom_set_matrix(&work->body.head.objs->parts[6].world);
    rexsense_walls_up((hzd_rec *)0x1F800040, (SVECTOR *)0x1F800000, rexsense_walls_6, 5);
    rexsense_walls_order((hzd_rec *)0x1F800040, walls, 5);
    walls += 5;
    geom_set_matrix(&work->body.head.objs->parts[8].world);
    rexsense_walls_up((hzd_rec *)0x1F800040, (SVECTOR *)0x1F800000, rexsense_walls_8, 4);
    rexsense_walls_order((hzd_rec *)0x1F800040, walls, 4);
    walls += 4;
    geom_set_matrix(&work->lleg.head.objs->parts[1].world);
    rexsense_walls_up((hzd_rec *)0x1F800040, (SVECTOR *)0x1F800000, rexsense_walls_l1, 4);
    rexsense_walls_order((hzd_rec *)0x1F800040, walls, 4);
    walls += 4;
    geom_set_matrix(&work->lleg.head.objs->parts[7].world);
    rexsense_walls_up((hzd_rec *)0x1F800040, (SVECTOR *)0x1F800000, rexsense_walls_l7, 4);
    rexsense_walls_order((hzd_rec *)0x1F800040, walls, 4);
    walls += 4;
    geom_set_matrix(&work->rleg.head.objs->parts[1].world);
    rexsense_walls_up((hzd_rec *)0x1F800040, (SVECTOR *)0x1F800000, rexsense_walls_r1, 4);
    rexsense_walls_order((hzd_rec *)0x1F800040, walls, 4);
    walls += 4;
    geom_set_matrix(&work->rleg.head.objs->parts[7].world);
    rexsense_walls_up((hzd_rec *)0x1F800040, (SVECTOR *)0x1F800000, rexsense_walls_r7, 4);
    rexsense_walls_order((hzd_rec *)0x1F800040, walls, 4);
}

// As rexsense_walls_up with y each corner's turned y, 3,000 high.
void rexsense_walls_low(hzd_rec *out, SVECTOR *pts, SVECTOR *src, int n)
{
    SVECTOR *p;
    SVECTOR *next;
    int i;

    p = pts;
    for (i = n; i > 0; i--) {
        *p++ = *src++;
    }
    geom_transform(pts, pts, n);
    p = pts;
    next = pts + 1;
    for (i = n; i > 0; p++, i--, out++, next++) {
        if (i == 1) {
            next = pts;
        }
        out->x0 = p->vx;
        out->z0 = p->vz;
        out->y0 = p->vy;
        out->h0 = 3000;
        out->x1 = next->vx;
        out->z1 = next->vz;
        out->y1 = next->vy;
        out->h1 = 3000;
    }
}

// The feet's 8 walls in walls (each leg's part 8).
void rexsense_feet_walls(mgrex_work *work, hzd_rec *walls)
{
    geom_set_matrix(&work->lleg.head.objs->parts[8].world);
    rexsense_walls_low((hzd_rec *)0x1F800040, (SVECTOR *)0x1F800000, rexsense_walls_lf, 4);
    rexsense_walls_order((hzd_rec *)0x1F800040, walls, 4);
    walls += 4;
    geom_set_matrix(&work->rleg.head.objs->parts[8].world);
    rexsense_walls_low((hzd_rec *)0x1F800040, (SVECTOR *)0x1F800000, rexsense_walls_rf, 4);
    rexsense_walls_order((hzd_rec *)0x1F800040, walls, 4);
}

// The alert level (0 none, 1 searching, 2 alert) for 255 frames; turning alert from mode 3 on, voice 128 or 129 at
// the pit; while alert_hold runs, 1 at most.
void rexsense_alert(mgrex_work *work, int alert)
{
    SVECTOR pos;
    int voice;

    if (alert == 2 && work->alert != alert && work->mode >= 3) {
        voice = rand_below(2) ? 128 : 129;
        pos.vx = work->pit_liq.head.objs->parts[1].world.t[0];
        pos.vy = work->pit_liq.head.objs->parts[1].world.t[1];
        pos.vz = work->pit_liq.head.objs->parts[1].world.t[2];
        sound_play_kind(&pos, voice, 1);
    }
    work->alert = alert;
    work->alert_time = 255;
    if (work->alert_hold && work->alert == 2) {
        work->alert = 1;
        work->alert_time = 255;
    }
}

// Each frame: the player seen in the eye's cone (30,000 long, 1,000 while alert_hold runs; 'e' wide), or the sight
// ending within 1,500 before mode 3, makes the goal; its distance and turn, the search and the alert's end; the look.
// Not built: kept as assembly until it matches (open-items.md).
void rexsense_search(mgrex_work *work)
{
    MATRIX r;
    SVECTOR eye;
    SVECTOR view;
    VECTOR sq;
    VECTOR d;
    SVECTOR hit;
    VECTOR d2;
    VECTOR sq2;
    MATRIX *m;
    control *pc;
    dg_obj *objs;
    int seen;
    int x;
    int y;
    int z;
    int yaw;
    int pitch;
    int dist;
    int goal_dist;
    int alert;
    int a;
    int to;
    int dir;

    seen = 0;
    if (work->alert_hold) {
        work->alert_hold--;
        work->alert = 1;
        work->alert_time = 255;
    }
    m = work->f1A28;
    eye.vx = r.t[0] = m->t[0];
    eye.vy = r.t[1] = m->t[1];
    eye.vz = r.t[2] = m->t[2];
    if (work->mode < 3) {
        RotMatrix_gte(&rexsense_view_a, &r);
        if (GM_GameStatus & 1) {
            work->alert_hold = 1;
        }
    } else {
        RotMatrix_gte(&rexsense_view_b, &r);
        if (GM_GameStatus & 2) {
            work->alert_hold = 90;
        }
    }
    MulMatrix2(m, &r);
    x = r.m[0][2];
    z = r.m[2][2];
    y = r.m[1][2];
    view.vy = ratan2(x, z);
    view.vx = ratan2(-y, SquareRoot0(x * x + z * z));
    view.pad = 30000;
    if (work->alert_hold == 0) {
        stagegeom_to_local(&r, &gamed_player_control->pos, &d);
        d.vx >>= 2;
        d.vy >>= 2;
        d.vz >>= 2;
        Square0(&d, &sq);
        yaw = ratan2(d.vx, d.vz) & 0xFFF;
        pitch = ratan2(-d.vy, SquareRoot0(sq.vx + sq.vz)) & 0xFFF;
        dist = SquareRoot0(sq.vx + sq.vy + sq.vz) << 2;
        if (yaw >= 2048) {
            yaw -= 4096;
        }
        if (pitch >= 2048) {
            pitch -= 4096;
        }
        work->seen = 0;
        if (abs(yaw) < work->opt_e[1] / 2 && abs(pitch) < work->opt_e[2] / 2 && dist < 30000) {
            if (!rexsense_line_test(work->ctrl.map->hzd, &eye, &gamed_player_control->pos, 15, 2)) {
                work->goal = gamed_player_control->pos;
                rexsense_alert(work, 2);
                seen = 1;
            } else if (work->mode < 3) {
                line_hit_point(&hit);
                pc = gamed_player_control;
                if (((pc->pos.vx - hit.vx) >> 2) * ((pc->pos.vx - hit.vx) >> 2) +
                    ((pc->pos.vy - hit.vy) >> 2) * ((pc->pos.vy - hit.vy) >> 2) +
                    ((pc->pos.vz - hit.vz) >> 2) * ((pc->pos.vz - hit.vz) >> 2) <= 140624) {
                    work->goal = pc->pos;
                    rexsense_alert(work, 2);
                    seen = 1;
                    work->seen = seen;
                }
            }
        }
        GM_ConfigControlAttribute(&work->ctrl2, 5);
        GM_ConfigControlRadarparam(&work->ctrl2, view.vy, view.pad, work->opt_e[1], 0);
    } else {
        GM_ConfigControlAttribute(&work->ctrl2, 1);
        GM_ConfigControlRadarparam(&work->ctrl2, view.vy, 1000, work->opt_e[1], 0);
    }
    objs = work->body.head.objs;
    work->ctrl2.pos = eye;
    work->ctrl2.pos.vy = gamed_player_control->pos.vy;
    a = work->heading;
    d2.vx = (work->goal.vx - objs->parts[4].world.t[0]) >> 2;
    d2.vy = (work->goal.vy - objs->parts[4].world.t[1]) >> 2;
    d2.vz = (work->goal.vz - objs->parts[4].world.t[2]) >> 2;
    Square0(&d2, &sq2);
    goal_dist = SquareRoot0(sq2.vx + sq2.vz) << 2;
    dir = ((ratan2(d2.vx, d2.vz) & 0xFFF) - a) & 0xFFF;
    if (dir >= 2048) {
        dir -= 4096;
    }
    alert = work->alert;
    work->goal_dir = dir;
    work->goal_dist = goal_dist;
    switch (alert) {
    case 0:
        if (work->move == 0) {
            int dx;
            int dy;
            int dz;

            to = (work->search_time & 0xFF) > 128 ? work->heading + 300 : work->heading - 300;
            work->look.vy = approach_step(work->look.vy, to, 5);
            dx = (work->goal.vx - eye.vx) / 4;
            dy = (work->goal.vy - eye.vy) / 4;
            dz = (work->goal.vz - eye.vz) / 4;
            work->look.vx = ratan2(-dy, SquareRoot0(dx * dx + dz * dz));
            work->look.vz = 0;
            if (--work->search_time <= 0) {
                if (work->search_place == -1) {
                    rexsense_nearest(work, &work->goal);
                } else {
                    work->search_place += work->search_step;
                    if (work->search_place < 0) {
                        work->search_place = 13;
                    } else if (work->search_place >= 14) {
                        work->search_place = 0;
                    }
                }
                work->goal = rexsense_places[work->search_place];
                work->search_time = 256;
            }
        } else {
            work->look.vy = work->heading;
        }
        break;
    case 1:
        if (work->move == 0) {
            to = (work->search_time & 0xFF) > 128 ? work->heading + 300 : work->heading - 300;
            work->look.vy = approach_step(work->look.vy, to, 5);
            work->look.vx = 300;
            if (--work->search_time <= 0) {
                work->search_time = 255;
            }
        } else {
            work->look.vy = work->heading;
        }
        if (--work->alert_time < 0) {
            work->alert = 0;
            work->alert_time = 0;
        }
        work->search_place = -1;
        break;
    case 2: {
        int dx;
        int dy;
        int dz;

        dx = (work->goal.vx - eye.vx) / 4;
        dy = (work->goal.vy - eye.vy) / 4;
        dz = (work->goal.vz - eye.vz) / 4;
        yaw = ratan2(dx, dz);
        work->look.vx = ratan2(-dy, SquareRoot0(dx * dx + dz * dz));
        work->look.vy = yaw;
        work->look.vz = 0;
        work->ctrl2.attribute |= 0x1000;
        work->goal = gamed_player_control->pos;
        if (!seen) {
            work->alert_time--;
        }
        if (--work->alert_time < 0 && work->state == 2) {
            rexsense_alert(work, 1);
        }
        work->search_place = -1;
        break;
    }
    }
    rexsense_look(work);
}

// The turns into the parts: the laser's (by 40 a frame, at once while firing) part 9, the head's part 6 (the pit's part
// 1 from mode 3), the guns' extra turn 2; after mode 0, part 8 so that 13,155 from part 7 meets the walls (f19A4).
void rexsense_aim(mgrex_work *work)
{
    MATRIX m;
    SVECTOR from;
    SVECTOR v;
    VECTOR r;
    int d;

    if (work->aim_turn.pad == 0) {
        work->aim.vx = rexsense_turn_to(work->aim.vx, work->aim_turn.vx, 40);
        work->aim.vy = rexsense_turn_to(work->aim.vy, work->aim_turn.vy, 40);
        work->aim.vz = rexsense_turn_to(work->aim.vz, work->aim_turn.vz, 40);
    } else {
        work->aim = work->aim_turn;
    }
    work->body_rots[9] = work->aim;
    work->body_rots[9].vx -= 170;
    if (work->mode < 3) {
        work->body_rots[6] = work->head_turn;
    } else {
        work->pit_liq.rots[1].vx = work->head_turn.vx;
        work->pit_liq.rots[1].vy = work->head_turn.vy;
    }
    work->body_adjust[2].vx = work->guns_turn.vx;
    work->body_adjust[2].vy = work->guns_turn.vy;
    if (work->mode != 0) {
        geom_set_matrix(&work->body.head.objs->parts[7].world);
        ReadRotMatrix(&m);
        from.vx = m.t[0];
        from.vy = m.t[1];
        from.vz = m.t[2];
        v = zero_vector;
        v.vx = -4788;
        v.vz = 13155;
        ApplyRotMatrix(&v, &r);
        r.vx += from.vx;
        r.vy += from.vy;
        r.vz += from.vz;
        d = rexthnk_clip(&from, &r, &v, 14000);
        work->f19A4.vx = rexsense_turn_to(work->f19A4.vx, -ratan2(SquareRoot0(13155 * 13155 - d * d), d), 40);
        work->f19A4.vy = rexsense_turn_to(work->f19A4.vy, -228, 5);
        work->f19A4.vz = 0;
    }
}

// The head turned towards the view (look), within 300 of its part 5 (the pit's root from mode 3), 30 a frame (feet_down
// bit 2 while it turns); the guns towards the goal from the body's part 1, within 300 across and 0 to 150 down.
void rexsense_look(mgrex_work *work)
{
    MATRIX m;
    MATRIX r;
    VECTOR d;
    VECTOR sq;
    MATRIX y;
    int yaw;
    int pitch;
    int a;
    int b;
    int c;

    RotMatrixZYX_gte(&work->look, &r);
    if (work->mode < 3) {
        m = work->body.head.objs->parts[5].world;
    } else {
        m = work->pit_liq.head.objs->parts[0].world;
    }
    matrix_transpose(&m, &m);
    MulMatrix2(&m, &r);
    a = r.m[0][2];
    b = r.m[2][2];
    c = r.m[1][2];
    yaw = ratan2(a, b) & 0xFFF;
    pitch = ratan2(-c, SquareRoot0(a * a + b * b)) & 0xFFF;
    if (pitch > 2048) {
        pitch -= 4096;
    }
    if (yaw > 2048) {
        yaw -= 4096;
    }
    if (yaw < -300) {
        yaw = -300;
    } else if (yaw > 300) {
        yaw = 300;
    }
    if (pitch < -300) {
        pitch = -300;
    } else if (pitch > 300) {
        pitch = 300;
    }
    if (work->head_turn.vy != yaw) {
        work->feet_down |= 4;
    }
    work->head_turn.vx = rexsense_turn_to(work->head_turn.vx, pitch, 30);
    work->head_turn.vy = rexsense_turn_to(work->head_turn.vy, yaw, 30);
    work->head_turn.vz = rexsense_turn_to(work->head_turn.vz, 0, 30);
    y = prim_identity;
    RotMatrixY(work->heading, &y);
    y.t[0] = work->body.head.objs->parts[1].world.t[0];
    y.t[1] = work->body.head.objs->parts[1].world.t[1];
    y.t[2] = work->body.head.objs->parts[1].world.t[2];
    stagegeom_to_local(&y, &work->goal, &d);
    Square0(&d, &sq);
    yaw = ratan2(d.vx, d.vz) & 0xFFF;
    pitch = ratan2(-d.vy, SquareRoot0(sq.vx + sq.vz)) & 0xFFF;
    if (pitch > 2048) {
        pitch -= 4096;
    }
    if (yaw > 2048) {
        yaw -= 4096;
    }
    if (yaw < -300) {
        yaw = -300;
    } else if (yaw > 300) {
        yaw = 300;
    }
    if (pitch < 0) {
        pitch = 0;
    } else if (pitch > 150) {
        pitch = 150;
    }
    work->guns_turn.vx = rexsense_turn_to(work->guns_turn.vx, pitch, 30);
    work->guns_turn.vy = rexsense_turn_to(work->guns_turn.vy, yaw, 30);
}

// The search route's place nearest pos (search_place), and a way along it at random (search_step 1 or -1).
void rexsense_nearest(mgrex_work *work, SVECTOR *pos)
{
    SVECTOR *p;
    int best;
    int min;
    int d;
    int i;

    best = 0;
    min = 0x7FFFFFFF;
    p = rexsense_places;
    for (i = 0; i < 14; i++, p++) {
        d = ((pos->vx - p->vx) >> 2) * ((pos->vx - p->vx) >> 2) + ((pos->vz - p->vz) >> 2) * ((pos->vz - p->vz) >> 2);
        if (d <= min) {
            min = d;
            best = i;
        }
    }
    work->search_place = best;
    work->search_step = (rand_below(2) & 1) ? 1 : -1;
}

// An angle from cur towards goal by step (the short way round), not past it.
int rexsense_turn_to(int cur, int goal, int step)
{
    int d;

    d = (goal - cur) & 0xFFF;
    if (d >= 2048) {
        d -= 4096;
    }
    goal = cur + d;
    if (cur < goal) {
        cur += step;
        if (cur < goal) {
            return cur;
        }
    } else {
        cur -= step;
        if (cur > goal) {
            return cur;
        }
    }
    return goal;
}
