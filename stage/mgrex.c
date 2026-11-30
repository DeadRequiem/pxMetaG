// REX (s17a, s17ar): body and legs, the radome and the pit as targets with a life bar, modes from the intro to each
// target's end, its state kept in mgrex_saved between makes; its moves and attacks rexthnk.c's, senses rexsense.c's.
#include "sdk.h"
#include "actor.h"
#include "mem.h"
#include "message.h"
#include "dg.h"
#include "prim.h"
#include "control.h"
#include "map.h"
#include "object.h"
#include "motion.h"
#include "target.h"
#include "hzd.h"
#include "light.h"
#include "geom.h"
#include "sound.h"
#include "camera.h"
#include "gamed.h"
#include "approach.h"
#include "menuman.h"
#include "gcl.h"
#include "util.h"
#include "fadeio.h"
#include "stageutil.h"
#include "mgrex.h"

extern int GM_GameStatus;
extern int gamed_over_state;
extern SVECTOR gamed_player_pos;
extern SVECTOR zero_vector;
extern SVECTOR noise_pos;
extern int gv_frame_time;
extern int mg_laser_near;               // set to 45 by the laser and the missiles near the player; counted down here
extern int mg_laser_near_after;         // cleared when REX is made
extern char mgrex_name[];               // "MG-REX"
extern SVECTOR mgrex_corners[6];        // in the body's space; kept inside x 13000, z 25000
extern SVECTOR mgrex_radome_size;
extern SVECTOR mgrex_pit_size;
extern SVECTOR mgrex_radome_at;         // in the body's part 6
extern SVECTOR mgrex_radome_smoke;      // likewise
extern SVECTOR mgrex_pit_smoke;         // in pit_liq's part 1
extern int mgrex_sound_time;            // ticks towards the next sound 199
extern SVECTOR mgrex_leg_smoke_at;      // in a leg's part 7
extern SVECTOR mgrex_leg_smoke_dir;
extern SVECTOR mgrex_spark_at;          // in a leg's part 10 or 12
extern int mgrex_spark_side;            // which of the two, by turns
extern char mgrex_cleared_text[];       // "mem clear ok!\n"
extern char mgrex_file[];               // "mgrex.c"
extern unsigned char mgrex_body_model[]; // "mgrexw"
extern unsigned char mgrex_lleg_model[]; // "mgrexll"
extern unsigned char mgrex_rleg_model[]; // "mgrexrl"
extern unsigned char mgrex_pit_t_model[]; // "pit_t"
extern unsigned char mgrex_pit_u_model[]; // "pit_u"
extern unsigned char mgrex_pit_liq_model[]; // "pit_liq"
extern unsigned char mgrex_radome_model[]; // "radar_f1"
extern unsigned char mgrex_radome3_model[]; // "radar_f3"
extern unsigned char mgrex_l_hatch_model[]; // "l_hatch1"
extern unsigned char mgrex_r_hatch_model[]; // "r_hatch1"

#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))

int GM_ConfigMotionControl(gm_object *obj, motion_ctrl *m, int name, motion_joint *a_joints, motion_joint *b_joints,
                           control *ctrl, SVECTOR *rots);
int GM_ConfigMotionAdjust(gm_object *obj, SVECTOR *adjust);
void *mg_smke1_new_at(MATRIX *follow, SVECTOR *offset, int flags, int time);
void *mg_smke2_new(MATRIX *follow, SVECTOR *offset, SVECTOR *dir, int time);
void *spark2l_new(MATRIX *m);

void mgrex_act(mgrex_work *work);
void mgrex_die(mgrex_work *work);
void mgrex_fight(mgrex_work *work);
void mgrex_fight2(mgrex_work *work);
void mgrex_radome_end(mgrex_work *work);
void mgrex_pit_end(mgrex_work *work);
void mgrex_start(mgrex_work *work);
void mgrex_pit_only(mgrex_work *work);
void mgrex_none(mgrex_work *work);
void mgrex_steps(mgrex_work *work);
void mgrex_smoke(mgrex_work *work);

