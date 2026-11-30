// Vulcan Raven (s15a and s15c), moved by his think code (valthnk.c), with his gun's "barrel" on part 4 of his model.
// He stands at cell 'p' of a 4 by 4 grid; his life bar ("RAVEN") is out of 'h' (1024). With 's' 2 he is not made.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "prim.h"
#include "chanl.h"
#include "control.h"
#include "map.h"
#include "object.h"
#include "motion.h"
#include "target.h"
#include "light.h"
#include "approach.h"
#include "sound.h"
#include "menuman.h"
#include "gcl.h"
#include "util.h"
#include "geom.h"
#include "smokefx.h"
#include "fadeio.h"
#include "valcan.h"

typedef struct {
    char s[6];
} valcan_text;

extern int GM_CurrentMap;
extern int gv_frame_count;
extern SVECTOR zero_vector;
extern SVECTOR gamed_player_pos;
// In each stage's data:
extern SVECTOR valcan_pos;              // his place, each frame
extern int valcan_last_state;           // his state when he ended
extern unsigned char valcan_model[];    // "val_wep"
extern unsigned char valcan_motion[];   // "val_15a"
extern unsigned char valcan_barrel_model[];     // "barrel"
extern unsigned char valcan_shadow_texture[];   // "shadow"
extern SVECTOR valcan_size;             // 500, 1000, 500
extern SVECTOR valcan_push_size;        // 800, 2000, 800
extern char valcan_file[];              // "valcan.c"
extern SVECTOR valcan_shadow_corners[2];    // (500, 0, 1000) and (-500, 0, 1000)
extern valcan_text valcan_name;         // the bar's name, copied from valcan_name_text
extern valcan_text valcan_name_text;    // "RAVEN"

int GM_ConfigMotionControl(gm_object *obj, motion_ctrl *m, int name, motion_joint *a_joints, motion_joint *b_joints,
                           control *ctrl, SVECTOR *rots);
int GM_PushTarget(target *self);
int mts_get_vbl_count(void);

// The direction from one place to another (0 to 4095).
int valcan_direction(SVECTOR *from, SVECTOR *to)
{
    SVECTOR d;

    vec_sub(to, from, &d);
    return ratan2(d.vx, d.vz) & 0xFFF;
}

void valcan_wall_add(valcan_work *work, int flags)
{
    hzd_add_wall(map_from_bits(work->map)->hzd, &work->wall, flags);
}

void valcan_wall_remove(valcan_work *work)
{
    hzd_remove_wall(map_from_bits(work->map)->hzd, &work->wall);
}

// His wall where he is now: 1000 wide at z -1000 in his frame, from 500 up to 2000.
void valcan_wall_place(valcan_work *work)
{
    SVECTOR c[2];

    c[0].vx = -500;
    c[0].vy = 0;
    c[0].vz = -1000;
    c[1].vx = 500;
    c[1].vy = 0;
    c[1].vz = -1000;
    geom_place(&work->ctrl.pos, &work->ctrl.rot);
    geom_transform(c, c, 2);
    work->wall.y0 = 500;
    work->wall.h0 = 1500;
    work->wall.y1 = 500;
    work->wall.h1 = 1500;
    work->wall.x0 = c[0].vx;
    work->wall.x1 = c[1].vx;
    work->wall.z0 = c[0].vz;
    work->wall.z1 = c[1].vz;
    hzd_order_wall(&work->wall, &work->wall);
}

// The script's next numbers into out, while there are any.
void valcan_parse_ints(unsigned char *opt, int *out)
{
    unsigned char *p;

    while ((p = parse_next())) {
        *out = parse_int(p);
        out++;
    }
}

// The shadow's corners, under the model at his start, turned as he started.
void valcan_shadow(valcan_work *work)
{
    SVECTOR c[2];
    MATRIX m;

    m = prim_identity;
    RotMatrixYXZ_gte(&work->start_rot, &m);
    geom_set_matrix(&m);
    geom_transform(valcan_shadow_corners, c, 2);
    work->shadow_verts[0].vx = work->start_pos.vx + c[0].vx;
    work->shadow_verts[3].vx = work->start_pos.vx - c[0].vx;
    work->shadow_verts[0].vz = work->start_pos.vz + c[0].vz;
    work->shadow_verts[3].vz = work->start_pos.vz - c[0].vz;
    work->shadow_verts[1].vx = work->start_pos.vx + c[1].vx;
    work->shadow_verts[2].vx = work->start_pos.vx - c[1].vx;
    work->shadow_verts[1].vz = work->start_pos.vz + c[1].vz;
    work->shadow_verts[2].vz = work->start_pos.vz - c[1].vz;
    work->shadow_verts[0].vy = work->shadow_verts[1].vy = work->shadow_verts[2].vy = work->shadow_verts[3].vy =
        work->start_pos.vy - work->ctrl.height;
}

