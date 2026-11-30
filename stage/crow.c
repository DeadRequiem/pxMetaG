// A flock of crows (s15a, s15c): 'n' of them (24 at most) flying from point to point inside the box 's', cawing.
// Shot, one falls and blinks out; under GM_GameStatus bit 1 they drop and lie still until it clears.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "object.h"
#include "motion.h"
#include "target.h"
#include "control.h"
#include "map.h"
#include "light.h"
#include "geom.h"
#include "sound.h"
#include "gcl.h"
#include "gvd.h"
#include "util.h"

typedef struct {
    target *target;
    control ctrl;
    gm_object_full obj;
    motion_ctrl m;
    motion_joint joints[8];
    SVECTOR rots[14];
    MATRIX light[2];
    SVECTOR aim;                        // what it faces as it flies: ease moved an eighth towards goal each frame
    SVECTOR goal;
    SVECTOR ease;
    SVECTOR vel;                        // its speed in its own frame
    SVECTOR move;                       // vel turned into the world
    int side;                           // which way the next goal turns from its heading
    int timer;
    int frames;                         // counts up from a random start (not read by this file)
    int action;
    int fly_action;                     // 5 to 7
    int hit;
    int state;
    int stunned;
} crow_bird;

typedef struct {
    actor head;
    int map;
    int count;                          // 'n' (1)
    int left;                           // not yet shot
    SVECTOR center;                     // the box's middle
    SVECTOR box[2];                     // 's': its least and greatest corners
    SVECTOR area_min;                   // the box; only x and z are tested
    SVECTOR area_max;
    int proc;                           // 'i' (-1): run as a shot one reaches the ground
    int caw_a;                          // the last of each kind of caw
    int caw_b;
    int caw_a_wait;
    int caw_b_wait;
    int started;
    crow_bird birds[1];                 // count of them
} crow_work;

int GM_ConfigMotionControl(gm_object *obj, motion_ctrl *m, int name, motion_joint *a_joints, motion_joint *b_joints,
                           control *ctrl, SVECTOR *rots);

extern int GM_GameStatus;
extern SVECTOR zero_vector;
// In each stage's data:
extern unsigned char crow_model[];      // "crow"
extern char crow_file[];                // "crow.c"

// rot faces from a towards b (vx and vy).
void crow_face(SVECTOR *a, SVECTOR *b, SVECTOR *rot)
{
    SVECTOR d;
    int y;

    vec_sub(b, a, &d);
    rot->vy = ratan2(d.vx, d.vz) & 0xFFF;
    y = d.vy;
    d.vy = 0;
    rot->vx = (ratan2(vec_length(&d), y) & 0xFFF) - 1024;
}

// The script's next vectors into out, while there are any; how many.
int crow_parse_vectors(unsigned char *opt, SVECTOR *out)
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

// A new action starts; the same one ended, the state is set.
void crow_set_action(crow_bird *bird, int action, int state)
{
    if (bird->action != action) {
        bird->action = action;
        GM_ConfigObjectAction(&bird->obj.head, action, 0, 4);
    } else if (bird->obj.head.action_state == 1) {
        bird->state = state;
    }
}

// a and b made the least and greatest of each.
void crow_order(SVECTOR *a, SVECTOR *b)
{
    int v;

    if (b->vx < a->vx) {
        v = a->vx;
        a->vx = b->vx;
        b->vx = v;
    }
    if (b->vy < a->vy) {
        v = a->vy;
        a->vy = b->vy;
        b->vy = v;
    }
    if (b->vz < a->vz) {
        v = a->vz;
        a->vz = b->vz;
        b->vz = v;
    }
}

// 1 if p is within min and max on x and z, else -1.
int crow_in_area(SVECTOR *p, SVECTOR *min, SVECTOR *max)
{
    if (p->vx < min->vx || p->vx > max->vx || p->vz < min->vz || p->vz > max->vz) {
        return -1;
    }
    return 1;
}