// Made by script with the name 0x4754; any other name clears mgrex_saved and makes nothing.
void *mgrex_new(int name, int map)
{
    mgrex_work *work;
    unsigned char *p;
    int i;
    int n;
    SVECTOR size;

    if (name != 0x4754) {
        mem_clear((char *)&mgrex_saved, sizeof(mgrex_work));
        printf(mgrex_cleared_text);
        return (void *)-1;
    }
    work = actor_new(5, sizeof(mgrex_work));
    if (!work) {
        return 0;
    }
    actor_set_routines(&work->head, (actor_routine)mgrex_act, (actor_routine)mgrex_die, mgrex_file);
    work->name = name;
    work->map = map;
    if (InitControl(&work->ctrl, 0, map) < 0) {
        GV_DestroyActor(&work->head);
        return 0;
    }

    work->light[0].t[0] = mgrex_saved.light[0].t[0];
    work->light[0].t[1] = mgrex_saved.light[0].t[1];
    work->light[0].t[2] = mgrex_saved.light[0].t[2];
    if (GCL_GetOption('a')) {
        work->light[0].t[0] = 16;
        work->light[0].t[1] = 16;
        work->light[0].t[2] = 16;
        if ((p = parse_next())) {
            work->light[0].t[0] = parse_int(p);
        }
        if ((p = parse_next())) {
            work->light[0].t[1] = parse_int(p);
        }
        if ((p = parse_next())) {
            work->light[0].t[2] = parse_int(p);
        }
    }

    work->opt_e[0] = mgrex_saved.opt_e[0];
    work->opt_e[1] = mgrex_saved.opt_e[1];
    work->opt_e[2] = mgrex_saved.opt_e[2];
    work->opt_e[3] = mgrex_saved.opt_e[3];
    if (GCL_GetOption('e')) {
        if ((p = parse_next())) {
            work->opt_e[0] = parse_int(p) * 1000;
        }
        if ((p = parse_next())) {
            work->opt_e[1] = parse_int(p) * 4096 / 360;
        }
        if ((p = parse_next())) {
            work->opt_e[2] = parse_int(p) * 4096 / 360;
        }
        if ((p = parse_next())) {
            work->opt_e[3] = parse_int(p);
        }
    }

    work->opt_c[0] = mgrex_saved.opt_c[0];
    work->opt_c[1] = mgrex_saved.opt_c[1];
    work->opt_c[2] = mgrex_saved.opt_c[2];
    work->opt_c[3] = mgrex_saved.opt_c[3];
    if (GCL_GetOption('c')) {
        if ((p = parse_next())) {
            work->opt_c[0] = parse_int(p) * 1000;
        }
        if ((p = parse_next())) {
            work->opt_c[1] = parse_int(p) * 1000;
        }
        if ((p = parse_next())) {
            work->opt_c[2] = parse_int(p) * 1000;
        }
        if ((p = parse_next())) {
            work->opt_c[3] = parse_int(p) * 1000;
        }
    }

    work->opt_d[0] = mgrex_saved.opt_d[0];
    work->opt_d[1] = mgrex_saved.opt_d[1];
    work->opt_d[2] = mgrex_saved.opt_d[2];
    work->opt_d[3] = mgrex_saved.opt_d[3];
    work->opt_d[4] = mgrex_saved.opt_d[4];
    work->opt_d[5] = mgrex_saved.opt_d[5];
    if (GCL_GetOption('d')) {
        if ((p = parse_next())) {
            work->opt_d[0] = parse_int(p);
        }
        if ((p = parse_next())) {
            work->opt_d[1] = parse_int(p);
        }
        if ((p = parse_next())) {
            work->opt_d[2] = parse_int(p);
        }
        if ((p = parse_next())) {
            work->opt_d[3] = parse_int(p);
        }
        if ((p = parse_next())) {
            work->opt_d[4] = parse_int(p);
        }
        if ((p = parse_next())) {
            work->opt_d[5] = parse_int(p);
        }
    }

    work->opt_s[0] = mgrex_saved.opt_s[0];
    work->opt_s[1] = mgrex_saved.opt_s[1];
    work->opt_s[2] = mgrex_saved.opt_s[2];
    if (GCL_GetOption('s')) {
        if ((p = parse_next())) {
            work->opt_s[0] = parse_int(p);
        }
        if ((p = parse_next())) {
            work->opt_s[1] = parse_int(p) * 4096 / 360;
        }
        if ((p = parse_next())) {
            work->opt_s[2] = parse_int(p) * 4096 / 360;
        }
    }

    work->opt_g[0] = mgrex_saved.opt_g[0];
    work->opt_g[1] = mgrex_saved.opt_g[1];
    work->opt_g[2] = mgrex_saved.opt_g[2];
    work->opt_g[3] = mgrex_saved.opt_g[3];
    work->opt_g[4] = mgrex_saved.opt_g[4];
    work->opt_g[5] = mgrex_saved.opt_g[5];
    work->opt_g[6] = mgrex_saved.opt_g[6];
    work->opt_g[7] = mgrex_saved.opt_g[7];
    work->opt_g[8] = mgrex_saved.opt_g[8];
    work->opt_g[9] = mgrex_saved.opt_g[9];
    work->opt_g[10] = mgrex_saved.opt_g[10];
    work->opt_g[11] = mgrex_saved.opt_g[11];
    work->opt_g[12] = mgrex_saved.opt_g[12];
    if (GCL_GetOption('g')) {
        if ((p = parse_next())) {
            work->opt_g[0] = parse_int(p);
        }
        if ((p = parse_next())) {
            work->opt_g[1] = parse_int(p);
        }
        if ((p = parse_next())) {
            work->opt_g[2] = parse_int(p) + 1;
        }
        if ((p = parse_next())) {
            work->opt_g[3] = parse_int(p) * 4096 / 360;
        }
        if ((p = parse_next())) {
            work->opt_g[4] = parse_int(p) * 4096 / 360;
        }
        if ((p = parse_next())) {
            work->opt_g[5] = parse_int(p) * 4096 / 360;
        }
        if ((p = parse_next())) {
            work->opt_g[6] = parse_int(p) * 4096 / 360;
        }
        if ((p = parse_next())) {
            work->opt_g[7] = parse_int(p) * 4096 / 360;
        }
        if ((p = parse_next())) {
            work->opt_g[8] = parse_int(p) * 4096 / 360;
        }
        if ((p = parse_next())) {
            work->opt_g[9] = parse_int(p);
        }
        if ((p = parse_next())) {
            work->opt_g[10] = parse_int(p);
        }
        if ((p = parse_next())) {
            work->opt_g[11] = parse_int(p) * 1000;
        }
        if ((p = parse_next())) {
            work->opt_g[12] = parse_int(p) * 1000000 / 108000;
        }
    }

    work->opt_l[0] = mgrex_saved.opt_l[0];
    work->opt_l[1] = mgrex_saved.opt_l[1];
    work->opt_l[2] = mgrex_saved.opt_l[2];
    work->opt_l[3] = mgrex_saved.opt_l[3];
    work->opt_l[4] = mgrex_saved.opt_l[4];
    work->opt_l[5] = mgrex_saved.opt_l[5];
    work->opt_l[6] = mgrex_saved.opt_l[6];
    work->opt_l[7] = mgrex_saved.opt_l[7];
    work->opt_l[8] = mgrex_saved.opt_l[8];
    work->opt_l[9] = mgrex_saved.opt_l[9];
    work->opt_l[10] = mgrex_saved.opt_l[10];
    work->opt_l[11] = mgrex_saved.opt_l[11];
    work->opt_l[12] = mgrex_saved.opt_l[12];
    work->opt_l[13] = mgrex_saved.opt_l[13];
    work->opt_l[14] = mgrex_saved.opt_l[14];
    if (GCL_GetOption('l')) {
        if ((p = parse_next())) {
            work->opt_l[0] = parse_int(p);
        }
        if ((p = parse_next())) {
            work->opt_l[1] = parse_int(p);
        }
        if ((p = parse_next())) {
            work->opt_l[2] = parse_int(p) * 4096 / 360;
        }
        if ((p = parse_next())) {
            work->opt_l[3] = parse_int(p) * 4096 / 360;
        }
        if ((p = parse_next())) {
            work->opt_l[4] = parse_int(p) * 4096 / 360;
        }
        if ((p = parse_next())) {
            work->opt_l[5] = parse_int(p) * 4096 / 360;
        }
        if ((p = parse_next())) {
            work->opt_l[6] = parse_int(p) * 4096 / 360;
        }
        if ((p = parse_next())) {
            work->opt_l[7] = parse_int(p);
        }
        if ((p = parse_next())) {
            work->opt_l[8] = parse_int(p);
        }
        if ((p = parse_next())) {
            work->opt_l[9] = parse_int(p) * 1000;
        }
        if ((p = parse_next())) {
            work->opt_l[10] = parse_int(p) * 1000000 / 108000;
        }
        if ((p = parse_next())) {
            work->opt_l[11] = parse_int(p) * 4096 / 360;
        }
        if ((p = parse_next())) {
            work->opt_l[12] = MIN(MAX(parse_int(p), 0), 255);
        }
        if ((p = parse_next())) {
            work->opt_l[13] = MIN(MAX(parse_int(p), 0), 255);
        }
        if ((p = parse_next())) {
            work->opt_l[14] = MIN(MAX(parse_int(p), 0), 255);
        }
    }

    work->opt_m[0] = mgrex_saved.opt_m[0];
    work->opt_m[1] = mgrex_saved.opt_m[1];
    work->opt_m[2] = mgrex_saved.opt_m[2];
    work->opt_m[3] = mgrex_saved.opt_m[3];
    work->opt_m[4] = mgrex_saved.opt_m[4];
    work->opt_m[5] = mgrex_saved.opt_m[5];
    work->opt_m[6] = mgrex_saved.opt_m[6];
    work->opt_m[7] = mgrex_saved.opt_m[7];
    work->opt_m[8] = mgrex_saved.opt_m[8];
    work->m_goal = mgrex_saved.m_goal;
    if (GCL_GetOption('m')) {
        work->m_goal = 0;
        if ((p = parse_next())) {
            work->opt_m[0] = parse_int(p);
        }
        if ((p = parse_next())) {
            work->opt_m[1] = parse_int(p);
        }
        if ((p = parse_next())) {
            work->opt_m[2] = parse_int(p) + 1;
        }
        if ((p = parse_next())) {
            work->opt_m[3] = parse_int(p) * 4096 / 360;
        }
        if ((p = parse_next())) {
            work->opt_m[4] = parse_int(p) * 4096 / 360;
        }
        if ((p = parse_next())) {
            work->opt_m[5] = parse_int(p);
        }
        if ((p = parse_next())) {
            work->opt_m[6] = parse_int(p);
        }
        if ((p = parse_next())) {
            work->opt_m[7] = parse_int(p) * 1000;
        }
        if ((p = parse_next())) {
            work->opt_m[8] = parse_int(p) * 1000000 / 108000;
        }
        if ((p = parse_next())) {
            if (parse_int(p) == 1) {
                work->m_goal = &gamed_player_pos;
            }
        }
    }

    work->ctrl.pos = mgrex_saved.ctrl.pos;
    work->ctrl.turn = mgrex_saved.ctrl.turn;
    work->places[0] = mgrex_saved.places[0];
    work->places[1] = mgrex_saved.places[1];
    work->places[2] = mgrex_saved.places[2];
    work->places[3] = mgrex_saved.places[3];
    work->places[4] = mgrex_saved.places[4];
    work->places[5] = mgrex_saved.places[5];
    if (GCL_GetOption('p')) {
        if ((p = parse_next())) {
            work->ctrl.pos.vx = parse_int(p) * 1000;
        }
        if ((p = parse_next())) {
            work->ctrl.pos.vy = parse_int(p) * 1000;
        }
        if ((p = parse_next())) {
            work->ctrl.pos.vz = parse_int(p) * 1000;
        }
        if ((p = parse_next())) {
            work->ctrl.turn.vx = parse_int(p) * 4096 / 360;
        }
        if ((p = parse_next())) {
            work->ctrl.turn.vy = parse_int(p) * 4096 / 360;
        }
        if ((p = parse_next())) {
            work->ctrl.turn.vz = parse_int(p) * 4096 / 360;
        }
        if ((p = parse_next())) {
            work->places[0].pad = parse_int(p);
        }
        if ((p = parse_next())) {
            work->places[0].vx = parse_int(p) * 1000;
        }
        if ((p = parse_next())) {
            work->places[0].vy = parse_int(p) * 1000;
        }
        if ((p = parse_next())) {
            work->places[0].vz = parse_int(p) * 1000;
        }
        if ((p = parse_next())) {
            work->places[1].pad = parse_int(p);
        }
        if ((p = parse_next())) {
            work->places[1].vx = parse_int(p) * 4096 / 360;
        }
        if ((p = parse_next())) {
            work->places[1].vy = parse_int(p) * 4096 / 360;
        }
        if ((p = parse_next())) {
            work->places[1].vz = parse_int(p) * 4096 / 360;
        }
        if ((p = parse_next())) {
            work->places[2].pad = parse_int(p);
        }
        if ((p = parse_next())) {
            work->places[2].vx = parse_int(p) * 1000;
        }
        if ((p = parse_next())) {
            work->places[2].vy = parse_int(p) * 1000;
        }
        if ((p = parse_next())) {
            work->places[2].vz = parse_int(p) * 1000;
        }
        if ((p = parse_next())) {
            work->places[3].pad = parse_int(p);
        }
        if ((p = parse_next())) {
            work->places[3].vx = parse_int(p) * 4096 / 360;
        }
        if ((p = parse_next())) {
            work->places[3].vy = parse_int(p) * 4096 / 360;
        }
        if ((p = parse_next())) {
            work->places[3].vz = parse_int(p) * 4096 / 360;
        }
        if ((p = parse_next())) {
            work->places[4].pad = parse_int(p);
        }
        if ((p = parse_next())) {
            work->places[4].vx = parse_int(p) * 1000;
        }
        if ((p = parse_next())) {
            work->places[4].vy = parse_int(p) * 1000;
        }
        if ((p = parse_next())) {
            work->places[4].vz = parse_int(p) * 1000;
        }
        if ((p = parse_next())) {
            work->places[5].pad = parse_int(p);
        }
        if ((p = parse_next())) {
            work->places[5].vx = parse_int(p) * 4096 / 360;
        }
        if ((p = parse_next())) {
            work->places[5].vy = parse_int(p) * 4096 / 360;
        }
        if ((p = parse_next())) {
            work->places[5].vz = parse_int(p) * 4096 / 360;
        }
    } else {
        if (work->places[2].pad) {
            work->ctrl.pos = mgrex_saved.places[2];
        }
        if (work->places[3].pad) {
            work->ctrl.turn = mgrex_saved.places[3];
        }
    }

    if (GCL_GetOption('z')) {
        work->proc_radome = -1;
        work->proc_pit = -1;
        if ((p = parse_next())) {
            work->proc_pit = parse_int(p);
        }
        if ((p = parse_next())) {
            work->proc_radome = parse_int(p);
        }
    } else {
        work->proc_radome = mgrex_saved.proc_radome;
        work->proc_pit = mgrex_saved.proc_pit;
    }

    if (work->opt_d[0] > 0) {
        work->mode = 0;
    } else {
        work->mode = 3;
    }
    if (GCL_GetOption('b')) {
        n = parse_int(parse_next());
        if (n == 0) {
            work->mode = 0;
        } else if (n == 1) {
            work->mode = 3;
        } else if (n == 2) {
            work->mode = 5;
        }
    }

    work->ctrl.radius = -2;
    work->ctrl.interp = 0;
    GM_ConfigControlAttribute(&work->ctrl, 5);

    GM_InitObject(&work->body, name_code(mgrex_body_model), 285, 0);
    GM_ConfigObjectJoint(&work->body.head);
    GM_ConfigMotionControl(&work->body.head, &work->body_m, name_code(mgrex_body_model), work->body_a, work->body_b,
                           &work->body_ctrl, work->body_rots);
    GM_ConfigMotionAdjust(&work->body.head, work->body_adjust);
    GM_ConfigObjectLight(&work->body.head, work->light);
    work->body_m.rot = &work->ctrl.rot;
    work->body.head.objs->root_rot = 0;

    GM_InitObject(&work->lleg, name_code(mgrex_lleg_model), 285, 0);
    GM_ConfigObjectJoint(&work->lleg.head);
    GM_ConfigMotionControl(&work->lleg.head, &work->lleg_m, name_code(mgrex_lleg_model), work->lleg_a, work->lleg_b,
                           &work->lleg_ctrl, work->lleg_rots);
    GM_ConfigMotionAdjust(&work->lleg.head, work->lleg_adjust);
    GM_ConfigObjectLight(&work->lleg.head, work->light);
    GM_ConfigObjectRoot(&work->lleg.head, &work->body.head, 0);
    work->lleg.head.objs->root_rot = 0;

    GM_InitObject(&work->rleg, name_code(mgrex_rleg_model), 285, 0);
    GM_ConfigObjectJoint(&work->rleg.head);
    GM_ConfigMotionControl(&work->rleg.head, &work->rleg_m, name_code(mgrex_rleg_model), work->rleg_a, work->rleg_b,
                           &work->rleg_ctrl, work->rleg_rots);
    GM_ConfigMotionAdjust(&work->rleg.head, work->rleg_adjust);
    GM_ConfigObjectLight(&work->rleg.head, work->light);
    GM_ConfigObjectRoot(&work->rleg.head, &work->body.head, 0);
    work->rleg.head.objs->root_rot = 0;

    work->ctrl.rot.vx = work->ctrl.turn.vx;
    work->ctrl.rot.vy = work->ctrl.turn.vy;
    work->ctrl.rot.vz = work->ctrl.turn.vz;
    work->f390 = 1;
    work->f710 = 1;
    work->timers[1] = work->opt_g[2] / 2;
    work->timers[2] = work->opt_g[2] / 2;
    work->timers[4] = work->opt_m[2] / 2;
    work->f778 = work->opt_g[0];
    work->f77C = work->opt_g[0];

    work->range_min = work->opt_g[11];
    work->range_min = MIN(work->range_min, work->opt_l[9]);
    work->range_min = MIN(work->range_min, work->opt_m[7]);
    work->range_max = work->opt_g[11];
    work->range_max = MAX(work->range_max, work->opt_l[9]);
    work->range_max = MAX(work->range_max, work->opt_m[7]);
    work->range_mid = (work->range_min + work->range_max) / 2;
    work->range2_min = work->opt_g[11] - work->opt_c[1];
    work->range2_min = MIN(work->range2_min, work->opt_l[9] - work->opt_c[2]);
    work->range2_min = MIN(work->range2_min, work->opt_m[7] - work->opt_c[3]);
    work->range2_max = work->opt_g[11] - work->opt_c[1];
    work->range2_max = MAX(work->range2_max, work->opt_l[9] - work->opt_c[2]);
    work->range2_max = MAX(work->range2_max, work->opt_m[7] - work->opt_c[3]);
    work->range2_mid = (work->range2_min + work->range2_max) / 2;

    work->f398 = (work->lleg.head.objs->parts[8].model->box[5] - work->lleg.head.objs->parts[8].model->box[2]) / 2;
    size.vx = work->f398;
    size.vy = work->f398 + 500;
    size.vz = work->f398;
    target_set(&work->feet[0], 1, 0, &size);
    target_set(&work->feet[1], 1, 0, &size);
    target_set_weapon(&work->feet[0], 1, -1, work->opt_s[0], 0, &zero_vector);
    target_set_weapon(&work->feet[1], 1, -1, work->opt_s[0], 0, &zero_vector);
    work->feet[0].f44 = 10;
    work->feet[1].f44 = 10;
    size.vy = work->f398 * 2;
    work->feet_push[0] = target_alloc();
    work->feet_push[1] = target_alloc();
    target_set(work->feet_push[0], 9, 0, &size);
    target_set_weapon(work->feet_push[0], 3, -1, 0, 0, &zero_vector);
    target_set(work->feet_push[1], 9, 0, &size);
    target_set_weapon(work->feet_push[1], 3, -1, 0, 0, &zero_vector);

    work->g_at[0].vx = (work->body.head.objs->parts[2].model->box[3] - work->body.head.objs->parts[2].model->box[0]) *
                       5 / 16;
    work->g_at[0].vy = (work->body.head.objs->parts[2].model->box[4] - work->body.head.objs->parts[2].model->box[1]) /
                       5;
    work->g_at[1].vx =
        -((work->body.head.objs->parts[2].model->box[3] - work->body.head.objs->parts[2].model->box[0]) * 5 / 16);
    work->g_at[1].vy = (work->body.head.objs->parts[2].model->box[4] - work->body.head.objs->parts[2].model->box[1]) /
                       5;
    work->g_limits[0] = work->opt_g[3] + work->opt_g[7];
    work->g_limits[1] = work->opt_g[4] + work->opt_g[7];
    work->g_limits[2] = work->opt_g[5];
    work->g_limits[3] = work->opt_g[6] + work->opt_g[8];
    work->l_at.vy = (work->body.head.objs->parts[9].model->box[1] - work->body.head.objs->parts[9].model->box[4]) / 2;
    work->l_at.vz = (work->body.head.objs->parts[9].model->box[5] - work->body.head.objs->parts[9].model->box[2]) *
                    3 / 4;
    work->l_limits[0] = work->opt_l[2] + work->opt_l[5];
    work->l_limits[1] = work->opt_l[3] + work->opt_l[5];
    work->l_limits[2] = work->opt_l[4] + work->opt_l[6];
    work->m_at[0].vy =
        -((work->lleg.head.objs->parts[1].model->box[4] - work->lleg.head.objs->parts[1].model->box[1]) / 5);
    work->m_at[0].vz = (work->lleg.head.objs->parts[1].model->box[5] - work->lleg.head.objs->parts[1].model->box[2]) *
                       6 / 7;
    work->m_at[1].vy =
        -((work->rleg.head.objs->parts[1].model->box[4] - work->rleg.head.objs->parts[1].model->box[1]) / 5);
    work->m_at[1].vz = (work->rleg.head.objs->parts[1].model->box[5] - work->rleg.head.objs->parts[1].model->box[2]) *
                       6 / 7;

    for (i = 0; i < 10; i++) {
        work->body.head.objs->parts[i].world = prim_identity;
    }
    for (i = 0; i < 13; i++) {
        work->lleg.head.objs->parts[i].world = prim_identity;
    }
    for (i = 0; i < 13; i++) {
        work->rleg.head.objs->parts[i].world = prim_identity;
    }

    work->f1A9C = work->body.head.objs->parts[3].model->pos[1];
    if (work->mode == 0) {
        work->move_done = 1;
        work->next_move = -1;
        rexthnk_ask(work, 12, 0);
        GM_ConfigObjectAction(&work->body.head, 47, 0, 0);
        GM_ConfigObjectAction(&work->lleg.head, 47, 0, 0);
        GM_ConfigObjectAction(&work->rleg.head, 47, 0, 0);
        work->bar_max = work->bar_shown = work->bar_life = work->opt_d[0];
    } else if (work->mode == 3) {
        rexthnk_ask(work, 0, 0);
        GM_ConfigObjectAction(&work->body.head, 0, 0, 0);
        GM_ConfigObjectAction(&work->lleg.head, 0, 0, 0);
        GM_ConfigObjectAction(&work->rleg.head, 0, 0, 0);
        work->bar_max = work->bar_shown = work->bar_life = work->opt_d[2];
        work->body.head.objs->parts[3].model->pos[1] -= 500;
    } else {
        work->move_done = 1;
        work->next_move = -1;
        rexthnk_ask(work, 13, 0);
        GM_ConfigObjectAction(&work->body.head, 49, 0, 0);
        GM_ConfigObjectAction(&work->lleg.head, 49, 0, 0);
        GM_ConfigObjectAction(&work->rleg.head, 49, 0, 0);
        work->body.head.objs->parts[3].model->pos[1] -= 500;
    }

    work->bar.name = mgrex_name;
    work->bar.left[0] = 16;
    work->bar.left[1] = 111;
    work->bar.left[2] = 159;
    work->bar.right[0] = 26;
    work->bar.right[1] = 187;
    work->bar.right[2] = 138;

    object_init(&work->pit_t, name_code(mgrex_pit_t_model), 349, 0);
    GM_ConfigObjectLight(&work->pit_t, work->light);
    GM_ConfigObjectRoot(&work->pit_t, &work->body.head, 2);
    object_init(&work->pit_u, name_code(mgrex_pit_u_model), 349, 0);
    GM_ConfigObjectLight(&work->pit_u, work->light);
    GM_ConfigObjectRoot(&work->pit_u, &work->body.head, 3);
    GM_InitObject(&work->pit_liq, name_code(mgrex_pit_liq_model), 797, 0);
    GM_ConfigObjectRoot(&work->pit_liq.head, &work->body.head, 3);
    GM_ConfigObjectLight(&work->pit_liq.head, work->light2);
    GM_ConfigObjectJoint(&work->pit_liq.head);
    if (work->mode == 0) {
        object_init(&work->radome_obj, name_code(mgrex_radome_model), 349, 0);
        work->pit_t.objs->flags |= 0x80;
        work->pit_liq.head.objs->flags |= 0x80;
        work->pit_u.objs->flags |= 0x80;
        work->f1A28 = &work->body.head.objs->parts[6].world;
    } else if (work->mode == 3 || work->mode == 5) {
        object_init(&work->radome_obj, name_code(mgrex_radome3_model), 349, 0);
        work->f1A28 = &work->pit_liq.head.objs->parts[1].world;
    }
    GM_ConfigObjectLight(&work->radome_obj, work->light);
    GM_ConfigObjectRoot(&work->radome_obj, &work->body.head, 6);

    InitControl(&work->ctrl2, name, map);
    GM_ConfigControlAttribute(&work->ctrl2, 0);
    work->ctrl2.radius = -2;
    GM_ConfigControlRadarparam(&work->ctrl2, 0, 20000, 200, 0);

    if (work->mode == 0) {
        work->hatches[0] = 0;
        work->hatches[1] = 0;
        work->hatches[2] = 0;
        work->hatches[3] = 0;
    } else {
        work->hatches[0] = mgrex_saved.hatches[0];
        work->hatches[1] = mgrex_saved.hatches[1];
        work->hatches[2] = mgrex_saved.hatches[2];
        work->hatches[3] = mgrex_saved.hatches[3];
    }
    object_init(&work->l_hatch, name_code(mgrex_l_hatch_model) + work->hatches[0], 349, 0);
    GM_ConfigObjectLight(&work->l_hatch, work->light);
    GM_ConfigObjectRoot(&work->l_hatch, &work->lleg.head, 1);
    object_init(&work->r_hatch, name_code(mgrex_r_hatch_model) + work->hatches[1], 349, 0);
    GM_ConfigObjectLight(&work->r_hatch, work->light);
    GM_ConfigObjectRoot(&work->r_hatch, &work->rleg.head, 1);

    mgrex_saved = *work;
    work->walls = mem_alloc_area2(sizeof(hzd_rec) * 45);
    rexsense_walls(work, work->walls);
    for (i = 0; i < 37; i++) {
        hzd_add_wall(work->ctrl.map->hzd, &work->walls[i], 127);
    }
    work->walls2 = work->walls + 37;
    rexsense_feet_walls(work, work->walls2);
    for (i = 0; i < 8; i++) {
        hzd_add_wall(work->ctrl.map->hzd, &work->walls2[i], 81);
    }

    work->alert = 1;
    work->alert_time = 255;
    work->goal = gamed_player_pos;
    work->state = 2;
    work->frames = 0;
    work->feet_down = 3;
    mg_laser_near = 0;
    mg_laser_near_after = 0;
    work->yaw = work->body_rots[0].vy;
    GM_GameStatus &= ~0x80000000;
    return work;
}

