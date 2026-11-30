// Elevator: a car (model 'm', or plain 'n') with its own collision ('h'), moving between 's' and 'e' on the
// messages "rise" and "descend"; it carries what rides it, and a second model ('f') sinks while it stands at an end.
#include "sdk.h"
#include "actor.h"
#include "mem.h"
#include "dg.h"
#include "object.h"
#include "hzd.h"
#include "control.h"
#include "map.h"
#include "geom.h"
#include "approach.h"
#include "sound.h"
#include "gcl.h"
#include "util.h"
#include "cache.h"
#include "floor.h"
#include "light.h"
#include "message.h"
#include "vibrate.h"
#include "bakudan.h"
#include "jirai.h"
#include "stageutil.h"
#include "stageobj.h"

typedef struct {
    actor head;
    int map;
    int name;
    control control;
    gm_object_full obj;
    gm_object_full gate;                // 'f'
    MATRIX light[2];
    hzd_header *hzm;                    // 'h'
    hzd_header *hzms[4];                // 'z', read into 2, 3, 0, 1
    hzd_area *area;
    hzd_area *areas[4];                 // walls while not at the top, at the top, not at the bottom, at the bottom
    hzd_handler *hzd;
    int n_floors;                       // no more than 8
    int n_walls;                        // no more than 16
    hzd_floor floors[8];                // the area's, moved with the car
    hzd_rec walls[16];
    SVECTOR start;                      // 's'
    SVECTOR travel;                     // 'e' less 's'
    SVECTOR pos;
    SVECTOR offset;                     // from the start
    int steps;                          // 'c' (300): frames from end to end
    int at;                             // steps from the start
    int last_at;
    int flags;                          // 1 plain, 2 'h', 4 carrying, 8 'f', 0x10 'z', 0x20 at pos ('a' 0: at offset)
    int shaded;
    int rider;                          // the name of the control it carries ('w', or the message's argument)
    int hold;                           // frames from arriving to standing
    int wait;                           // frames from the message to moving
    int hold_time;
    int wait_time;
    int gate_open;
    int gate_y;                         // the second model's height: 0, -1500 standing; hidden below -1000
    int sound_mask;                     // 'x': which sounds play (0 none): 9 tick, 0x12 arrive, 0x24 start
    short tick_period;                  // 'X' (8)
    short sound_tick;                   // 'X' (184)
    short sound_stop;                   // 'X' (185)
    short sound_start;                  // 'X' (186)
    int sound_far;                      // 'X' (2000)
    int state;                          // 0 at the start, 1 rising, 2 at the end, 3 descending
    int tick;
    int unknown_5C8;                    // 'o'; not read
    int unknown_5CC;                    // 'u'; not read
    int proc;                           // 'p'
} elevator_work;

extern int gamed_alert_phase;           // gamed.c's
extern control *tenage_ctrls[16];       // tenage.c's
extern int tenage_count;
extern SVECTOR zero_vector;
// In each stage's data:
extern unsigned short elevator_messages[4];     // "rise", "descend" in Japanese, then each with a rider (words
                                                // not found)
// Vibrations while the player rides, motors 1 and 2:
extern unsigned char elevator_start_motor1[];
extern unsigned char elevator_start_motor2[];
extern unsigned char elevator_stop_motor1[];
extern unsigned char elevator_stop_motor2[];
extern char elevator_file[];            // "elevator.c"
// This file's own, at its end:
void elevator_object(gm_object_full *obj, int model, int flags);   // a plain object, no motion
void elevator_move_box(short *in, SVECTOR *v, short *out);
void elevator_proc_run_arg(int proc, int arg);

void elevator_move(elevator_work *work, SVECTOR *off);
void elevator_add_walls(elevator_work *work);
void elevator_add_floors(elevator_work *work);
void elevator_remove_walls(elevator_work *work);
void elevator_remove_floors(elevator_work *work);
void elevator_add_area_walls(elevator_work *work, hzd_area *area);
void elevator_remove_area_walls(elevator_work *work, hzd_area *area);
int elevator_is_own(elevator_work *work, int rec);

