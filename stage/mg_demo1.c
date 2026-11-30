// The Stinger demo (s17a and s17ar): the first pad aims the hidden player's Stinger, a release of button 0x80 playing a
// random sound while the stream plays; when it ends, with 'e' given, the weapon and item come back and 'e' runs.
#include "sdk.h"
#include "actor.h"
#include "pad.h"
#include "display.h"
#include "control.h"
#include "object.h"
#include "motion.h"
#include "target.h"
#include "light.h"
#include "camera.h"
#include "strctrl.h"
#include "sound.h"
#include "gamed.h"
#include "gcl.h"
#include "util.h"
#include "error.h"
#include "stageutil.h"
#include "voicesys.h"

typedef struct {
    actor head;
    int map;
    int name;                           // not read in this file
    int frame;
    int time;                           // not read in this file
    char unknown_30[8];
    int sound_wait;
    int started;                        // 1 once the stream has begun
    int buttons;
    int x;                              // the stick, -128 to 127, 0 in its middle half
    int y;
    int base;                           // 'r'
    int yaw;
    int item;                           // the weapon and item as they were
    int weapon;
    control ctrl;
    gm_object_full obj;
    motion_ctrl m;
    motion_joint joints[17];
    SVECTOR rots[17];
    MATRIX light[2];
    target *target;
    int proc;
} mg_demo1_work;

extern int GM_GameStatus;
extern gm_object *player_object;
extern int tenage_count;
extern control *tenage_ctrls[16];
// In each stage's data:
extern unsigned char mg_demo1_sounds_out[3];    // 0x88, 0x89, 0x8A (the third not read)
extern unsigned char mg_demo1_last_out;         // 0 at first
extern unsigned char mg_demo1_sounds_in[3];     // 0x84, 0x85, 0x87 (the third not read)
extern unsigned char mg_demo1_last_in;          // 0 at first
extern SVECTOR mg_demo1_size;           // 500, 500, 500
extern char mg_demo1_file[];            // "mg_demo1.c"

void snake_invert_pad(unsigned short *p);
void snake_invert_stick(unsigned char *p);
int GM_ConfigMotionControl(gm_object *obj, motion_ctrl *m, int name, motion_joint *a_joints, motion_joint *b_joints,
                           control *ctrl, SVECTOR *rots);

void mg_demo1_pad(mg_demo1_work *work)
{
    int status;
    int y;
    int x;

    status = pads[0].status;
    y = 0;
    x = 0;
    if (pads[0].analog == 2) {
        y = pads[0].raw[3];
        x = pads[0].raw[2];
        if (x >= 128) {
            x -= 192;
            if (x < 0) {
                x = 0;
            }
        } else {
            x -= 64;
            if (x > 0) {
                x = 0;
            }
        }
        if (y >= 128) {
            y -= 192;
            if (y < 0) {
                y = 0;
            }
        } else {
            y -= 64;
            if (y > 0) {
                y = 0;
            }
        }
        x *= 2;
        y *= 2;
    }
    if (x == 0 && y == 0) {
        if (status & 0x8000) {
            x = -128;
        }
        if (status & 0x2000) {
            x = 127;
        }
        if (status & 0x1000) {
            y = -128;
        }
        if (status & 0x4000) {
            y = 127;
        }
    }
    if (gamed_flags & 1) {
        snake_invert_pad((unsigned short *)&status);
        y += 128;
        snake_invert_stick((unsigned char *)&y);
        y -= 128;
    }
    work->x = x;
    work->buttons = status;
    work->y = y;
}

