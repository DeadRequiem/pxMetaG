// Sniper Wolf (s10a, s10ar and s12a): she lies at 'r' with her rifle, its laser sight on the player; her AI is in
// units of no file. Her life bar ("WOLF") is out of 1024. Seen through a scope, her scope glints.
#include "sdk.h"
#include "gte.h"
#include "actor.h"
#include "gvd.h"
#include "mem.h"
#include "pad.h"
#include "display.h"
#include "dg.h"
#include "prim.h"
#include "chanl.h"
#include "control.h"
#include "map.h"
#include "line.h"
#include "object.h"
#include "motion.h"
#include "target.h"
#include "light.h"
#include "geom.h"
#include "text.h"
#include "camera.h"
#include "sound.h"
#include "strctrl.h"
#include "menuman.h"
#include "rmissile.h"
#include "gamed.h"
#include "gcl.h"
#include "util.h"
#include "smokefx.h"
#include "lzrglow.h"
#include "wolf2.h"

#define ABS(x) ((x) >= 0 ? (x) : -(x))

typedef struct {
    char s[5];
} wolf2_text;

extern int gv_frame_count;
extern int GM_GameStatus;
extern int gamed_over_state;
extern SVECTOR zero_vector;
extern SVECTOR gamed_player_pos;
// In each stage's data:
extern wolf2_text wolf2_name;           // the bar's name, copied from wolf2_name_text
extern wolf2_text wolf2_name_text;      // "WOLF"
extern unsigned char wolf2_sniper[];    // "sniper", her model and motion
extern unsigned char wolf2_cold_model[];        // "snp_cold"
extern unsigned char wolf2_rifle_model[];       // "rifle"
extern unsigned char wolf2_laser_texture[];     // "lsight"
extern RECT wolf2_dot_rect;             // 0, 0, 2, 2
extern char wolf2_file[];               // "wolf2.c"

// Her 'c' procedure with the player's place.
void wolf2_run_c(wolf2_work *work)
{
    script_args args;
    int vals[3];

    if (work->f9C0 >= 0) {
        args.argc = 3;
        args.argv = vals;
        vals[0] = gamed_player_pos.vx;
        vals[1] = gamed_player_pos.vy;
        vals[2] = gamed_player_pos.vz;
        GCL_ExecProc(work->f9C0, &args);
    }
}

// Her 'j' procedure with her place, her heading and her lives.
void wolf2_run_j(wolf2_work *work)
{
    script_args args;
    int vals[5];

    vals[0] = work->ctrl.pos.vx;
    vals[1] = work->ctrl.pos.vy;
    vals[2] = work->ctrl.pos.vz;
    vals[3] = work->ctrl.rot.vy;
    vals[4] = work->lives;
    args.argc = 5;
    args.argv = vals;
    GCL_ForceExecProc(work->f9E4, &args);
}

// The dot's colour: red the level, green and blue a quarter of it.
void wolf2_dot_level(TILE *packs, int level)
{
    setRGB0(packs, level, level / 4, level / 4);
}

// The dot's two packets: 2 by 2 tiles.
void wolf2_dot_packs(TILE *packs)
{
    int i;

    for (i = 2; i > 0; i--) {
        setlen(packs, 3);
        setcode(packs, 0x60);
        setRGB0(packs, 255, 63, 63);
        packs->w = 2;
        packs->h = 2;
        packs++;
    }
}

// The laser's eight packets: 8 texels across each, one row of the texture down, the row moving with phase.
// Not built: kept as assembly until it matches (open-items.md).
void wolf2_laser_rows(POLY_FT4 *packs, dg_texture *tex, int phase)
{
    int i;
    int u;
    int v;

    phase &= 63;
    v = tex->v + phase;
    u = tex->u;
    for (i = 8; i > 0; i--) {
        packs->u0 = u;
        packs->v0 = v;
        packs->u1 = u + 7;
        packs->v1 = v;
        packs->u2 = u;
        packs->v2 = v;
        packs->u3 = u + 7;
        packs->v3 = v;
        u += 8;
        packs++;
    }
}

// The laser's eight packets: see-through, grey 20.
void wolf2_laser_packs(POLY_FT4 *packs, dg_texture *tex)
{
    int i;

    for (i = 8; i > 0; i--) {
        setPolyFT4(packs);
        setSemiTrans(packs, 1);
        setRGB0(packs, 20, 20, 20);
        packs->tpage = tex->tpage;
        packs->clut = tex->clut;
        packs++;
    }
}