void elevator_act(elevator_work *work)
{
    SVECTOR step;
    SVECTOR off;
    SVECTOR v;                          // also floor_hit_heights' buffer
    message *msgs;
    control **c;
    bakudan_entry *b;
    jirai_entry *j;
    control **t;
    hzd_floor *floor;
    SVECTOR *place;
    int msg;
    int arg;
    int sounds;
    int still;
    int at;
    int nc;
    int i;
    int nt;
    int nf;
    int nm;

    still = 0;
    sounds = 0;
    GM_CurrentMap = work->map;
    msg = message_which(work->name, 4, elevator_messages);
    arg = message_found_arg();
    if (gamed_alert_phase) {
        msg = -1;
    }
    switch (work->state) {
    case 0:
        if (msg == 0 || msg == 2) {
            work->state = 1;
            elevator_proc_run_arg(work->proc, 0x361E);
            elevator_remove_area_walls(work, work->areas[3]);
            elevator_add_area_walls(work, work->areas[2]);
            elevator_add_walls(work);
            if (msg == 2) {
                work->rider = arg;
                work->flags |= 4;
            }
            work->gate_open = 0;
            work->hold = work->hold_time;
            work->wait = work->wait_time;
        }
        break;
    case 1:
        if (work->wait > 0) {
            if (--work->wait == 0) {
                sounds = 4;
            }
        } else if (work->at < work->steps) {
            work->at++;
            if (++work->tick >= work->tick_period) {
                work->tick = 0;
            }
            if (work->tick == 0) {
                sounds = 8;
            }
            if (work->at == work->steps) {
                sounds |= 0x10;
            }
        } else if (--work->hold <= 0) {
            work->state = 2;
            work->flags &= ~4;
            elevator_proc_run_arg(work->proc, 0xADBF);
            elevator_remove_area_walls(work, work->areas[0]);
            elevator_add_area_walls(work, work->areas[1]);
            elevator_remove_walls(work);
            work->gate_open = 1;
        }
        break;
    case 2:
        if (msg == 1 || msg == 3) {
            work->state = 3;
            elevator_proc_run_arg(work->proc, 0xF624);
            elevator_remove_area_walls(work, work->areas[1]);
            elevator_add_area_walls(work, work->areas[0]);
            elevator_add_walls(work);
            if (msg == 3) {
                work->rider = arg;
                work->flags |= 4;
            }
            work->gate_open = 0;
            work->hold = work->hold_time;
            work->wait = work->wait_time;
        }
        break;
    case 3:
        if (work->wait > 0) {
            if (--work->wait == 0) {
                sounds = 0x20;
            }
        } else if (work->at > 0) {
            work->at--;
            if (++work->tick >= work->tick_period) {
                work->tick = 0;
            }
            if (work->tick == 0) {
                sounds = 1;
            }
            if (work->at == 0) {
                sounds |= 2;
            }
        } else if (--work->hold <= 0) {
            work->state = 0;
            work->flags &= ~4;
            elevator_proc_run_arg(work->proc, 0xEDB8);
            elevator_remove_area_walls(work, work->areas[2]);
            elevator_add_area_walls(work, work->areas[3]);
            elevator_remove_walls(work);
            work->gate_open = 1;
        }
        break;
    }
    if (work->gate_open) {
        work->gate_y = approach_quarter(work->gate_y, -1500);
    } else {
        work->gate_y = approach_quarter(work->gate_y, 0);
    }
    if (work->at == work->last_at && work->hold <= 0) {
        still = 1;
    }
    work->last_at = work->at;
    if (!still) {
        at = work->at;
        off.vx = work->travel.vx * at / work->steps;
        off.vy = work->travel.vy * at / work->steps;
        off.vz = work->travel.vz * at / work->steps;
        vec_add(&work->start, &off, &work->pos);
        vec_sub(&off, &work->offset, &step);
        work->offset = off;
        if (work->flags & 4) {
            for (nc = control_count, c = control_list; nc > 0; nc--, c++) {
                if ((*c)->name == work->rider) {
                    vec_add(&(*c)->pos, &step, &(*c)->pos);
                    break;
                }
            }
        }
        if (bakudan_count) {
            for (i = 16, b = bakudan_list; i > 0; i--, b++) {
                // a C4 set down keeps the wall's record
                if (b->work && elevator_is_own(work, (int)b->on)) {
                    vec_add(&b->ctrl->pos, &step, &b->ctrl->pos);
                }
            }
        }
        if (jirai_count) {
            for (i = 8, j = jirai_list; i > 0; i--, j++) {
                if (j->work && elevator_is_own(work, j->on)) {
                    vec_add(&j->ctrl->pos, &step, &j->ctrl->pos);
                }
            }
        }
        if (tenage_count) {
            for (t = tenage_ctrls, nt = 16; nt > 0; nt--, t++) {
                if (*t) {
                    for (nf = work->n_floors, floor = work->floors; nf > 0; nf--, floor++) {
                        if (floor_find_one(floor, &(*t)->pos) & 1) {
                            floor_hit_heights((int *)&v);
                            if ((*t)->pos.vy - *(int *)&v < 200) {
                                vec_add(&(*t)->pos, &step, &(*t)->pos);
                            }
                            break;
                        }
                    }
                }
            }
        }
    }
    place = (work->flags & 0x20) ? &work->pos : &work->offset;
    if (work->flags & 1) {
        if (!work->shaded) {
            stageobj_shade(work->obj.head.objs, map_from_bits(GM_CurrentMap)->lights);
            work->shaded = 1;
        }
    } else if (!still) {
        light_get_matrix(&work->pos, work->light);
    }
    if (!still) {
        elevator_move(work, place);
        geom_place(place, &zero_vector);
        object_act(&work->obj.head);
    }
    sounds &= work->sound_mask;
    if (sounds & 9) {
        sound_play_less(place, work->sound_tick, work->sound_far);
    }
    if (sounds & 0x12) {
        sound_play_less(place, work->sound_stop, work->sound_far);
    }
    if (sounds & 0x24) {
        sound_play_less(place, work->sound_start, work->sound_far);
    }
    if ((work->flags & 0xC) == 0xC && work->rider == 8650) {        // the player (0x21CA)
        if (sounds & 0x24) {
            vibrate_new_pattern(elevator_start_motor1, 1);
            vibrate_new_pattern(elevator_start_motor2, 2);
        }
        if (sounds & 0x12) {
            vibrate_new_pattern(elevator_stop_motor1, 1);
            vibrate_new_pattern(elevator_stop_motor2, 2);
        }
    }
    if (work->flags & 8) {
        if (work->gate_y < -1000) {
            work->gate.head.objs->flags |= 0x80;
        } else {
            work->gate.head.objs->flags &= ~0x80;
        }
        v.vx = place->vx;
        v.vz = place->vz;
        v.vy = place->vy + work->gate_y;
        geom_place(&v, &zero_vector);
        object_act(&work->gate.head);
    }
    work->control.pos = work->pos;
    for (nm = message_receive(work->name, &msgs); nm > 0; nm--, msgs++) {
        if (msgs->data[0] == 13150) {                           // a part, its ordering offset (word not found)
            work->obj.head.objs->parts[msgs->data[1]].ot_offset = msgs->data[2];
        }
    }
}