// The objects' motions (REX's step ten times the body's), the mode, move and aim, smoke, bar, feet and walls;
// messages to 0xC356 as the camera comes near and goes; the corners kept in the area.
void mgrex_act(mgrex_work *work)
{
    SVECTOR v;
    message msg;
    SVECTOR *corner;
    MATRIX *m;
    int min_x, min_z;
    int max_x, max_z;
    int dist;
    int i;

    work->frames++;
    work->body_rots[0].vy = work->yaw;
    memset(&work->body_ctrl.step, 0, sizeof(SVECTOR));
    object_act_motion(&work->body.head);
    object_act_motion(&work->lleg.head);
    object_act_motion(&work->rleg.head);
    work->lleg_rots[0] = work->rleg_rots[0] = zero_vector;
    work->ctrl.step.vx = work->body_ctrl.step.vx * 10;
    work->ctrl.step.vy = 0;
    work->ctrl.step.vz = work->body_ctrl.step.vz * 10;
    work->ctrl.pos.vy = work->body.head.height * 10;
    GM_ActControl(&work->ctrl);
    object_place(&work->body.head);
    light_get_matrix(&work->ctrl.pos, work->light);
    DG_GetLightMatrix2(&work->ctrl.pos, work->light2);
    if (!(GM_GameStatus & 8)) {
        work->light2[0].t[0] = work->light[0].t[0];
        work->light2[0].t[1] = work->light[0].t[1];
        work->light2[0].t[2] = work->light[0].t[2];
    }
    work->body_rots[7].vx = 0;
    work->body_rots[7].vy = 0;
    work->body_rots[7].vz = 0;
    work->body_rots[8] = work->f19A4;
    if (work->mode >= 3) {
        work->body_rots[3].vx = 170;
        work->body_rots[3].vy = 0;
        work->body_rots[3].vz = 0;
    }
    work->heading = ratan2(work->body.head.objs->parts[4].world.m[0][2], work->body.head.objs->parts[4].world.m[2][2]) &
                  0xFFF;

    switch (work->mode) {
    case 0:
        mgrex_start(work);
        break;
    case 1:
        mgrex_fight(work);
        break;
    case 2:
        mgrex_radome_end(work);
        break;
    case 3:
        mgrex_fight2(work);
        break;
    case 4:
        mgrex_pit_end(work);
        break;
    case 5:
        mgrex_pit_only(work);
        break;
    case 6:
        mgrex_none(work);
        break;
    case 7:
        break;
    }

    rexthnk_move(work);
    rexsense_aim(work);
    mgrex_smoke(work);
    work->f390 = 0;
    if (work->bar_life == work->bar_shown) {
        work->bar_wait = 10;
    } else if (--work->bar_wait < 0) {
        work->bar_shown = approach_step(work->bar_shown, work->bar_life, 64);
    }

    m = &work->lleg.head.objs->parts[8].world;
    v.vx = m->t[0];
    v.vy = m->t[1];
    v.vz = m->t[2];
    GM_MoveTarget(work->feet_push[0], &v);
    GM_PushTarget(work->feet_push[0]);
    m = &work->rleg.head.objs->parts[8].world;
    v.vx = m->t[0];
    v.vy = m->t[1];
    v.vz = m->t[2];
    GM_MoveTarget(work->feet_push[1], &v);
    GM_PushTarget(work->feet_push[1]);

    mgrex_steps(work);
    rexsense_walls(work, work->walls);
    rexsense_feet_walls(work, work->walls2);
    rexsense_stinger_hits(work);

    dist = SquareRoot0((camera_subject.v.eye.vx - work->ctrl.pos.vx) * (camera_subject.v.eye.vx - work->ctrl.pos.vx) +
                       (camera_subject.v.eye.vz - work->ctrl.pos.vz) * (camera_subject.v.eye.vz - work->ctrl.pos.vz));
    if (!work->near_sent) {
        if (dist < 10000 || camera_subject.v.eye.vz < work->ctrl.pos.vz || mg_laser_near) {
            msg.address = 0xC356;
            msg.count = 2;
            msg.data[0] = 1;
            msg.data[1] = 3538;
            message_send(&msg);
            work->near_sent = 1;
        }
    } else if (dist > 12000 && work->ctrl.pos.vz + 2000 < camera_subject.v.eye.vz && !mg_laser_near) {
        msg.address = 0xC356;
        msg.count = 2;
        msg.data[0] = 1;
        msg.data[1] = 0xD5CC;
        message_send(&msg);
        work->near_sent = 0;
    }
    if (mg_laser_near) {
        mg_laser_near--;
    }

    work->yaw = work->body_rots[0].vy;
    RotMatrixY(work->yaw, &work->body.head.objs->world);
    corner = (SVECTOR *)0x1F800000;
    work->body_rots[0].vy = 0;
    geom_set_matrix(&work->body.head.objs->world);
    geom_transform(mgrex_corners, (SVECTOR *)0x1F800000, 6);
    min_x = min_z = 32000;
    for (i = 6; i > 0; i--, corner++) {
        if (corner->vx < min_x) {
            min_x = corner->vx;
        }
        if (corner->vz < min_z) {
            min_z = corner->vz;
        }
    }
    corner = (SVECTOR *)0x1F800000;
    max_x = max_z = -32000;
    for (i = 6; i > 0; i--, corner++) {
        if (corner->vx > max_x) {
            max_x = corner->vx;
        }
        if (corner->vz > max_z) {
            max_z = corner->vz;
        }
    }
    if (min_x < -13000) {
        work->ctrl.pos.vx -= min_x + 13000;
    }
    if (min_z < -25000) {
        work->ctrl.pos.vz -= min_z + 25000;
    }
    if (max_x > 13000) {
        work->ctrl.pos.vx -= max_x - 13000;
    }
    if (max_z > 25000) {
        work->ctrl.pos.vz -= max_z - 25000;
    }
}