// A see-through packet of the texture.
void valcan_shadow_pack(POLY_FT4 *p, dg_texture *tex)
{
    int u;
    int v;
    int w;
    int h;

    setPolyFT4(p);
    setSemiTrans(p, 1);
    u = tex->u;
    w = tex->w;
    v = tex->v;
    h = tex->h;
    p->u0 = u;
    p->v0 = v;
    p->u1 = u + w;
    p->v1 = v;
    p->u2 = u;
    p->v2 = v + h;
    p->u3 = u + w;
    p->v3 = v + h;
    p->tpage = tex->tpage;
    p->clut = tex->clut;
}

void valcan_step(valcan_work *work);

void valcan_act(valcan_work *work)
{
    control *ctrl;

    if (var_link[11] <= 0) {
        GCL_ExecProc(work->proc_i, 0);
    }
    if (!(gv_frame_count & 3)) {
        smoke_drift(&work->obj.head.objs->parts[6].world);
    }
    if (work->kind != 2) {
        GM_CurrentMap = work->map;
        valcan_step(work);
        valcan_shadow(work);
        ctrl = &work->ctrl;
        if (work->state == 0) {
            GM_ActControl(ctrl);
            object_act(&work->obj.head);
            GM_MoveTarget(work->body, &ctrl->pos);
            GM_MoveTarget(work->push, &ctrl->pos);
            GM_PushTarget(work->push);
            if (D_800B7534.item == 6) {         // the thermal goggles
                work->obj.head.objs->flags |= 0x100;
            } else {
                work->obj.head.objs->flags &= ~0x100;
            }
            DG_GetLightMatrix2(&ctrl->pos, work->light);
        }
    }
    valcan_pos = work->ctrl.pos;
    if (work->state == 1) {
        work->state = 2;
    }
    if (work->state == 2) {
        work->state = 3;
        work->timer = 30;
        fadeio_new(0, 20);
    }
    if (work->state == 3) {
        if (work->timer-- < 0) {
            valcan_last_state = work->state;
            GV_DestroyActor(&work->head);
        }
    }
    valcan_wall_remove(work);
    valcan_wall_place(work);
    if (angle_dist(work->ctrl.rot.vy, valcan_direction(&work->ctrl.pos, &gamed_player_pos)) < 1024) {
        valcan_wall_add(work, 223);
    } else {
        valcan_wall_add(work, 219);
    }
}

void valcan_think_init(valcan_work *work);