// The script's next vectors into out, while there are any; how many.
int wolf2_parse_vectors(unsigned char *opt, SVECTOR *out)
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

int mts_get_vbl_count(void);
void *cinema_new(int time, int dark);
int cinema_stop(void *work);
int GM_ConfigMotionControl(gm_object *obj, motion_ctrl *m, int name, motion_joint *a_joints, motion_joint *b_joints,
                           control *ctrl, SVECTOR *rots);
// Units of no file (the same three stages):

void wolf2_bar_draw(wolf2_work *work);
void wolf2_bar_init(wolf2_work *work);
void wolf2_look(wolf2_work *work);
void wolf2_think(wolf2_work *work);
void wolf2_ai_init(wolf2_work *work);
void wolf2_dot_colour(TILE *packs);

void wolf2_read_point(unsigned char *opt, SVECTOR *v)
{
    unsigned char *s;

    s = parse_next();
    if (s) {
        parse_vector(s, (short *)v);
    }
}

// The bar, 1024 long; with her place given ('r') it goes once it has stood still 30 frames.
void wolf2_bar_draw(wolf2_work *work)
{
    int life;
    int shown;
    int drawn;
    int level;

    if (work->no_lives) {
        return;
    }
    life = work->life / 8 * 8;
    if (life < 0) {
        life = 0;
    }
    shown = work->shown;
    level = life;
    drawn = shown;
    if (shown < life) {
        drawn = life;
        shown = life;
    }
    if (work->placed == 1 && shown == life) {
        if (work->full_frames >= 30) {
            return;
        }
        work->full_frames++;
    }
    menu_bar_below_at(16, 28, drawn, level, &work->bar);
    if (life < shown) {
        work->shown -= 8;
    }
}

void wolf2_bar_init(wolf2_work *work)
{
    work->shown = work->life / 8 * 8;
    wolf2_name = wolf2_name_text;
    work->bar.name = wolf2_name.s;
    work->bar.left[0] = 16;
    work->bar.left[1] = 111;
    work->bar.left[2] = 159;
    work->bar.right[0] = 31;
    work->bar.right[1] = 223;
    work->bar.right[2] = 127;
}

// Channel 1's camera for the cut: at height 4000 and half the player's x, behind the player by 2000 and a quarter of
// the player's x distance from her, looking at the player.
void wolf2_look(wolf2_work *work)
{
    SVECTOR eye;
    SVECTOR at;
    SVECTOR pos;

    pos = gamed_player_pos;
    pos.vy = 2500;
    eye.vy = 4000;
    eye.vx = gamed_player_pos.vx / 2;
    eye.vz = gamed_player_pos.vz + 2000 +
             (work->ctrl.pos.vx - gamed_player_pos.vx >= 0 ? (work->ctrl.pos.vx - gamed_player_pos.vx) / 4
                                                           : (gamed_player_pos.vx - work->ctrl.pos.vx) / 4);
    at.vx = (eye.vx * 15 + pos.vx) / 16;
    at.vy = (eye.vy * 15 + pos.vy) / 16;
    at.vz = (eye.vz * 15 + pos.vz) / 16;
    display_look_at(&chanl_channels[1], &eye, &at, 320);
    camera_final.v.eye = eye;
    camera_final.v.target = at;
    camera_cam.shake = 0;
    camera_cam.screen_dist = 320;
}