void mgrex_die(mgrex_work *work)
{
    int i;

    control_free(&work->ctrl);
    GM_FreeObject(&work->body.head);
    GM_FreeObject(&work->lleg.head);
    GM_FreeObject(&work->rleg.head);
    control_free(&work->ctrl2);
    GM_FreeObject(&work->pit_t);
    GM_FreeObject(&work->pit_u);
    GM_FreeObject(&work->pit_liq.head);
    GM_FreeObject(&work->radome_obj);
    GM_FreeObject(&work->l_hatch);
    GM_FreeObject(&work->r_hatch);
    work->body.head.objs->parts[3].model->pos[1] = work->f1A9C;
    GM_FreeTarget(work->feet_push[0]);
    GM_FreeTarget(work->feet_push[1]);
    if (work->walls) {
        for (i = 0; i < 45; i++) {
            hzd_remove_wall(work->ctrl.map->hzd, &work->walls[i]);
        }
        mem_free_area2((char *)work->walls);
        work->walls = 0;
    }
    mgrex_saved = *work;
}

// Modes 1 and 3: timers, the state's code, the radome's target, the pit's once the radome's life is gone, a hit's
// smoke and sounds; the bar; when a target is lost, the next mode with a fade.
void mgrex_fight(mgrex_work *work)
{
    SVECTOR v;
    control *ctrl;

    if (--work->timers[0] < 0) {
        work->timers[0] = 0;
    }
    if (--work->timers[1] < 0) {
        work->timers[1] = 0;
    }
    if (--work->timers[2] < 0) {
        work->timers[2] = 0;
    }
    if (--work->timers[3] < 0) {
        work->timers[3] = 0;
    }
    if (--work->timers[4] < 0) {
        work->timers[4] = 0;
    }
    if (--work->timers[5] < 0) {
        work->timers[5] = 0;
    }
    if (--work->timers[6] < 0) {
        work->timers[6] = 0;
    }
    if (--work->timers[7] < 0) {
        work->timers[7] = 0;
    }
    rexsense_search(work);

    switch (work->alert) {
    case 0:
        work->state = 1;
        rexthnk_approach(work);
        break;
    case 1:
        if (!work->alert_hold || !var_link[1]) {
            work->state = 1;
            rexthnk_approach(work);
            break;
        }
        rexthnk_choose(work);
        switch (work->state) {
        case 2:
            rexthnk_approach(work);
            break;
        case 3:
            rexthnk_missiles(work);
            break;
        case 4:
            rexthnk_laser(work);
            break;
        case 5:
            rexthnk_guns(work);
            break;
        case 6:
            rexthnk_stomp(work);
            break;
        case 7:
            break;
        default:
            work->state = 2;
            break;
        }
        break;
    case 2:
        rexthnk_choose(work);
        switch (work->state) {
        case 2:
            rexthnk_approach(work);
            break;
        case 3:
            rexthnk_missiles(work);
            break;
        case 4:
            rexthnk_laser(work);
            break;
        case 5:
            rexthnk_guns(work);
            break;
        case 6:
            rexthnk_stomp(work);
            break;
        case 7:
            break;
        default:
            work->state = 2;
            break;
        }
        break;
    }

    if (!work->lost && work->opt_d[0] > 0 && !work->radome) {
        work->radome = target_alloc();
        target_set(work->radome, 148, 2, &mgrex_radome_size);
        target_set_weapon(work->radome, 1, -1, work->opt_d[0], 0, &zero_vector);
        InitControl(&work->radome_ctrl, work->name, work->map);
        GM_ConfigControlAttribute(&work->radome_ctrl, 1);
    }
    if (!work->lost && work->opt_d[0] <= 0 && !work->radome && work->opt_d[2] > 0 && !work->pit) {
        work->pit = target_alloc();
        target_set(work->pit, 148, 2, &mgrex_pit_size);
        target_set_weapon(work->pit, 1, -1, work->opt_d[2], 0, &zero_vector);
        InitControl(&work->pit_ctrl, work->name, work->map);
        GM_ConfigControlAttribute(&work->pit_ctrl, 1);
    }

    if (work->radome) {
        geom_set_matrix(&work->body.head.objs->parts[6].world);
        geom_transform(&mgrex_radome_at, &v, 1);
        GM_MoveTarget(work->radome, &v);
        work->radome_ctrl.pos = v;
        ctrl = &work->radome_ctrl;
        if (work->radome->damaged) {
            work->radome->damaged = 0;
            work->timers[5] = work->opt_d[1];
            rexsense_alert(work, 2);
            work->goal = gamed_player_control->pos;
            sound_play_at_vol(&v, 176, 63);
            work->hit_wait = 60;
            mg_smke1_new_at(&work->body.head.objs->parts[6].world, &mgrex_radome_smoke, 1, 90);
        }
        work->bar_life = work->opt_d[0] = work->radome->life;
        if (work->bar_life < 0) {
            work->bar_life = 0;
        }
        if (work->opt_d[0] <= 0) {
            control_free(ctrl);
            GM_FreeTarget(work->radome);
            work->radome = 0;
            GM_FreeObject(&work->radome_obj);
            object_init(&work->radome_obj, name_code((unsigned char *)"radar_f2"), 349, 0);
            GM_ConfigObjectLight(&work->radome_obj, work->light);
            GM_ConfigObjectRoot(&work->radome_obj, &work->body.head, 6);
            if (work->f5A8) {
                control_free(&work->f52C);
                GM_FreeTarget(work->f5A8);
                work->f5A8 = 0;
            }
            work->lost = 2;
        } else if (work->hit_wait) {
            work->radome->class = 1;
            work->hit_wait--;
        } else {
            work->radome->class = 20;
        }
    }

    if (work->pit) {
        v.vx = work->pit_liq.head.objs->parts[1].world.t[0];
        v.vy = work->pit_liq.head.objs->parts[1].world.t[1];
        v.vz = work->pit_liq.head.objs->parts[1].world.t[2];
        GM_MoveTarget(work->pit, &v);
        work->pit_ctrl.pos = v;
        ctrl = &work->pit_ctrl;
        if (work->pit->damaged) {
            work->pit->damaged = 0;
            work->timers[6] = work->opt_d[3];
            rexsense_alert(work, 2);
            work->goal = gamed_player_control->pos;
            sound_play_kind(&v, 190, 1);
            sound_play_kind(&v, 130, 1);
            work->hit_wait = 60;
            mg_smke1_new_at(&work->pit_liq.head.objs->parts[1].world, &mgrex_pit_smoke, 1, 90);
        }
        work->bar_life = work->opt_d[2] = work->pit->life;
        if (work->bar_life < 0) {
            work->bar_life = 0;
        }
        if (work->opt_d[2] <= 0) {
            control_free(ctrl);
            GM_FreeTarget(work->pit);
            work->pit = 0;
            if (work->f5A8) {
                control_free(&work->f52C);
                GM_FreeTarget(work->f5A8);
                work->f5A8 = 0;
            }
            work->lost = 1;
        } else if (work->hit_wait) {
            work->pit->class = 1;
            work->hit_wait--;
        } else {
            work->pit->class = 20;
        }
    }

    menu_bar_below(28, work->bar_shown * 1500 / work->bar_max, work->bar_life * 1500 / work->bar_max, 1500,
                   &work->bar);
    if (work->lost == 1 || work->lost == 2) {
        work->walk_step = 0;
        work->f1AA8 = 0;
        work->mode++;
        GM_ConfigControlAttribute(&work->ctrl2, 1);
        message_send_one(15177, 24203);
        fadeio_new(2, 30);
    }
}