// 's' 2 makes nothing; 'h' his life, 'p' and 'q' grid cells, 'n' and 'i' procedures.
int valcan_init(valcan_work *work, int name, int map)
{
    control *ctrl;
    unsigned char *opt;
    dg_prim *prim;
    dg_texture *tex;
    int args[16];
    int i;
    int j;

    work->map = map;
    GM_CurrentMap = map;
    opt = GCL_GetOption('s');
    if (opt) {
        work->kind = parse_int(opt);
    } else {
        work->kind = 1;
    }
    if (work->kind != 2) {
        ctrl = &work->ctrl;
        if (InitControl(ctrl, name, map) < 0) {
            return -1;
        }
        GM_ConfigControlAttribute(ctrl, 5);
        GM_ConfigControlHazard(ctrl, -1, -2, -1);
        GM_ConfigControlInterp(ctrl, 4);
        opt = GCL_GetOption('h');
        if (opt) {
            work->max_life = parse_int(opt);
            work->max_life = work->max_life / 8 * 8;
        } else {
            work->max_life = 1024;
        }
        for (i = 0; i < 4; i++) {
            for (j = 0; j < 4; j++) {
                work->cells[j][i].x = j * 7000 - 10500;
                work->cells[j][i].z = i * 6000 - 7500;
            }
        }
        opt = GCL_GetOption('p');
        if (opt) {
            valcan_parse_ints(opt, args);
        }
        work->cell_x = args[0];
        work->cell_z = args[1];
        work->ctrl.pos.vx = work->cells[work->cell_x][work->cell_z].x;
        work->ctrl.pos.vy = 0;
        work->ctrl.pos.vz = work->cells[work->cell_x][work->cell_z].z;
        opt = GCL_GetOption('q');
        if (opt) {
            valcan_parse_ints(opt, args);
        }
        work->q_x = args[0];
        work->q_z = args[1];
        work->start_pos = work->ctrl.pos;
        work->start_rot = work->ctrl.rot;
        opt = GCL_GetOption('n');
        if (opt) {
            work->proc_n = parse_int(opt);
        }
        opt = GCL_GetOption('i');
        if (opt) {
            work->proc_i = parse_int(opt);
        }
        GM_InitObject(&work->obj, name_code(valcan_model), 557, name_code(valcan_motion));
        GM_ConfigObjectJoint(&work->obj.head);
        GM_ConfigMotionControl(&work->obj.head, &work->m, name_code(valcan_motion), work->joints, 0, ctrl,
                               work->rots);
        GM_ConfigObjectLight(&work->obj.head, work->light);
        GM_InitObject(&work->barrel, name_code(valcan_barrel_model), 557, 0);
        GM_ConfigObjectLight(&work->barrel.head, work->light);
        GM_ConfigObjectJoint(&work->barrel.head);
        valcan_think_init(work);
        valcan_shadow(work);
        prim = prim_make(18, 1, 0, work->shadow_verts, 0);
        if (prim) {
            chanl_queue_prim(prim);
            prim->groups = GM_CurrentMap;
        }
        work->shadow = prim;
        if (!prim) {
            return -1;
        }
        prim->ot_offset = 500;
        tex = text_get(name_code(valcan_shadow_texture));
        if (!tex) {
            return -1;
        }
        valcan_shadow_pack((POLY_FT4 *)prim->packs[0], tex);
        valcan_shadow_pack((POLY_FT4 *)prim->packs[1], tex);
        setRGB0((POLY_FT4 *)prim->packs[0], 150, 150, 150);
        setRGB0((POLY_FT4 *)prim->packs[1], 150, 150, 150);
        work->player_pos = gamed_player_pos;
        fadeio_new(1, 20);
    }
    valcan_wall_add(work, 223);
    return 0;
}

void valcan_die(valcan_work *work)
{
    dg_prim *prim;

    control_free(&work->ctrl);
    GM_FreeObject(&work->obj.head);
    GM_FreeObject(&work->barrel.head);
    prim = work->shadow;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
    GM_FreeTarget(work->body);
    GM_FreeTarget(work->push);
    GCL_ExecProc(work->proc_n, 0);
    valcan_wall_remove(work);
}

int valcan_init_targets(valcan_work *work)
{
    target *t;

    t = target_alloc();
    work->body = t;
    if (!t) {
        return -1;
    }
    target_set(t, 21, 2, &valcan_size);
    target_set_weapon(t, 1, -1, work->max_life, 255, &zero_vector);
    work->life = work->max_life;
    t = target_alloc();
    work->push = t;
    if (!t) {
        return -1;
    }
    target_set(t, 8, 0, &valcan_push_size);
    t->hit_flags = 1;
    return 0;
}

int valcan_init_checked(valcan_work *work, int name, int map)
{
    valcan_last_state = 0;
    if (valcan_init(work, name, map) < 0) {
        return -1;
    }
    return 0;
}

void *valcan_new(int name, int map)
{
    valcan_work *work;

    work = actor_new(4, sizeof(valcan_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)valcan_act, (actor_routine)valcan_die, valcan_file);
        if (valcan_init_checked(work, name, map) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        if (valcan_init_targets(work) < 0) {
            return 0;
        }
    }
    return work;
}

// The bar, 1024 long, its life a 1024th of his maximum each; never under 8.
void valcan_bar_draw(valcan_work *work)
{
    int life;
    int shown;

    life = work->life * 1024 / work->max_life / 8 * 8;
    if (life < 0) {
        work->body->life = 0;
        life = 0;
        work->life = 0;
    }
    shown = work->shown;
    if (shown < life) {
        shown = life;
    }
    if (life < shown) {
        work->shown -= 8;
    }
    if (shown < 8 || life < 8) {
        shown = 8;
        life = 8;
    }
    menu_bar_below(28, shown, life, 1024, &work->bar);
}