// out at random in the box min to max, in 64ths of each side.
void crow_random_point(SVECTOR *min, SVECTOR *max, SVECTOR *out)
{
    VECTOR d;
    int rx;
    int ry;
    int rz;

    rx = rand_below(64);
    ry = rand_below(64);
    rz = rand_below(64);
    d.vx = (max->vx - min->vx) * rx >> 6;
    d.vy = (max->vy - min->vy) * ry >> 6;
    d.vz = (max->vz - min->vz) * rz >> 6;
    out->vx = min->vx + d.vx;
    out->vy = min->vy + d.vy;
    out->vz = min->vz + d.vz;
}

void crow_fly(crow_bird *bird)
{
    crow_face(&bird->ctrl.pos, &bird->aim, &bird->ctrl.turn);
    geom_place(&zero_vector, &bird->ctrl.turn);
    geom_transform(&bird->vel, &bird->move, 1);
    vec_add(&bird->ctrl.pos, &bird->move, &bird->ctrl.pos);
}

// The flock's caws, more often the more are left: three of one kind and four of another, not the same twice.
void crow_caw(crow_work *work)
{
    int r;

    if (rand_below(4096) % work->count < work->left) {
        if (work->caw_a_wait-- < 0) {
            work->caw_a_wait = rand_below(32) + 20;
            r = rand_below(4096) % 3;
            if (work->caw_a != r) {
                work->caw_a = r;
            } else {
                work->caw_a = r + 1;
                if (work->caw_a >= 3) {
                    work->caw_a = 0;
                }
            }
            sound_play_with(rand_around(32) & 0xFF, 63, work->caw_a + 181);
        }
        if (work->caw_b_wait-- < 0) {
            work->caw_b_wait = rand_below(16) + 15;
            r = rand_below(4);
            if (work->caw_b != r) {
                work->caw_b = r;
            } else {
                work->caw_b = r + 1;
                if (work->caw_b >= 4) {
                    work->caw_b = 0;
                }
            }
            sound_play_with(rand_around(32) & 0xFF, 63, work->caw_b + 185);
        }
    }
}

void crow_check_stun(crow_bird *bird)
{
    if ((GM_GameStatus & 2) && bird->stunned != 1) {
        bird->stunned = 1;
        bird->state = 10;
    }
}