void mg_demo1_act(mg_demo1_work *work)
{
    control *c;
    unsigned char *p;
    int status;
    int se;
    int v;

    se = 0;
    mg_demo1_pad(work);
    work->frame++;
    work->time++;
    c = gamed_player_control;
    v = c->turn.vx;
    v += work->y / 4;
    if (v > -100) {
        v = -100;
    }
    if (v < -400) {
        v = -400;
    }
    c->turn.vx = v;
    v = work->yaw;
    v -= work->x / 4;
    if (v > 150) {
        v = 150;
    }
    if (v < -150) {
        v = -150;
    }
    work->yaw = v;
    c->turn.vy = work->base + v;
    status = strctrl_status();
    if (status == 2) {
        if ((pads[0].release & 0x80) && work->sound_wait == 0) {
            if (D_800B7534.ammo[4] <= 0) {
                switch (rand_below(2)) {
                case 0:
                    p = &mg_demo1_sounds_out[0];
                    break;
                case 1:
                    p = &mg_demo1_sounds_out[1];
                    break;
                default:
                    goto play;
                }
                se = *p;
                *p = mg_demo1_last_out;
                mg_demo1_last_out = se;
            } else {
                switch (rand_below(2)) {
                case 0:
                    p = &mg_demo1_sounds_in[0];
                    break;
                case 1:
                    p = &mg_demo1_sounds_in[1];
                    break;
                default:
                    goto play;
                }
                se = *p;
                *p = mg_demo1_last_in;
                mg_demo1_last_in = se;
            }
        play:
            sound_play_at(0, se);
            work->sound_wait = 60;
        }
    } else if (work->frame < 30) {
        if (work->frame == 20) {
            pad_mask = 0xF080;
            gamed_flags |= 0x20000000;
        }
        if (work->frame < 5) {
            gamed_player_control->rot.vy = work->base;
            gamed_player_control->turn.vy = work->base;
            gamed_noise_level = 0;
            gamed_noise_frames = 0;
            player_object->objs->flags |= 0x80;
        }
        if (work->frame == 3) {
            pad_mask = 0;
            GM_GameStatus = (GM_GameStatus & 0xEFB5DFFF) | 0x08001000;
            work->weapon = D_800B7534.weapon;
            D_800B7534.weapon = 4;
            work->item = D_800B7534.item;
            D_800B7534.item = -1;
        }
    } else if (work->started == 0 && status == 1) {
        voicesys_go();
        work->started = status;
        GM_GameStatus &= 0x7FFFFFFF;
    } else if (work->started == 1 && status == -1 && work->proc) {
        display_hold = 8;
        D_800B7534.item = work->item;
        gamed_flags &= 0xDFFFFFFF;
        pad_mask = 0;
        D_800B7534.weapon = work->weapon;
        GM_GameStatus &= ~0x1000;
        GCL_ExecProc(work->proc, 0);
        pads[0].status = 0;
        pads[0].press = 0;
        pads[0].release = 0;
        voicesys_stop_now();
        GV_DestroyActor(&work->head);
        return;
    }
    if (work->sound_wait) {
        work->sound_wait--;
    }
    DG_GetLightMatrix2(&work->ctrl.pos, work->light);
    object_act_motion(&work->obj.head);
}

void mg_demo1_die(mg_demo1_work *work)
{
    GM_FreeTarget(work->target);
    GM_FreeObject(&work->obj.head);
    control_free(&work->ctrl);
}

// 'e' a procedure run at the end, 'r' the base turn, 'n' the model's place and turn.
int mg_demo1_init(mg_demo1_work *work, int name, int map)
{
    control *ctrl;
    gm_object_full *obj;
    target *t;
    control **pc;
    int i;

    if (GCL_GetOption('e')) {
        work->proc = parse_int(parse_next());
    }
    gamed_flags = 0;
    pad_mask = 0;
    pads[0].release = 0;
    pads[0].press = 0;
    pads[0].status = 0;
    D_800B7534.f20 = 0;
    camera_cam.mode = 2;
    GM_GameStatus |= 0x184A2000;
    work->base = option_int0('r');
    ctrl = &work->ctrl;
    InitControl(ctrl, 1, map);
    GM_ConfigControlHazard(ctrl, 0, -2, 0);
    if (GCL_GetOption('n')) {
        parse_vector(parse_next(), (short *)&ctrl->pos);
        parse_vector(parse_next(), (short *)&ctrl->turn);
        ctrl->rot = ctrl->turn;
    }
    obj = &work->obj;
    GM_InitObject(obj, 0x7571, 813, 0);
    if (!work->obj.head.objs) {
        assertion_failed(mg_demo1_file, 309);
    }
    GM_ConfigMotionControl(&obj->head, &work->m, 0xC2C9, work->joints, work->joints, ctrl, work->rots);
    GM_ConfigObjectLight(&obj->head, work->light);
    GM_ConfigObjectAction(&obj->head, 0, 0, 0);
    object_act_motion(&obj->head);
    ctrl->pos.vy += work->obj.head.height;
    GM_ActControl(ctrl);
    object_place(&obj->head);
    work->target = t = target_alloc();
    if (!t) {
        assertion_failed(mg_demo1_file, 320);
    }
    target_set(t, 4, 2, &mg_demo1_size);
    GM_MoveTarget(t, &ctrl->pos);
    if (tenage_count) {
        pc = tenage_ctrls;
        for (i = 16; i > 0; i--, pc++) {
            if (*pc) {
                (*pc)->pos.pad = 1;
            }
        }
    }
    gamed_noise_level = 0;
    gamed_noise_frames = 0;
    return 0;
}

void *mg_demo1_new(int name, int map)
{
    mg_demo1_work *work;

    work = actor_new(4, sizeof(mg_demo1_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)mg_demo1_act, (actor_routine)mg_demo1_die, mg_demo1_file);
        if (mg_demo1_init(work, name, map) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        work->map = map;
        work->name = name;
    }
    return work;
}