// With her place given ('r') she does not think: in the cold model the player past z -14000 loses weapon and item
// (boxes kept) and the cut starts; she goes once the player is within 'g' or crosses her x.
void wolf2_act(wolf2_work *work)
{
    control *ctrl;
    SVECTOR pos;
    int phase;
    int level;

    if (gamed_over_state && !work->stream_stopped) {
        work->stream_stopped = 1;
        GM_StreamPlayStop();
    }
    if (!work->stream_stopped && strctrl_status() == 1) {
        GM_StreamPlayStop();
    }
    if (work->bar_state == 2) {
        wolf2_bar_draw(work);
    }
    if (work->bar_state == 1) {
        work->bar_state = 2;
        wolf2_bar_init(work);
        wolf2_bar_draw(work);
    }
    if (work->no_lives) {
        work->ctrl.pos.vx = 4201;
        work->ctrl.pos.vz = -16766;
        work->ctrl.rot.vy = 2048;
        work->ctrl.turn.vy = 2048;
    }
    ctrl = &work->ctrl;
    if (!work->kind) {
        work->ctrl.step.vz = 0;
    }
    GM_ActControl(ctrl);
    object_act(&work->obj.head);
    object_act(&work->rifle.head);
    if (D_800B7534.item == 6) {                                 // the thermal goggles
        work->obj.head.objs->flags |= 0x100;
    } else {
        work->obj.head.objs->flags &= ~0x100;
    }
    DG_GetLightMatrix2(&ctrl->pos, work->light);
    if ((gv_frame_count & 0x3F) == 0) {
        work->laser_step = rand_below(2) + 1;
    }
    work->laser_phase = phase = work->laser_phase + work->laser_step;
    wolf2_laser_rows((POLY_FT4 *)work->laser->packs[0], work->laser_tex, phase);
    wolf2_laser_rows((POLY_FT4 *)work->laser->packs[1], work->laser_tex, phase);
    level = work->obj.head.objs->parts[4].screen.m[2][1] / 16;
    if (level <= 0) {
        level = 1;
    }
    if (level >= 256) {
        level = 255;
    }
    wolf2_dot_level((TILE *)work->dot->packs[0], level);
    wolf2_dot_level((TILE *)work->dot->packs[1], level);
    if (work->cut == 1 && var_link[11] && !gamed_over_state) {
        GM_GameStatus |= 0x10000000;
        wolf2_look(work);
        if (work->ctrl.pos.vx > gamed_player_pos.vx) {
            pad_fixed.pad[0] = 0x2000;
        } else {
            pad_fixed.pad[0] = 0x8000;
        }
    }
    if (work->placed == 1) {
        if (work->kind && gamed_player_pos.vz < -14000 && !work->cut) {
            D_800B7534.weapon = -1;
            GM_GameStatus |= 0x4A0000;
            if (D_800B7534.item != 2 && D_800B7534.item != 3 && D_800B7534.item != 4) {  // the boxes kept
                D_800B7534.item = -1;
            }
            work->cinema = cinema_new(2000000000, 0);
            work->cut = 1;
            if (work->ctrl.pos.vx > gamed_player_pos.vx) {
                work->side = 1;
                work->side2 = 1;
            } else {
                work->side = -1;
                work->side2 = -1;
            }
        }
        if (vec_distance(&work->ctrl.pos, &gamed_player_pos) < work->near ||
            (work->side2 == -1 && work->ctrl.pos.vx > gamed_player_pos.vx) ||
            (work->side2 == 1 && work->ctrl.pos.vx <= gamed_player_pos.vx)) {
            GM_GameStatus &= ~0x10000000;
            cinema_stop(work->cinema);
            work->cinema = 0;
            GV_DestroyActor(&work->head);
        }
    } else {
        wolf2_think(work);
    }
    if ((gv_frame_count & 0x7F) == 0) {
        smoke_drift(&work->obj.head.objs->parts[6].world);
        if (work->lives <= 0 && rmissile.guided == 1 && (pads[2].status & 0x10)) {
            pos.vx = (work->ctrl.pos.vx - rmissile.pos.vx) / 3;
            pos.vy = 0;
            pos.vz = (work->ctrl.pos.vz - rmissile.pos.vz) / 3;
            pos.vx = rmissile.pos.vx + pos.vx;
            pos.vy = rmissile.pos.vy + pos.vy;
            pos.vz = rmissile.pos.vz + pos.vz;
            sound_play_at(&pos, 132);
        }
    }
}