// Off screen, each crow is moved only on its turns (two a frame). States: 0 to 2 flying, 3 and 4 shot and falling,
// 5 to 9 down (blinking 60 frames, then gone), 10 and 11 stunned and falling, 12 lying until the stun clears.
void crow_act(crow_work *work)
{
    SVECTOR rot;
    SVECTOR v;
    crow_bird *bird;
    int frame_a;
    int frame_b;
    int r;
    int i;

    GM_CurrentMap = work->map;
    crow_caw(work);
    bird = work->birds;
    rot.vx = 0;
    rot.vz = 0;
    v = zero_vector;
    if (!work->started) {
        work->started = 1;
        GM_ActControl(&work->birds[0].ctrl);
        object_act(&work->birds[0].obj.head);
        if (var_link[15] == 6) {
            work->birds[0].obj.head.objs->flags |= 0x100;
        } else {
            work->birds[0].obj.head.objs->flags &= ~0x100;
        }
        DG_GetLightMatrix2(&bird->ctrl.pos, bird->light);
    }
    frame_a = gv_frame_count % work->count;
    frame_b = (gv_frame_count + work->count / 2) % work->count;
    for (i = 0; i < work->count; i++, bird++) {
        if (!bird->obj.head.objs->on_screen && i != frame_a && i != frame_b) {
            continue;
        }
        bird->timer--;
        bird->frames++;
        if (!bird->stunned) {
            if (!bird->hit) {
            GM_MoveTarget(bird->target, &bird->ctrl.pos);
            if (bird->target->damaged & 4) {
                GM_ConfigControlHazard(&bird->ctrl, 50, 50, 50);
                work->left--;
                bird->vel = bird->target->hit_push;
                bird->vel.vx = rand_around(64);
                bird->vel.vy = rand_below(32) + 32;
                bird->vel.vz = rand_below(64);
                bird->hit = 1;
                bird->state = 3;
            }
            }
        } else {
            bird->target->damaged |= ~4;
        }
        switch (bird->state) {
        case 0:
            bird->timer = rand_below(256) + 30;
            crow_face(&bird->ctrl.pos, &work->center, &bird->ctrl.turn);
        case 1:
            bird->state = 2;
            bird->obj.head.m_ctrl = &bird->m;
            switch (rand_below(8)) {
            case 0:
                bird->fly_action = 7;
                break;
            case 1:
            case 2:
            case 3:
                bird->fly_action = 5;
                break;
            default:
                bird->fly_action = 6;
                break;
            }
            v.vz = rand_below(4096) + 2000;
            geom_place(&bird->ctrl.pos, &bird->ctrl.turn);
            geom_transform(&v, &bird->ease, 1);
            if (crow_in_area(&bird->ease, &work->area_min, &work->area_max) == -1) {
                v.vz = 1000;
                geom_place(&bird->ctrl.pos, &bird->ctrl.turn);
                geom_transform(&v, &bird->ease, 1);
            }
            bird->ease.vy = bird->ctrl.pos.vy + rand_around(2048);
            if (bird->ease.vy < work->box[0].vy || bird->ease.vy > work->box[1].vy) {
                bird->ease.vy = work->center.vy;
            }
            rot.vy = bird->ctrl.turn.vy;
            if (bird->side) {
                rot.vy -= 1024;
            } else {
                rot.vy += 1024;
            }
            v.vz = rand_below(2048) + 1000;
            geom_place(&bird->ease, &rot);
            geom_transform(&v, &bird->goal, 1);
            if (crow_in_area(&bird->goal, &work->area_min, &work->area_max) == -1) {
                v.vz = 1000;
                geom_place(&bird->ease, &rot);
                geom_transform(&v, &bird->goal, 1);
            } else if (vec_distance(&bird->ctrl.pos, &work->center) < 3500) {
                bird->side = 1 - bird->side;
            }
            bird->vel.vz = rand_below(64) + 100;
        case 2:
            if (vec_distance(&bird->ctrl.pos, &bird->goal) < 1000) {
                bird->state = 1;
            }
            bird->aim.vx = (bird->ease.vx * 7 + bird->goal.vx) >> 3;
            bird->aim.vy = (bird->ease.vy * 7 + bird->goal.vy) >> 3;
            bird->aim.vz = (bird->ease.vz * 7 + bird->goal.vz) >> 3;
            bird->ease = bird->aim;
            crow_fly(bird);
            crow_set_action(bird, bird->fly_action, 2);
            crow_check_stun(bird);
            break;
        case 3:
            bird->state = 4;
            GM_ConfigControlHazard(&bird->ctrl, 50, 50, 50);
            sound_play_with(0, 63, 184);
            work->caw_a_wait = 0;
            work->caw_b_wait = 0;
            break;
        case 4:
            vec_add(&bird->ctrl.pos, &bird->vel, &bird->ctrl.pos);
            bird->ctrl.turn.vx += 164;
            bird->ctrl.turn.vy += 284;
            bird->ctrl.turn.vz += 394;
            bird->vel.vx = bird->vel.vx * 15 / 16;
            bird->vel.vy -= 3;
            bird->vel.vz = bird->vel.vz * 15 / 16;
            crow_set_action(bird, 4, 4);
            if (work->caw_a_wait-- < 0) {
                work->caw_a_wait = rand_below(4) + 4;
                r = rand_below(4);
                if (work->caw_a != r) {
                    work->caw_a = r;
                } else {
                    work->caw_a = r + 1;
                    if (work->caw_a >= 4) {
                        work->caw_a = 0;
                    }
                }
                sound_play_with(rand_around(32), 63, work->caw_a + 181);
            }
            if (work->caw_b_wait-- < 0) {
                work->caw_b_wait = rand_below(4) + 4;
                r = rand_below(4);
                if (work->caw_b != r) {
                    work->caw_b = r;
                } else {
                    work->caw_b = r + 1;
                    if (work->caw_b >= 4) {
                        work->caw_b = 0;
                    }
                }
                sound_play_with(0, 63, work->caw_b + 185);
            }
            if (bird->ctrl.level_hit || bird->ctrl.pos.vy < -20000) {
                bird->state = 5;
            }
            break;
        case 5:
            bird->timer = 60;
            bird->state = 6;
            if (work->proc != -1) {
                GCL_ExecProc(work->proc, 0);
            }
        case 6:
            if (bird->timer % 4 < 2) {
                bird->obj.head.objs->flags |= 0x80;
            } else {
                bird->obj.head.objs->flags &= ~0x80;
            }
            if (bird->timer < 0) {
                bird->state = 7;
            }
            break;
        case 7:
            GM_ConfigControlHazard(&bird->ctrl, -1, -2, -1);
            bird->obj.head.objs->flags |= 0x80;
            bird->state = 8;
            break;
        case 8:
            bird->state = 9;
            break;
        case 9:
            break;
        case 10:
            bird->state = 11;
            GM_ConfigControlHazard(&bird->ctrl, 50, 50, 50);
            bird->vel.vy = rand_below(64) + 4;
            work->caw_a_wait = 0;
            work->caw_b_wait = 0;
        case 11:
            vec_add(&bird->ctrl.pos, &bird->vel, &bird->ctrl.pos);
            bird->ctrl.turn.vx += 164;
            bird->ctrl.turn.vy += 284;
            bird->ctrl.turn.vz += 394;
            bird->vel.vx = bird->vel.vx * 15 / 16;
            bird->vel.vy -= 3;
            bird->vel.vz = bird->vel.vz * 15 / 16;
            crow_set_action(bird, 4, 11);
            if (work->caw_a_wait-- < 0) {
                work->caw_a_wait = rand_below(8) + 10;
                r = rand_below(4);
                if (work->caw_a != r) {
                    work->caw_a = r;
                } else {
                    work->caw_a = r + 1;
                    if (work->caw_a >= 4) {
                        work->caw_a = 0;
                    }
                }
                sound_play_with(rand_around(32), 63, work->caw_a + 181);
            }
            if (work->caw_b_wait-- < 0) {
                work->caw_b_wait = rand_below(4) + 4;
                r = rand_below(4);
                if (work->caw_b != r) {
                    work->caw_b = r;
                } else {
                    work->caw_b = r + 1;
                    if (work->caw_b >= 4) {
                        work->caw_b = 0;
                    }
                }
                sound_play_with(rand_around(32), 63, work->caw_b + 185);
            }
            if (bird->ctrl.level_hit || bird->ctrl.pos.vy < -20000) {
                bird->ctrl.level_hit = 0;
                GM_ConfigControlHazard(&bird->ctrl, -1, -2, -1);
                bird->state = 12;
                bird->timer = rand_below(128) + 60;
                bird->ctrl.turn.vx = 0;
                bird->ctrl.turn.vz = 0;
            }
            break;
        case 12:
            crow_set_action(bird, 9, 12);
            if (bird->timer < 0 && !(GM_GameStatus & 2)) {
                bird->stunned = 0;
                bird->state = 0;
                bird->vel = zero_vector;
            }
            break;
        }
        if (bird->state != 9) {
            GM_ActControl(&bird->ctrl);
            object_act(&bird->obj.head);
            if (var_link[15] == 6) {
                bird->obj.head.objs->flags |= 0x100;
            } else {
                bird->obj.head.objs->flags &= ~0x100;
            }
            DG_GetLightMatrix2(&bird->ctrl.pos, bird->light);
        }
    }
}

