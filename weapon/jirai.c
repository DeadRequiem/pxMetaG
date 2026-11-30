// A placed Claymore mine (0x8006CB0C-0x8006DBC8): set down by the player or placed by the stage's script; hidden
// after a while, it fires when something walks into it, and the player can take it back lying down. Up to 8.

#include "sdk.h"
#include "actor.h"
#include "control.h"
#include "object.h"
#include "dg.h"
#include "chanl.h"
#include "gte.h"
#include "geom.h"
#include "light.h"
#include "trapcmd.h"
#include "gamed.h"
#include "gcl.h"
#include "menuman.h"
#include "sound.h"
#include "target.h"
#include "util.h"
#include "claymore.h"
#include "jirai.h"
#include "clutfx.h"
#include "error.h"

int jirai_firing = 0;                   // 1 while one fires; another set off meanwhile goes without firing
int jirai_set_off = 0;
int jirai_count = 0;
SVECTOR jirai_off = {-625, -250, 750, 0};
SVECTOR jirai_off_placed = {-500, -250, 750, 0};
SVECTOR jirai_size_placed = {500, 200, 500, 0};
SVECTOR jirai_size = {300, 200, 300, 0};

extern int GM_GameStatus;               // gamed.c's
extern int map_shown;
extern SVECTOR gamed_player_pos;
extern SVECTOR zero_vector;

int snake_name_take(void);
void snake_name_free(int i);

// m turned to the slope of the floor record on (its top bit cleared), or m itself when there is none.
MATRIX *jirai_surface_matrix(MATRIX *out, MATRIX *m, int on)
{
    MATRIX turn;
    MATRIX r;
    hzd_floor *f;
    int x, z, y;

    if (!on) {
        *out = *m;
    } else {
        f = (hzd_floor *)(on | 0x80000000);
        x = f->v[0].n * 16;
        z = f->v[1].n * 16;
        y = f->v[2].n * 16;
        if (y < 0) {
            x = -x;
            y = -y;
            z = -z;
        }
        turn.m[0][0] = y;
        turn.m[1][0] = -x;
        turn.m[2][0] = 0;
        turn.m[0][1] = x;
        turn.m[1][1] = y;
        turn.m[2][1] = z;
        turn.m[0][2] = 0;
        turn.m[1][2] = -z;
        turn.m[2][2] = y;
        r = *m;
        MulMatrix2(&turn, &r);
        *out = r;
    }
    return out;
}

// Whether the player lies within 800 of it, not yet fired.
int jirai_player_near(jirai_work *work)
{
    SVECTOR d;

    if ((gamed_flags & 0x40) && work->fired != 1) {
        vec_sub(&work->ctrl.pos, &gamed_player_pos, &d);
        return vec_length(&d) < 800;
    }
    return 0;
}

// Its name over it while it is taken back (full 0; at frame 1 one more in var_link[22], sound 22, or with
// var_link[32], the most held, reached sound 11 and red), or 'FULL' in red (full 1).
void jirai_pickup(jirai_work *work, int full)
{
    MATRIX *view;
    DVECTOR sxy;
    char *s;
    int se;

    view = &chanl_channels[1].view;
    gte_SetRotMatrix(view);
    gte_SetTransMatrix(view);
    gte_ldv0(&work->ctrl.pos);
    gte_rtps();
    gte_stsxy(&sxy);
    if (work->frames < 16 && !full) {
        sxy.vy -= work->frames;
    } else {
        sxy.vy -= 16;
    }
    if (!full) {
        if (work->frames == 1) {
            if (var_link[22] >= var_link[32]) {
                se = 11;
                work->full = 1;
            } else {
                se = 22;
                work->ctrl.attribute = 0;
                if (var_link[22] < 0) {
                    var_link[22] = 0;
                }
                var_link[22]++;
                work->taken = 1;
                work->full = 0;
            }
            sound_play_kind(&work->ctrl.pos, se, 1);
        }
        if (work->full) {
            menu_text_color(255, 48, 48);
        } else {
            menu_text_color(200, 200, 200);
        }
        s = "CLAYMORE";
    } else {
        s = "FULL";
        menu_text_color(255, 48, 48);
    }
    if (work->ctrl.map->bits & map_shown) {
        menu_text_at(sxy.vx + 160, sxy.vy + 104, 18);
        menu_printf(s);
        menu_text_color(1, 1, 1);
        menu_text_at(sxy.vx + 161, sxy.vy + 105, 18);
        menu_printf(s);
        menu_text_reset();
    }
}