int wolf2_init(wolf2_work *work, int name, int where)
{
    SVECTOR place[2];
    control *ctrl;
    gm_object_full *obj;
    gm_object_full *rifle;
    unsigned char *opt;
    dg_prim *prim;
    dg_texture *tex;
    wolf2_veil *veil;
    int i;

    ctrl = &work->ctrl;
    work->laser_step = 1;
    work->laser_phase = 0;
    work->f7D4 = 1000;
    if (InitControl(ctrl, name, where) < 0) {
        return -1;
    }
    GM_ConfigControlAttribute(ctrl, 5);
    GM_ConfigControlHazard(ctrl, -1, -1, -1);
    GM_ConfigControlInterp(ctrl, 4);
    opt = GCL_GetOption('u');
    if (opt) {
        work->n_points = parse_int(opt);
    } else {
        work->n_points = 1;
    }
    opt = GCL_GetOption('p');
    if (opt) {
        for (i = 0; i < work->n_points; i++) {
            wolf2_read_point(opt, &work->points[i]);
        }
    } else {
        for (i = 0; i < work->n_points; i++) {
            work->points[i] = zero_vector;
        }
    }
    if (GCL_GetOption('m')) {
        for (i = 0; i < work->n_points; i++) {
            opt = parse_next();
            if (opt) {
                work->point_values[i] = parse_int(opt);
            }
        }
    } else {
        for (i = 0; i < work->n_points; i++) {
            work->point_values[i] = 0;
        }
    }
    work->f724 = 300000;
    work->f6E0 = 5;
    opt = GCL_GetOption('h');
    if (opt) {
        work->max_lives = parse_int(opt);
    } else {
        work->max_lives = 5;
    }
    work->lives = work->max_lives;
    if (work->max_lives == -1) {
        work->no_lives = 1;
    } else {
        work->no_lives = 0;
    }
    work->fA6C = 0;
    obj = &work->obj;
    rifle = &work->rifle;
    opt = GCL_GetOption('k');
    if (opt) {
        work->kind = parse_int(opt);
    } else {
        work->kind = 0;
    }
    if (work->kind == 0) {
        GM_InitObject(obj, name_code(wolf2_sniper), 557, name_code(wolf2_sniper));
    } else {
        GM_InitObject(obj, name_code(wolf2_cold_model), 557, name_code(wolf2_sniper));
    }
    opt = GCL_GetOption('o');
    if (opt) {
        work->f9D0 = parse_int(opt);
    } else {
        work->f9D0 = 17250;
    }
    opt = GCL_GetOption('c');
    if (opt) {
        work->f9C0 = parse_int(opt);
        work->f9C4 = 1;
    } else {
        work->f9C0 = -1;
        work->f9C4 = 0;
    }
    opt = GCL_GetOption('j');
    if (opt) {
        work->f9E4 = parse_int(opt);
    } else {
        work->f9E4 = -1;
    }
    opt = GCL_GetOption('r');
    if (opt) {
        wolf2_parse_vectors(opt, place);
        if (place[1].vy == 0) {
            work->ctrl.pos = place[0];
            work->ctrl.rot.vx = 0;
            work->ctrl.rot.vy = place[1].vx;
            work->ctrl.rot.vz = 0;
            work->ctrl.turn = work->ctrl.rot;
            work->placed = 1;
        } else {
            work->lives = place[1].vy;
        }
    }
    work->hit_damage = 1024 / work->max_lives + 1;
    work->f9C8 = -1;
    opt = GCL_GetOption('d');
    if (opt) {
        work->f9C8 = parse_int(opt);
    } else {
        work->f9C8 = -1;
    }
    opt = GCL_GetOption('i');
    if (opt) {
        work->f9E0 = parse_int(opt);
    } else {
        work->f9E0 = -1;
    }
    opt = GCL_GetOption('e');
    if (opt) {
        work->fA4C = parse_int(opt);
    } else {
        work->fA4C = -1;
    }
    opt = GCL_GetOption('g');
    if (opt) {
        work->near = parse_int(opt);
    } else {
        work->near = 5000;
    }
    opt = GCL_GetOption('q');
    if (opt) {
        work->f9E8 = parse_int(opt);
    } else {
        work->f9E8 = 0;
    }
    GM_ConfigObjectJoint(&obj->head);
    GM_ConfigMotionControl(&obj->head, &work->m, name_code(wolf2_sniper), work->joints, 0, ctrl, work->rots);
    GM_ConfigObjectLight(&obj->head, work->light);
    GM_InitObject(rifle, name_code(wolf2_rifle_model), 109, 0);
    GM_ConfigObjectLight(&rifle->head, work->light);
    GM_ConfigObjectRoot(&rifle->head, &obj->head, 4);
    wolf2_ai_init(work);
    prim = prim_make(21, 8, 0, work->laser_verts, 0);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    work->laser = prim;
    if (!prim) {
        return -1;
    }
    prim->ot_offset = 2000;
    tex = text_get(name_code(wolf2_laser_texture));
    work->laser_tex = tex;
    if (!tex) {
        return -1;
    }
    wolf2_laser_packs((POLY_FT4 *)prim->packs[0], tex);
    wolf2_laser_packs((POLY_FT4 *)prim->packs[1], tex);
    for (i = 16; i > 0; i--) {                                  // [16] to [1] (open-items.md)
        work->laser_verts[i].vx = 0;
        work->laser_verts[i].vy = -215;
        work->laser_verts[i].vz = 32;
    }
    work->laser->n = 8;
    prim = prim_make(1033, 2, 0, work->dot_verts, &wolf2_dot_rect);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    work->dot = prim;
    if (!prim) {
        return -1;
    }
    wolf2_dot_packs((TILE *)prim->packs[0]);
    wolf2_dot_packs((TILE *)prim->packs[1]);
    prim->ot_offset = 100;
    prim->flags &= ~0x100;
    veil = mem_alloc_area2(sizeof(wolf2_veil));
    work->veil = veil;
    if (!veil) {
        return -1;
    }
    setlen(&veil->mode[0], 1);
    setlen(&veil->mode[1], 1);
    setlen(&veil->tile[0], 3);
    setcode(&veil->tile[0], 0x62);
    veil->mode[0].code[0] = 0xE1000220;
    veil->mode[1].code[0] = 0xE1000220;
    veil->tile[0].x0 = -160;
    veil->tile[0].y0 = -112;
    veil->tile[0].w = 320;
    veil->tile[0].h = 224;
    veil->tile[1] = veil->tile[0];
    setRGB0(&veil->tile[0], 0, 0, 0);
    setRGB0(&veil->tile[1], 0, 0, 0);
    work->glint = zero_vector;
    if (work->no_lives) {
        work->f9C0 = -1;
        work->f9E4 = -1;
        work->f9C8 = -1;
        work->fA4C = -1;
        work->f9E0 = -1;
    }
    return 0;
}