int crow_init_targets(crow_work *work, int name, int map)
{
    SVECTOR size;
    crow_bird *bird;
    target *t;
    int i;

    map_from_bits(work->map);
    for (i = 0; i < work->count; i++) {
        bird = &work->birds[i];
        t = target_alloc();
        bird->target = t;
        if (t) {
            size.vx = 50;
            size.vy = 50;
            size.vz = 50;
            target_set(t, 20, 2, &size);
        }
        bird->hit = 0;
    }
    return 0;
}

int crow_init(crow_work *work, int name, int map)
{
    unsigned char *opt;
    crow_bird *bird;
    control *ctrl;
    gm_object_full *obj;
    int i;

    if ((opt = GCL_GetOption('i'))) {
        work->proc = parse_int(opt);
    } else {
        work->proc = -1;
    }
    if ((opt = GCL_GetOption('s'))) {
        crow_parse_vectors(opt, work->box);
        crow_order(&work->box[0], &work->box[1]);
        work->area_min = work->box[0];
        work->area_max = work->box[1];
        work->area_max.vy = work->box[0].vy;
        work->center.vx = (work->box[0].vx + work->box[1].vx) / 2;
        work->center.vy = (work->box[0].vy + work->box[1].vy) / 2;
        work->center.vz = (work->box[0].vz + work->box[1].vz) / 2;
    }
    work->map = map;
    for (i = 0; i < work->count; i++) {
        bird = &work->birds[i];
        ctrl = &bird->ctrl;
        if (InitControl(ctrl, name, map) < 0) {
            return -1;
        }
        GM_ConfigControlAttribute(ctrl, 0);
        GM_ConfigControlHazard(ctrl, -1, -2, -1);
        GM_ConfigControlInterp(ctrl, 4);
        ctrl->step = zero_vector;
        obj = &bird->obj;
        GM_InitObject(obj, name_code(crow_model), 557, name_code(crow_model));
        GM_ConfigObjectJoint(&obj->head);
        GM_ConfigObjectLight(&obj->head, bird->light);
        work->birds[i].obj.head.objs->flags &= ~0x80;
        GM_ConfigMotionControl(&obj->head, &bird->m, name_code(crow_model), bird->joints, 0, ctrl, bird->rots);
        GM_ConfigObjectAction(&obj->head, 0, 0, 0);
        work->birds[i].frames = rand_below(4096);
        work->birds[i].state = 0;
        crow_random_point(&work->box[0], &work->box[1], &ctrl->pos);
        bird->ctrl.rot.vx = 0;
        bird->ctrl.rot.vy = rand_below(4096);
        bird->ctrl.rot.vz = 0;
        bird->ctrl.turn = bird->ctrl.rot;
        work->birds[i].side = rand_below(2);
        work->birds[i].stunned = 0;
    }
    work->caw_a = 0;
    work->caw_b = rand_below(4);
    work->caw_a_wait = rand_below(64) + 20;
    work->caw_b_wait = rand_below(64) + 20;
    work->started = 0;
    return 0;
}

void crow_die(crow_work *work)
{
    int i;

    for (i = 0; i < work->count; i++) {
        GM_FreeObject(&work->birds[i].obj.head);
        control_free(&work->birds[i].ctrl);
        GM_FreeTarget(work->birds[i].target);
    }
}

void *crow_new(int name, int map)
{
    crow_work *work;
    unsigned char *opt;
    int n;

    if ((opt = GCL_GetOption('n'))) {
        n = parse_int(opt);
        if (n > 24) {
            n = 24;
        }
    } else {
        n = 1;
    }
    work = actor_new(6, sizeof(crow_work) - sizeof(crow_bird) + n * sizeof(crow_bird));
    if (work) {
        work->count = n;
        work->left = n;
        actor_set_routines(&work->head, (actor_routine)crow_act, (actor_routine)crow_die, crow_file);
        if (crow_init(work, name, map) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        if (crow_init_targets(work, name, map) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}