void elevator_die(elevator_work *work)
{
    elevator_remove_floors(work);
    elevator_remove_walls(work);
    control_free(&work->control);
    if (work->flags & 1) {
        stageobj_free(work->obj.head.objs);
        if (work->flags & 8) {
            stageobj_free(work->gate.head.objs);
        }
    } else {
        GM_FreeObject(&work->obj.head);
        if (work->flags & 8) {
            GM_FreeObject(&work->gate.head);
        }
    }
    elevator_remove_area_walls(work, work->areas[0]);
    elevator_remove_area_walls(work, work->areas[1]);
    elevator_remove_area_walls(work, work->areas[2]);
    elevator_remove_area_walls(work, work->areas[3]);
}

int elevator_init(elevator_work *work, int name, int where)
{
    control *ctrl;
    gm_object_full *obj;
    gm_object_full *gate;
    int model;
    int gate_model;
    int file;
    int at;

    work->map = where;
    GM_CurrentMap = where;
    work->name = name;
    work->flags = 0;
    work->hzd = map_from_bits(work->map)->hzd;
    ctrl = &work->control;
    if (InitControl(ctrl, name, where) < 0) {
fail:
        return -1;
    }
    GM_ConfigControlHazard(ctrl, -1, -2, -1);
    gate_model = option_short0('f');
    model = option_short0('m');
    obj = &work->obj;
    gate = &work->gate;
    if (model) {
        GM_InitObject(obj, model, 93, 0);
        GM_ConfigObjectLight(&obj->head, work->light);
        if (gate_model) {
            GM_InitObject(gate, gate_model, 93, 0);
            GM_ConfigObjectLight(&gate->head, work->light);
            work->flags |= 8;
        }
    } else {
        model = option_short0('n');
        if (!model) {
            goto fail;
        }
        elevator_object(obj, model, 87);
        if (gate_model) {
            elevator_object(gate, gate_model, 87);
            work->flags |= 8;
        }
        work->flags |= 1;
    }
    option_vector0('s', &work->start);
    option_vector0('e', &work->travel);
    vec_sub(&work->travel, &work->start, &work->travel);
    work->steps = option_int('c', 300);
    work->unknown_5C8 = option_short0('o');
    work->unknown_5CC = option_short0('u');
    work->proc = option_int0('p');
    work->sound_mask = option_int0('x');
    work->sound_tick = 184;
    work->sound_stop = 185;
    work->sound_start = 186;
    work->tick_period = 8;
    work->sound_far = 2000;
    if (GCL_GetOption('X')) {
        work->sound_tick = parse_int(parse_next());
        work->sound_stop = parse_int(parse_next());
        work->sound_start = parse_int(parse_next());
        work->tick_period = parse_int(parse_next());
        work->sound_far = parse_int(parse_next());
    }
    file = option_short0('h');
    if (file) {
        work->hzm = GV_GetCache(cache_id(file, 'h'));
        work->area = work->hzm->areas;
        work->n_floors = work->area->n_floors;
        if (work->n_floors > 8) {
            work->n_floors = 8;
        }
        work->n_walls = work->area->n_walls;
        if (work->n_walls > 16) {
            work->n_walls = 16;
        }
        work->flags |= 2;
    }
    if (GCL_GetOption('z')) {
        work->flags |= 0x10;
        work->hzms[2] = GV_GetCache(cache_id(parse_int(parse_next()), 'h'));
        work->hzms[3] = GV_GetCache(cache_id(parse_int(parse_next()), 'h'));
        work->hzms[0] = GV_GetCache(cache_id(parse_int(parse_next()), 'h'));
        work->hzms[1] = GV_GetCache(cache_id(parse_int(parse_next()), 'h'));
        work->areas[2] = work->hzms[2]->areas;
        work->areas[3] = work->hzms[3]->areas;
        work->areas[0] = work->hzms[0]->areas;
        work->areas[1] = work->hzms[1]->areas;
        elevator_add_area_walls(work, work->areas[2]);
        elevator_add_area_walls(work, work->areas[0]);
    }
    elevator_move(work, &zero_vector);
    elevator_add_floors(work);
    elevator_add_walls(work);
    work->at = 0;
    work->state = 3;
    work->shaded = 0;
    work->flags |= 0x20;
    if (GCL_GetOption('i')) {
        at = parse_int(parse_next());
        if (at >= 0) {
            work->state = 1;
        } else {
            at = -at;
        }
        work->at = at;
    }
    if (GCL_GetOption('w')) {
        work->rider = parse_int(parse_next());
        work->flags |= 4;
    }
    if (GCL_GetOption('a')) {
        if (!parse_int(parse_next())) {
            work->flags &= ~0x20;
        }
    }
    work->offset.vx = work->travel.vx * work->at / work->steps;
    work->offset.vy = work->travel.vy * work->at / work->steps;
    work->offset.vz = work->travel.vz * work->at / work->steps;
    if (work->flags & 8) {
        work->hold_time = 24;
        work->wait_time = 40;
    } else {
        work->hold_time = 1;
        work->wait_time = 1;
    }
    work->wait = 0;
    work->hold = work->hold_time;
    if (work->state == 3) {
        if (work->at == 0) {
            work->gate_y = -1500;
            work->hold = 0;
            work->gate_open = 1;
        } else {
            work->gate_y = 0;
            work->gate_open = 0;
        }
    }
    if (work->state == 1) {
        if (work->at == work->steps) {
            work->hold = 0;
            work->gate_y = -1500;
            work->gate_open = 1;
        } else {
            work->gate_y = 0;
            work->gate_open = 0;
        }
    }
    work->last_at = 0x8000;
    ctrl->pos = work->pos;
    return 0;
}