void wolf2_die(wolf2_work *work)
{
    dg_prim *prim;

    GM_GameStatus &= ~0x10000000;
    control_free(&work->ctrl);
    GM_FreeObject(&work->obj.head);
    GM_FreeObject(&work->rifle.head);
    GM_FreeTarget(work->body);
    GM_FreeTarget(work->body2);
    prim = work->laser;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
    prim = work->dot;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
    if (work->veil) {
        mem_void_area2((char *)work->veil);
    }
    if (work->placed == 1 && work->f9C4 == 1) {
        wolf2_run_c(work);
    } else if (work->f9E4 != -1) {
        wolf2_run_j(work);
    }
}

int wolf2_targets(wolf2_work *work)
{
    SVECTOR size;
    target *t;

    size.vx = 250;
    size.vy = 1000;
    size.vz = 250;
    t = target_alloc();
    work->body = t;
    if (!t) {
        return -1;
    }
    target_set(t, 16, 2, &size);
    t->class |= 0x200;
    t = target_alloc();
    work->body2 = t;
    if (!t) {
        return -1;
    }
    target_set(t, 16, 2, &size);
    t->class |= 0x200;
    work->life = 1024;
    return 0;
}

// The random generator stepped by the frame count first, so that she differs each time.
int wolf2_start(wolf2_work *work, int name, int where)
{
    int n;
    int i;

    n = mts_get_vbl_count() % 256;
    for (i = 0; i < n; i++) {
        rand_below(4096);
    }
    work->f9AC.vx = 0;
    work->f9AC.vy = 0;
    work->f9AC.vz = 0;
    work->f9F0 = 0;
    work->stream_stopped = 0;
    return wolf2_init(work, name, where) >> 31;
}

void *wolf2_new(int name, int where)
{
    wolf2_work *work;

    work = actor_new(4, sizeof(wolf2_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)wolf2_act, (actor_routine)wolf2_die, wolf2_file);
        if (wolf2_start(work, name, where) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        if (wolf2_targets(work) < 0) {
            return 0;
        }
    }
    return work;
}

void wolf2_targets_update(wolf2_work *work)
{
    control *ctrl;

    work->body->class = 21;
    work->body2->class = 21;
    work->ctrl.height = work->obj.head.height;
    ctrl = &work->ctrl;
    if (work->fall < 0 && ctrl->level_hit) {
        work->fall = 0;
    }
    work->fall -= 16;
    ctrl->step.vy = work->fall;
}

void wolf2_ai_init(wolf2_work *work)
{
    wolfthnk_init(work);
}

void wolf2_think(wolf2_work *work)
{
    wolfthnk_think(work);
    wolf2_targets_update(work);
}