// Taken back (state 2): its name for 45 frames, hidden at 16 and ended at 45, or 'FULL' (state 3) while the player
// stays near. Set: shown for 16 frames, blinking to 64, then hidden (shown while GM_GameStatus has 8); on the radar
// with the mine detector (item 19) in hand. Reached by a weapon (class 8) or jirai_set_off, it fires: a weapon hit
// at its target, then claymore.c's shots, 8 frames; it ends instead while another fires, and the player pushing it
// lying down or untouchable does not set it off.
void jirai_act(jirai_work *work)
{
    control *ctrl;
    target *t;
    target shot;
    int n;
    void *r;

    if (GM_GameStatus < 0) {
        GV_DestroyActor(&work->head);
        return;
    }
    ctrl = &work->ctrl;
    DG_GetLightMatrix2(&ctrl->pos, work->light);
    if (work->state == 2) {
        if (++work->frames < 45) {
            jirai_pickup(work, 0);
            if (work->taken && work->frames == 16) {
                work->obj.objs->flags |= 0x80;
            }
        } else if (work->taken) {
            trap_check_list_any(work->ctrl.map->hzd, &work->ctrl.event);
            GV_DestroyActor(&work->head);
        } else {
            work->frames = 0;
            work->state = 3;
        }
    } else if (work->state == 3) {
        if (++work->frames < 45 || jirai_player_near(work)) {
            jirai_pickup(work, 1);
        } else {
            work->state = 0;
            work->frames = 0;
        }
    }
    if (work->state >= 2) {
        work->target->damaged &= ~8;
        return;
    }
    t = work->target;
    GM_ActControl(ctrl);
    GM_CurrentMap = work->map;
    object_act(&work->obj);
    n = work->frames;
    if (n < 16) {
        work->frames = n + 1;
    }
    if (n >= 16 && n < 64) {
        if (n & 1) {
            work->obj.objs->flags |= 0x80;
        } else {
            work->obj.objs->flags &= ~0x80;
        }
        if (++work->frames == 64) {
            work->obj.objs->flags |= 0x80;
        }
    }
    if (GM_GameStatus & 8) {
        work->obj.objs->flags &= ~0x80;
    } else if (work->frames == 64) {
        work->obj.objs->flags |= 0x80;
    }
    if (D_800B7534.item == 19) {
        GM_ConfigControlAttribute(ctrl, 8237);
    } else {
        GM_ConfigControlAttribute(ctrl, 0);
    }
    if ((GM_GameStatus & 0xD0000000) || (gamed_flags & 0x20000000)) {
        t->class &= ~8;
        t->damaged &= ~8;
    } else {
        t->class |= 8;
    }
    if (((t->damaged & 8) || jirai_set_off) && !work->fired) {
        if (jirai_firing == 1) {
            work->state = 1;
            GV_DestroyActor(&work->head);
            return;
        }
        if ((t->pushed_by & 1) && (gamed_flags & 0x800040)) {
            t->damaged &= ~8;
            jirai_set_off = 0;
            return;
        }
        if (jirai_set_off) {
            work->rot.vy += 2048;
        }
        jirai_firing = 1;
        work->fired = 1;
        work->obj.objs->flags &= ~0x80;
        clutfx_flash_on();
        target_set(&shot, 4, 2, &t->size);
        target_set_weapon(&shot, 1, 2, 128, 0, &zero_vector);
        GM_MoveTarget(&shot, &t->center);
        target_damage(&shot);
        trap_check_list_any(work->ctrl.map->hzd, &work->ctrl.event);
    }
    if (work->fired == 1) {
        if (work->shots == 7) {
            clutfx_flash_off();
        }
        r = claymore_new(&work->ctrl.pos, &work->rot, 2, work->shots);
        if (!r) {
            work->shots = 0;
            work->fired = 0;
        } else {
            work->shots--;
        }
        if (work->shots <= 0 || !r) {
            work->state = 1;
            GV_DestroyActor(&work->head);
            return;
        }
    }
    if (jirai_player_near(work)) {
        work->state = 2;
        work->obj.objs->flags &= ~0x80;
        work->frames = 0;
    }
}

void jirai_die(jirai_work *work)
{
    script_args args;
    int values[1];

    clutfx_flash_off();
    control_free(&work->ctrl);
    snake_name_free(work->ctrl.name);
    GM_FreeObject(&work->obj);
    GM_FreeTarget(work->target);
    if (work->slot >= 0) {
        jirai_list[work->slot].work = 0;
        jirai_count--;
    }
    if (work->proc >= 0) {
        args.argc = 1;
        args.argv = values;
        values[0] = work->state;
        GCL_ExecProc(work->proc, &args);
    }
    jirai_set_off = 0;
    jirai_firing = 0;
}

// Its target, the size given ('t' option) or by who placed it, at an offset in m; 8 shots.
int jirai_init_target(jirai_work *work, MATRIX *m, int placed)
{
    target *t;
    SVECTOR v;
    SVECTOR *off;

    t = target_alloc();
    work->target = t;
    if (!t) {
        return -1;
    }
    if (placed) {
        v = jirai_size_placed;
    } else {
        v = jirai_size;
    }
    off = &jirai_off;
    if (placed) {
        off = &jirai_off_placed;
    }
    if (GCL_GetOption('t')) {
        parse_vector(parse_next(), (short *)&v);
    }
    target_set(t, 9, 0, &v);
    t->hit_flags |= 2;
    geom_set_matrix(m);
    geom_transform(off, &v, 1);
    GM_MoveTarget(t, &v);
    work->shots = 8;
    work->fired = 0;
    return 0;
}