// Mode 3: the fight again, the goal the player's place for its first frames.
void mgrex_fight2(mgrex_work *work)
{
    if (work->frames < 5) {
        work->goal = gamed_player_pos;
    }
    mgrex_fight(work);
}

// Mode 2: the radome's end; after 32 frames saved and gone, the radome's proc run (unless the game is over).
void mgrex_radome_end(mgrex_work *work)
{
    work->walk_step = -1;
    if (work->move_done) {
        rexthnk_ask(work, 2, 0);
    }
    work->head_turn.vx = approach_eighth(work->head_turn.vx, rand_around(128));
    work->head_turn.vy = approach_eighth(work->head_turn.vy, rand_around(128));
    menu_bar_below(28, work->bar_shown * 1500 / work->bar_max, work->bar_life * 1500 / work->bar_max, 1500,
                   &work->bar);
    GM_GameStatus |= 0x800000;
    if (++work->f1AA8 > 32) {
        if (gamed_over_state) {
            rexthnk_ask(work, 0, 0);
        } else {
            message_send_one(25342, 29169);
            message_send_one(29033, 12835);
            work->lost = 0;
            mgrex_saved = *work;
            GV_DestroyActor(&work->head);
            GM_GameStatus &= ~0x800000;
            GM_GameStatus &= ~0x8000;
            GCL_ExecProc(work->proc_radome, 0);
        }
    }
}