// Four poses' sizes for her two targets (which pose is which is the AI's).
void wolf2_size_a(wolf2_work *work)
{
    work->fA5C = 5;
    work->body_offset.vy = 0;
    work->body->size.vx = 150;
    work->body->size.vy = 200;
    work->body->size.vz = 150;
    work->fA60 = 0;
    work->body2_offset.vy = -300;
    work->body2->size.vx = 150;
    work->body2->size.vy = 500;
    work->body2->size.vz = 150;
}

void wolf2_size_b(wolf2_work *work)
{
    work->fA5C = 0;
    work->body_offset.vy = 500;
    work->body->size.vx = 10;
    work->body->size.vy = 500;
    work->body->size.vz = 100;
    work->fA60 = 0;
    work->body2_offset.vy = -500;
    work->body2->size.vx = 10;
    work->body2->size.vy = 500;
    work->body2->size.vz = 100;
}

void wolf2_size_c(wolf2_work *work)
{
    work->fA5C = 0;
    work->body_offset.vy = 200;
    work->body->size.vx = 250;
    work->body->size.vy = 200;
    work->body->size.vz = 250;
    work->fA60 = 0;
    work->body2_offset.vy = -200;
    work->body2->size.vx = 250;
    work->body2->size.vy = 200;
    work->body2->size.vz = 250;
}

void wolf2_size_d(wolf2_work *work)
{
    work->fA5C = 0;
    work->body_offset.vy = 125;
    work->body->size.vx = 350;
    work->body->size.vy = 125;
    work->body->size.vz = 350;
    work->fA60 = 0;
    work->body2_offset.vy = -125;
    work->body2->size.vx = 350;
    work->body2->size.vy = 125;
    work->body2->size.vz = 350;
}

// The turn from a to b, x up and y around.
void wolf2_turn_to(int dist, SVECTOR *a, SVECTOR *b, SVECTOR *rot)
{
    int dy;

    dy = a->vy - b->vy;
    rot->vy = ratan2(a->vx - b->vx, a->vz - b->vz) & 0xFFF;
    rot->vx = ratan2(dist, dy) & 0xFFF;
    rot->vz = 0;
}

void wolf2_set_wait(wolf2_work *work)
{
    int n;

    n = rand_below(16);
    work->wait = n;
    switch (var_link[1]) {                                      // the difficulty
    case 0:
        work->wait = n + 150;
        break;
    case 1:
        work->wait = n + 120;
        break;
    case 2:
        work->wait = n + 90;
        break;
    default:
        work->wait = work->wait + 20;
        break;
    }
}

void wolf2_set_mode(wolf2_work *work, int mode)
{
    wolf2_set_wait(work);
    work->aim_dx = rand_around(16);
    work->aim_dy = rand_around(16);
    work->mode = mode;
}

void wolf2_clear(SVECTOR *v, int n)
{
    int i;

    for (i = 0; i < n; i++) {
        *v++ = zero_vector;
    }
}

// Her aim: the rifle's part turned toward work->aim, with a sway in a (a triangle from f71C when f720 is 0, sines
// when 1 to 3) scaled by b and c.
void wolf2_aim(wolf2_work *work, int a, int b, int c)
{
    int sx;
    int sy;
    int dx;
    int dz;
    int s;
    int t;
    int start;
    int d;
    int off;
    int rx;
    int ry;

    if (work->mode == 20) {
        return;
    }
    sx = 0;
    sy = 0;
    if (!work->f718) {
        start = work->f71C;
        switch (work->f720) {
        case 0:
            if (a < start) {
                a = 0;
            } else if (a <= start + 32) {
                a = start - a;
            } else if (a <= start + 96) {
                a = a - start - 64;
            } else if (a <= start + 128) {
                d = a - 64;
                a = start - d;
            } else {
                a = 0;
            }
            sx = b * a / 32;
            sy = c * a / 32;
            break;
        case 1:
        case 2:
        case 3:
            if (a < 0) {
                sx = 0;
                sy = 0;
                work->aim_dx = 0;
                work->aim_dy = 0;
            } else {
                s = rsin(a * 32);
                t = rsin(a * 16);
                if (s == 0) {
                    work->aim_dy = rand_around(16);
                    c = work->aim_dy;
                }
                sx = t / 1024;
                sy = c * s / 4096;
            }
            break;
        }
    }
    dx = (work->aim.vx - work->obj.head.objs->parts[4].world.t[0]) >> 1;
    dz = (work->aim.vz - work->obj.head.objs->parts[4].world.t[2]) >> 1;
    ry = (sy + ratan2(dx, dz)) & 0xFFF;
    rx = ratan2(SquareRoot0(dz * dz + dx * dx), (work->aim.vy - work->obj.head.objs->parts[4].world.t[1]) >> 1);
    off = sx - 1024;
    rx = (rx + off) & 0xFFF;
    switch (work->mode) {                                       // case values unknown (open-items.md)
    case 1:
    case 2:
        work->adjust[4].vx = rx;
        work->adjust[6].vx = rx;
        work->adjust[7].vx = rx;
        work->adjust[1].vy = ry;
        break;
    default:
        work->adjust[4].vx = rx;
        work->adjust[6].vx = rx;
        work->adjust[7].vx = rx;
        work->adjust[1].vy = ry;
        break;
    }
}