void *elevator_new(int name, int where)
{
    elevator_work *work;

    work = actor_new(5, sizeof(elevator_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)elevator_act, (actor_routine)elevator_die, elevator_file);
        if (elevator_init(work, name, where) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}

void elevator_move(elevator_work *work, SVECTOR *off)
{
    hzd_area *area;
    hzd_floor *src;
    hzd_floor *floor;
    hzd_rec *from;
    hzd_rec *wall;
    int i;

    if (work->flags & 2) {
        floor = work->floors;
        area = work->area;
        src = area->floors;
        for (i = 0; i < work->n_floors; i++) {
            elevator_move_box(&src->box.x0, off, &floor->box.x0);
            elevator_move_box(&src->box.x1, off, &floor->box.x1);
            elevator_move_box(&src->v[0].x, off, &floor->v[0].x);
            elevator_move_box(&src->v[1].x, off, &floor->v[1].x);
            elevator_move_box(&src->v[2].x, off, &floor->v[2].x);
            elevator_move_box(&src->v[3].x, off, &floor->v[3].x);
            floor->box.h0 = src->box.h0;        // these four elevator_move_box copied already
            floor->v[0].n = src->v[0].n;
            floor->v[1].n = src->v[1].n;
            floor->v[2].n = src->v[2].n;
            floor++;
            src++;
        }
        wall = work->walls;
        from = area->walls;
        for (i = 0; i < work->n_walls; i++) {
            elevator_move_box(&from->x0, off, &wall->x0);
            elevator_move_box(&from->x1, off, &wall->x1);
            wall++;
            from++;
        }
    }
}

void elevator_add_walls(elevator_work *work)
{
    hzd_area *area;
    hzd_rec *wall;
    unsigned char *flags;
    unsigned char *codes;
    int i;

    if (work->flags & 2) {
        wall = work->walls;
        area = work->area;
        flags = area->wall_flags;
        codes = flags + area->n_walls;
        for (i = 0; i < work->n_walls; i++) {
            hzd_add_wall(work->hzd, wall, *flags | (*codes << 8));
            wall++;
            flags++;
            codes++;
        }
    }
}

void elevator_add_floors(elevator_work *work)
{
    hzd_floor *floor;
    int i;

    if (work->flags & 2) {
        floor = work->floors;
        for (i = 0; i < work->n_floors; i++) {
            hzd_add_floor(work->hzd, floor);
            floor++;
        }
    }
}

void elevator_remove_walls(elevator_work *work)
{
    hzd_rec *wall;
    int i;

    if (work->flags & 2) {
        wall = work->walls;
        for (i = 0; i < work->n_walls; i++) {
            hzd_remove_wall(work->hzd, wall);
            wall++;
        }
    }
}

void elevator_remove_floors(elevator_work *work)
{
    hzd_floor *floor;
    int i;

    if (work->flags & 2) {
        floor = work->floors;
        for (i = 0; i < work->n_floors; i++) {
            hzd_remove_floor(work->hzd, floor);
            floor++;
        }
    }
}

void elevator_add_area_walls(elevator_work *work, hzd_area *area)
{
    hzd_rec *wall;
    unsigned char *flags;
    unsigned char *codes;
    int n;

    if (work->flags & 0x10) {
        flags = area->wall_flags;
        codes = flags + area->n_walls;
        n = area->n_walls;
        wall = area->walls;
        for (; n > 0; n--) {
            hzd_add_wall(work->hzd, wall, *flags | (*codes << 8));
            wall++;
            flags++;
            codes++;
        }
    }
}

void elevator_remove_area_walls(elevator_work *work, hzd_area *area)
{
    hzd_rec *wall;
    int n;

    if (work->flags & 0x10) {
        n = area->n_walls;
        wall = area->walls;
        for (; n > 0; n--) {
            hzd_remove_wall(work->hzd, wall);
            wall++;
        }
    }
}

// Whether rec is one of the car's walls (an address, so negative) or floors (an address with its top bit cleared).
int elevator_is_own(elevator_work *work, int rec)
{
    hzd_rec *wall;
    hzd_floor *floor;
    int n;

    if (rec & 0x80000000) {
        wall = work->walls;
        for (n = work->n_walls; n > 0; n--) {
            if ((int)wall == rec) {
                return 1;
            }
            wall++;
        }
        return 0;
    }
    rec |= 0x80000000;
    floor = work->floors;
    for (n = work->n_floors; n > 0; n--) {
        if ((int)floor == rec) {
            return 1;
        }
        floor++;
    }
    return 0;
}

// A plain object (no motion) of model, in the maps in use.
void elevator_object(gm_object_full *obj, int model, int flags)
{
    mem_clear((char *)obj, sizeof(gm_object_full));
    obj->head.flags = flags;
    obj->head.map = GM_CurrentMap;
    obj->head.objs = stageobj_new_flat(model, map_from_bits(GM_CurrentMap)->lights);
}

// x, z, y moved by v; the fourth copied.
void elevator_move_box(short *in, SVECTOR *v, short *out)
{
    out[0] = in[0] + v->vx;
    out[2] = in[2] + v->vy;
    out[1] = in[1] + v->vz;
    out[3] = in[3];
}

// Runs proc, if not 0, with one argument.
void elevator_proc_run_arg(int proc, int arg)
{
    script_args args;
    int value;

    value = arg;
    if (proc) {
        args.argc = 1;
        args.argv = &value;
        GCL_ExecProc(proc, &args);
    }
}