// Mode 4: the pit's end; after 39 frames saved and gone, the pit's proc run (unless the game is over).
void mgrex_pit_end(mgrex_work *work)
{
    work->walk_step = -1;
    if (work->move_done) {
        rexthnk_ask(work, 11, 0);
    }
    menu_bar_below(28, work->bar_shown * 1500 / work->bar_max, work->bar_life * 1500 / work->bar_max, 1500,
                   &work->bar);
    if (++work->f1AA8 > 39) {
        if (gamed_over_state) {
            rexthnk_ask(work, 0, 0);
        } else {
            message_send_one(25342, 29169);
            message_send_one(29033, 12835);
            work->lost = 0;
            mgrex_saved = *work;
            GV_DestroyActor(&work->head);
            GM_GameStatus &= ~0x8000;
            GCL_ExecProc(work->proc_pit, 0);
        }
    }
}

// Mode 0: the intro; mode 1 after 300 frames, an action at 180, sounds at 120 and 270.
void mgrex_start(mgrex_work *work)
{
    SVECTOR v;

    if (work->frames > 300) {
        work->goal = gamed_player_pos;
        work->mode = 1;
    }
    if (work->frames == 180) {
        rexthnk_ask(work, 0, 0);
    } else if (work->frames == 270) {
        v.vx = work->body.head.objs->parts[3].world.t[0];
        v.vy = work->body.head.objs->parts[3].world.t[1];
        v.vz = work->body.head.objs->parts[3].world.t[2];
        sound_play_at_vol(&v, 177, 63);
    }
    if (work->frames == 120) {
        sound_play_kind(&work->ctrl.pos, 179, 1);
    }
}