void valcan_bar_init(valcan_work *work)
{
    work->shown = work->life * 1024 / work->max_life / 8 * 8;
    valcan_name = valcan_name_text;
    work->bar.name = valcan_name.s;
    work->bar.left[0] = 16;
    work->bar.left[1] = 111;
    work->bar.left[2] = 159;
    work->bar.right[0] = 31;
    work->bar.right[1] = 223;
    work->bar.right[2] = 127;
}

// His height and girth follow the model; he falls 16 faster a frame until on a floor.
void valcan_fall(valcan_work *work)
{
    control *ctrl;

    ctrl = &work->ctrl;
    ctrl->height = work->obj.head.height;
    ctrl->radius = approach_half(ctrl->radius, 450);
    if (work->fall < 0 && ctrl->level_hit) {
        work->fall = 0;
    }
    work->fall -= 16;
    ctrl->step.vy = work->fall;
}

void valcan_think_init(valcan_work *work)
{
    valthnk_init(work);
}

// The think code's step, the bar (from the second frame), the fall and the barrel: spun up over 16 frames from
// state 1 (sound 180), firing in state 3 (sound 179 every 4 vertical blanks), otherwise slowing by 6 a frame.
void valcan_step(valcan_work *work)
{
    SVECTOR v;                          // set, never read

    valthnk_think(work);
    switch (work->bar_state) {
    case 0:
        work->bar_state = 1;
        break;
    case 1:
        work->bar_state = 2;
        valcan_bar_init(work);
    case 2:
        valcan_bar_draw(work);
        break;
    }
    valcan_fall(work);
    v.vx = 0;
    v.vy = -730;
    v.vz = -150;
    work->barrel.head.objs->follow = &work->obj.head.objs->parts[4].world;
    object_act(&work->barrel.head);
    if (D_800B7534.item == 6) {
        work->barrel.head.objs->flags |= 0x100;
    } else {
        work->barrel.head.objs->flags &= ~0x100;
    }
    DG_GetLightMatrix2(&work->ctrl.pos, work->light);
    switch (work->spin_state) {
    case 1:
        work->spin = 0;
        work->spin_state = 2;
        work->count = 0;
        sound_play_kind(&work->sound_pos, 180, 1);
    case 2:
        work->count++;
        work->spin += 20;
        if (work->count >= 16) {
            work->spin_state = 3;
            work->count = 0;
        }
        break;
    case 3:
        if (mts_get_vbl_count() - work->vbl >= 4) {
            work->vbl = mts_get_vbl_count();
            sound_play_kind(&work->sound_pos, 179, 1);
        }
        break;
    default:
        work->spin -= 6;
        if (work->spin < 0) {
            work->spin = 0;
        } else if (mts_get_vbl_count() - work->vbl > work->count + 4) {
            work->count += 6;
            work->vbl = mts_get_vbl_count();
        }
        break;
    }
    work->barrel.rots[1].vy += work->spin;
}

void valcan_radar(valcan_work *work)
{
    work->ctrl.radar[3] = 0;
    work->ctrl.radar[0] = work->ctrl.rot.vy + work->adjust[6].vy;
    work->ctrl.radar[1] = work->radar_range;
    work->ctrl.radar[2] = work->radar_width;
}

// From part 4 of his model to the player, or to his aim; to 16.
int valcan_distance(valcan_work *work, int to_player)
{
    SVECTOR a;
    SVECTOR b;
    int dx;
    int dy;
    int dz;

    a.vx = work->obj.head.objs->parts[4].world.t[0];
    a.vy = work->obj.head.objs->parts[4].world.t[1];
    a.vz = work->obj.head.objs->parts[4].world.t[2];
    if (to_player) {
        b = gamed_player_pos;
    } else {
        b = work->aim;
    }
    dx = (a.vx - b.vx) >> 4;
    dy = (a.vy - b.vy) >> 4;
    dz = (a.vz - b.vz) >> 4;
    return SquareRoot0(dx * dx + dy * dy + dz * dz) << 4;
}