// The first free place of jirai_list's 8, or -1.
int jirai_free_slot(void)
{
    int i;

    for (i = 0; i < 8; i++) {
        if (!jirai_list[i].work) {
            return i;
        }
    }
    return -1;
}

// Set down by the player: at m, turned to what it is on; firing the way the matrix faces; shown on the radar the
// way the player faces.
int jirai_init(jirai_work *work, MATRIX *m, int on)
{
    MATRIX world;
    control *ctrl;
    gm_object *obj;
    jirai_entry *e;
    int slot;

    work->proc = -1;
    work->slot = -1;
    work->map = GM_CurrentMap = map_shown;
    ctrl = &work->ctrl;
    if (InitControl(ctrl, snake_name_take(), 0) < 0) {
        return -1;
    }
    GM_ConfigControlHazard(ctrl, 0, 0, 0);
    jirai_surface_matrix(&world, m, on);
    GM_ConfigControlMatrix(ctrl, m);
    work->rot.vy = ratan2(-world.m[0][0], -world.m[2][0]) & 0xFFF;
    work->rot.vx = ratan2(world.m[1][0], 4096) & 0xFFF;
    work->rot.vz = 0;
    GM_ConfigControlAttribute(ctrl, 0);
    obj = &work->obj;
    object_init(obj, name_code("claymore"), 877, 0);
    if (!work->obj.objs) {
        return -1;
    }
    geom_place(&ctrl->pos, &work->ctrl.rot);
    geom_read_matrix(&work->obj.objs->world);
    GM_ConfigObjectLight(obj, work->light);
    work->frames = 0;
    work->proc = -1;
    work->state = 0;
    work->taken = 0;
    if (jirai_init_target(work, m, 0) < 0) {
        return -1;
    }
    slot = jirai_free_slot();
    work->slot = slot;
    if (slot < 0) {
        return -1;
    }
    e = &jirai_list[slot];
    e->work = work;
    e->ctrl = ctrl;
    e->on = on;
    work->ctrl.radar[1] = 2000;
    work->ctrl.radar[2] = 1024;
    jirai_count++;
    if (!gamed_player_control) {
        assertion_failed("jirai.c", 545);
    }
    work->ctrl.radar[0] = gamed_player_control->rot.vy;
    return 0;
}

// Level 5; none while 8 are set. Made by mine_act, given the player's surface record.
void *jirai_new(MATRIX *m, int on)
{
    jirai_work *work;

    if (jirai_count == 8) {
        return 0;
    }
    work = actor_new(5, sizeof(jirai_work));
    if (work) {
        work->f104 = gamed_player_control->rot;
        actor_set_routines(&work->head, (actor_routine)jirai_act, (actor_routine)jirai_die, "jirai.c");
        if (jirai_init(work, m, on) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}

// Placed by the script: options p and d its place and turn, 'e' the proc run at its end; hidden from the start
// and not listed.
int jirai_init_placed(jirai_work *work, int name, int where)
{
    MATRIX m;
    control *ctrl;
    gm_object *obj;
    unsigned char *pos;
    unsigned char *dir;

    work->map = where;
    ctrl = &work->ctrl;
    if (InitControl(ctrl, name_code("claymore"), where) < 0) {
        return -1;
    }
    pos = GCL_GetOption('p');
    dir = GCL_GetOption('d');
    GM_ConfigControlString(ctrl, pos, dir);
    GM_ConfigControlHazard(ctrl, 0, -2, -2);
    GM_ConfigControlAttribute(ctrl, 0);
    work->rot = ctrl->rot;
    obj = &work->obj;
    object_init(obj, name_code("claymore"), 877, 0);
    GM_ConfigObjectLight(obj, work->light);
    work->f104 = ctrl->rot;
    ctrl->rot.vx = ctrl->turn.vx = -1024;
    ctrl->rot.vy = ctrl->turn.vy += 1024;
    ctrl->pos.vy += 500;
    geom_place(&ctrl->pos, &ctrl->rot);
    ReadRotMatrix(&m);
    if (jirai_init_target(work, &m, 1) < 0) {
        return -1;
    }
    ctrl->pos.vy -= 500;
    work->obj.objs->flags |= 0x80;
    work->frames = 64;
    if (GCL_GetOption('e')) {
        work->proc = parse_int(parse_next());
    } else {
        work->proc = -1;
    }
    work->slot = -1;
    work->state = 0;
    work->taken = 0;
    ctrl->radar[1] = 2000;
    ctrl->radar[2] = 1024;
    ctrl->radar[0] = ctrl->rot.vy - 1024;
    return 0;
}

// Level 6; entry 0x3C0C of ten stages' chara tables.
void *jirai_new_placed(int name, int where)
{
    jirai_work *work;

    work = actor_new(6, sizeof(jirai_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)jirai_act, (actor_routine)jirai_die, "jirai.c");
        if (jirai_init_placed(work, name, where) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}