// Mode 5: only the pit's target, until message 12835 ends it.
void mgrex_pit_only(mgrex_work *work)
{
    SVECTOR v;
    message *msg;
    int n;

    if (!work->pit) {
        work->pit = target_alloc();
        v.vx = 400;
        v.vy = 600;
        v.vz = 400;
        target_set(work->pit, 148, 2, &v);
        target_set_weapon(work->pit, 1, -1, work->opt_d[2], 0, &zero_vector);
    }
    v.vx = work->pit_liq.head.objs->parts[1].world.t[0];
    v.vy = work->pit_liq.head.objs->parts[1].world.t[1];
    v.vz = work->pit_liq.head.objs->parts[1].world.t[2];
    GM_MoveTarget(work->pit, &v);
    n = message_receive(work->name, &msg);
    for (; n > 0; msg++, n--) {
        if (msg->data[0] == 12835) {
            GM_FreeTarget(work->pit);
            GV_DestroyActor(&work->head);
            break;
        }
    }
}

void mgrex_none(mgrex_work *work)
{
}

// A noise unless a louder or longer one is on.
static __inline__ void mgrex_noise(int level, int frames, SVECTOR *pos)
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

// A foot coming down (part 8 below 751): sound 184 (192 by the move) and a noise (255, 16 frames); sound 198 at
// frames 0 and 5 of the legs' actions 45 and 46; before mode 3, sound 199 when asked, once its ticks reach 6.
void mgrex_steps(mgrex_work *work)
{
    SVECTOR v;
    SVECTOR v2;
    MATRIX *foot;
    MATRIX *m;
    int down;
    int play;
    int se;

    down = work->feet_down;
    foot = &work->lleg.head.objs->parts[8].world;
    if (down & 1) {
        if (foot->t[1] > 750) {
            work->feet_down = down & ~1;
        }
    } else if (foot->t[1] <= 750) {
        work->feet_down = down | 1;
        v.vx = foot->t[0];
        v.vy = foot->t[1];
        v.vz = foot->t[2];
        sound_play_kind(&v, (work->move == 7 || work->move == 9) ? 192 : 184, 1);
        v.vy = -32000;
        mgrex_noise(255, 16, &v);
    }
    foot = &work->rleg.head.objs->parts[8].world;
    if (down & 2) {
        if (foot->t[1] > 750) {
            work->feet_down &= ~2;
        }
    } else if (foot->t[1] <= 750) {
        work->feet_down |= 2;
        v2.vx = foot->t[0];
        v2.vy = foot->t[1];
        v2.vz = foot->t[2];
        if (work->move == 8 || work->move == 9) {
            se = 192;
        } else {
            se = 184;
        }
        sound_play_kind(&v2, se, 1);
        v2.vy = -32000;
        mgrex_noise(255, 16, &v2);
    }

    m = 0;
    play = 0;
    if (work->lleg.head.override == 45) {
        if (work->lleg.head.m_ctrl->b.frame == 0) {
            play = 1;
            m = &work->lleg.head.objs->parts[12].world;
        }
        if (work->lleg.head.m_ctrl->b.frame == 5) {
            play = 1;
            m = &work->lleg.head.objs->parts[10].world;
        }
    }
    if (work->rleg.head.override == 46) {
        if (work->rleg.head.m_ctrl->b.frame == 0) {
            play = 1;
            m = &work->rleg.head.objs->parts[12].world;
        }
        if (work->rleg.head.m_ctrl->b.frame == 5) {
            play = 1;
            m = &work->rleg.head.objs->parts[10].world;
        }
    }
    if (play) {
        v.vx = m->t[0];
        v.vy = m->t[1];
        v.vz = m->t[2];
        sound_play_kind(&v, 198, 1);
    }

    if (work->mode < 3 && (work->feet_down & 4) && work->alert != 2) {
        work->feet_down &= ~4;
        mgrex_sound_time += gv_frame_time;
        if (mgrex_sound_time >= 6) {
            v.vx = work->body.head.objs->parts[6].world.t[0];
            v.vy = work->body.head.objs->parts[6].world.t[1];
            v.vz = work->body.head.objs->parts[6].world.t[2];
            mgrex_sound_time = 0;
            sound_play_kind(&v, 199, 1);
        }
    }
}