void wolf2_dot_colour(TILE *packs)
{
    int i;

    for (i = 2; i > 0; i--) {
        setRGB0(packs, 255, 63, 63);
        packs++;
    }
}

// The laser sight, from the rifle's muzzle to the first target or wall (not drawn with no hit); seen down a zoomed
// scope with her on screen and the hit near the screen's middle, it glints instead (sound 99), with two puffs.
void wolf2_laser(wolf2_work *work)
{
    SVECTOR step;
    SVECTOR from;
    SVECTOR a;
    SVECTOR mid;
    VECTOR to;
    VECTOR k;
    MATRIX m;
    MATRIX m2;
    SVECTOR scr;
    long p;
    long flag;
    map_record *map;
    int far;
    int n;
    int hit;
    int hit_target;
    int i;
    int seg;
    dg_chanl *ch;

    if (work->laser_on != 1) {
        work->dot->flags |= 0x100;
        work->laser->flags |= 0x100;
        return;
    }
    work->dot->flags &= ~0x100;
    work->laser->flags &= ~0x100;
    seg = 30000;
    n = work->laser_len / seg + 1;
    far = 0;
    map = work->ctrl.map;
    step.vx = 0;
    step.vy = -30000;
    step.vz = 0;
    from.vx = 0;
    from.vy = -550;
    from.vz = 100;
    m = work->obj.head.objs->parts[4].world;
    m.t[0] = 0;
    m.t[1] = 0;
    m.t[2] = 0;
    geom_set_matrix(&m);
    geom_transform(&step, &step, 1);
    m = work->obj.head.objs->parts[4].world;
    geom_set_matrix(&m);
    geom_transform(&from, &from, 1);
    work->dot_verts[0] = from;
    work->dot_verts[1] = from;
    wolf2_dot_colour((TILE *)work->dot->packs[gv_buffer]);
    hit = 0;
    hit_target = 0;
    mid = from;
    for (i = 0; i < n; i++) {
        a = from;
        to.vx = from.vx + step.vx;
        to.vy = from.vy + step.vy;
        to.vz = from.vz + step.vz;
        if (ABS(to.vx) > 0x8000 || ABS(to.vy) > 0x8000 || ABS(to.vz) > 0x8000) {
            // the step cut where it would leave the short range
            if (to.vx > 32700) {
                k.vx = 32700 - from.vx;
                step.vy = step.vy * k.vx / step.vx;
                step.vz = step.vz * k.vx / step.vx;
                to.vy = from.vy + step.vy;
                to.vz = from.vz + step.vz;
                to.vx = 32700;
            } else if (to.vx < -32700) {
                k.vx = -32700 - from.vx;
                step.vy = step.vy * k.vx / step.vx;
                step.vz = step.vz * k.vx / step.vx;
                to.vy = from.vy + step.vy;
                to.vz = from.vz + step.vz;
                to.vx = -32700;
            }
            if (to.vy > 32700) {
                k.vy = 32700 - from.vy;
                step.vx = step.vx * k.vy / step.vy;
                step.vz = step.vz * k.vy / step.vy;
                to.vx = from.vx + step.vx;
                to.vz = from.vz + step.vz;
                to.vy = 32700;
            } else if (to.vy < -32700) {
                k.vy = -32700 - from.vy;
                step.vx = step.vx * k.vy / step.vy;
                step.vz = step.vz * k.vy / step.vy;
                to.vx = from.vx + step.vx;
                to.vz = from.vz + step.vz;
                to.vy = -32700;
            }
            if (to.vz > 32700) {
                k.vz = 32700 - from.vz;
                step.vy = step.vy * k.vz / step.vz;
                step.vx = step.vx * k.vz / step.vz;
                to.vx = from.vx + step.vx;
                to.vy = from.vy + step.vy;
                to.vz = 32700;
            } else if (to.vz < -32700) {
                k.vz = -32700 - from.vz;
                step.vy = step.vy * k.vz / step.vz;
                step.vx = step.vx * k.vz / step.vz;
                to.vx = from.vx + step.vx;
                to.vy = from.vy + step.vy;
                to.vz = -32700;
            }
        }
        from.vx = to.vx;
        from.vy = to.vy;
        from.vz = to.vz;
        if (target_line_nearest(&a, &from, map->bits, &from, 2)) {
            hit = 1;
            hit_target = 1;
        }
        if (line_test(map->hzd, &a, &from, 5, 4)) {
            line_hit_point(&from);
            hit = 1;
        }
        if (hit) {
            from.vx += rand_around(16);
            from.vy += rand_around(16);
            from.vz += rand_around(16);
            geom_mark_visible(&work->ctrl.pos, 1);
            if (work->ctrl.pos.pad == 1 && camera_cam.screen_dist > 900 && !work->f9A8 && hit_target == 1 &&
                (D_800B7534.weapon == 9 || D_800B7534.item == 1)) {
                ch = &chanl_channels[1];
                display_set_screen(&ch->area, ch->screen_dist);
                gte_SetRotMatrix(&ch->view);
                gte_SetTransMatrix(&ch->view);
                RotTransPers(&from, (long *)&scr, &p, &flag);
                i = (ABS(160 - scr.vx) + ABS(102 - scr.vy)) & 0xFFF;
                if (i < 90) {
                    work->glinted = 1;
                    sound_play_with(0, 127, 99);
                    work->dot->flags |= 0x100;
                    work->laser->flags |= 0x100;
                    i = (90 - i) / 2 + 160;
                    if (work->glint.vx < i) {
                        work->glint.vx = i;
                        work->glint.vy = i / 4;
                        work->glint.vz = 0;
                    }
                    m2 = m;
                    m2.t[0] = (work->aim.vx * 3 + work->obj.head.objs->parts[4].world.t[0]) / 4;
                    m2.t[1] = (work->aim.vy * 3 + work->obj.head.objs->parts[4].world.t[1]) / 4;
                    m2.t[2] = (work->aim.vz * 3 + work->obj.head.objs->parts[4].world.t[2]) / 4;
                    geom_set_matrix(&m2);
                    step = zero_vector;
                    step.vy = (camera_cam.screen_dist - 320) * 17000 / 3401 - (work->laser_len / 4 - 1000);
                    geom_transform(&step, &mid, 1);
                    mid.vx += rand_around(8);
                    mid.vy += rand_around(8);
                    mid.vz += rand_around(8);
                    lzrglow_large(&mid, 0);
                    mid.vx += rand_around(128);
                    mid.vy += rand_around(128);
                    mid.vz += rand_around(128);
                    lzrglow_large(&mid, 1);
                    step.vx = work->obj.head.objs->parts[4].world.t[0];
                    step.vy = work->obj.head.objs->parts[4].world.t[1];
                    step.vz = work->obj.head.objs->parts[4].world.t[2];
                    for (i = 0; i < 8; i++) {
                        work->laser_verts[i * 2] = step;
                        work->laser_verts[i * 2 + 1] = step;
                    }
                }
                return;
            }
            vec_sub(&a, &from, &step);
            far = i * 30000 + vec_length(&step);
            break;
        }
    }
    step.vx = 0;
    step.vy = -far / 8;
    step.vz = 0;
    from = mid;
    if (work->lives <= 0) {
        for (i = 0; i < 8; i++) {
            work->laser_verts[i * 2] = from;
            work->laser_verts[i * 2 + 1] = from;
        }
    } else {
        for (i = 0; i < 8; i++) {
            m.t[0] = from.vx;
            m.t[1] = from.vy;
            m.t[2] = from.vz;
            work->laser_verts[i * 2] = from;
            geom_set_matrix(&m);
            geom_transform(&step, &from, 1);
            work->laser_verts[i * 2 + 1] = from;
        }
    }
    work->dot_verts[1] = work->laser_verts[15];
}