// Smoke from the legs' parts 7 at frame 59 of the body's action 48 (for 30 frames), 18 of 12 (8) and 24 of 9 (10).
// Sparks from a leg's part 10 or 12 by turns from frame 25 of its action 13 or 14, from both while attack_time is 25.
void mgrex_smoke(mgrex_work *work)
{
    MATRIX m;
    MATRIX turn;

    if (work->body.head.action == 48 && work->body.head.m_ctrl->a.frame == 59) {
        mg_smke2_new(&work->lleg.head.objs->parts[7].world, &mgrex_leg_smoke_at, &mgrex_leg_smoke_dir, 30);
        mg_smke2_new(&work->rleg.head.objs->parts[7].world, &mgrex_leg_smoke_at, &mgrex_leg_smoke_dir, 30);
    }
    if (work->body.head.action == 12 && work->body.head.m_ctrl->a.frame == 18) {
        mg_smke2_new(&work->lleg.head.objs->parts[7].world, &mgrex_leg_smoke_at, &mgrex_leg_smoke_dir, 8);
        mg_smke2_new(&work->rleg.head.objs->parts[7].world, &mgrex_leg_smoke_at, &mgrex_leg_smoke_dir, 8);
    }
    if (work->body.head.action == 9 && work->body.head.m_ctrl->a.frame == 24) {
        mg_smke2_new(&work->lleg.head.objs->parts[7].world, &mgrex_leg_smoke_at, &mgrex_leg_smoke_dir, 10);
        mg_smke2_new(&work->rleg.head.objs->parts[7].world, &mgrex_leg_smoke_at, &mgrex_leg_smoke_dir, 10);
    }

    if (work->lleg.head.action == 13) {
        if (work->lleg.head.m_ctrl->a.frame >= 25) {
            mgrex_spark_side = (mgrex_spark_side + 1) & 1;
            if (mgrex_spark_side == 1) {
                geom_set_matrix(&work->lleg.head.objs->parts[10].world);
            } else {
                geom_set_matrix(&work->lleg.head.objs->parts[12].world);
            }
            geom_move(&mgrex_spark_at);
            ReadRotMatrix(&m);
            turn = prim_identity;
            RotMatrixX(-200, &turn);
            MulMatrix(&m, &turn);
            spark2l_new(&m);
        }
        if (work->attack_time == 25) {
            geom_set_matrix(&work->lleg.head.objs->parts[10].world);
            geom_move(&mgrex_spark_at);
            ReadRotMatrix(&m);
            turn = prim_identity;
            RotMatrixX(-800, &turn);
            MulMatrix(&m, &turn);
            spark2l_new(&m);
            geom_set_matrix(&work->lleg.head.objs->parts[12].world);
            geom_move(&mgrex_spark_at);
            ReadRotMatrix(&m);
            turn = prim_identity;
            RotMatrixX(-800, &turn);
            MulMatrix(&m, &turn);
            spark2l_new(&m);
        }
    }
    if (work->rleg.head.action == 14) {
        if (work->rleg.head.m_ctrl->a.frame >= 25) {
            mgrex_spark_side = (mgrex_spark_side + 1) & 1;
            if (mgrex_spark_side) {
                geom_set_matrix(&work->rleg.head.objs->parts[10].world);
            } else {
                geom_set_matrix(&work->rleg.head.objs->parts[12].world);
            }
            geom_move(&mgrex_spark_at);
            ReadRotMatrix(&m);
            turn = prim_identity;
            RotMatrixX(-200, &turn);
            MulMatrix(&m, &turn);
            spark2l_new(&m);
        }
        if (work->attack_time == 25) {
            geom_set_matrix(&work->rleg.head.objs->parts[10].world);
            geom_move(&mgrex_spark_at);
            ReadRotMatrix(&m);
            turn = prim_identity;
            RotMatrixX(-800, &turn);
            MulMatrix(&m, &turn);
            spark2l_new(&m);
            geom_set_matrix(&work->rleg.head.objs->parts[12].world);
            geom_move(&mgrex_spark_at);
            ReadRotMatrix(&m);
            turn = prim_identity;
            RotMatrixX(-800, &turn);
            MulMatrix(&m, &turn);
            spark2l_new(&m);
        }
    }
}
