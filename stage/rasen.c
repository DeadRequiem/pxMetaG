// The looping stairway (s11a, s11c): three maps 32000 apart; past a floor's top or bottom the player, named controls,
// placed charges and mines, primitives and the camera move 32000 to the next map. 8 of 16 segments show.
#include "sdk.h"
#include "actor.h"
#include "cache.h"
#include "mem.h"
#include "dg.h"
#include "chanl.h"
#include "prim.h"
#include "geom.h"
#include "light.h"
#include "control.h"
#include "map.h"
#include "hzd.h"
#include "floor.h"
#include "dgobj.h"
#include "pshade.h"
#include "camera.h"
#include "approach.h"
#include "pad.h"
#include "gamed.h"
#include "gcl.h"
#include "util.h"
#include "bound.h"
#include "stageobj.h"
#include "bakudan.h"
#include "jirai.h"

// A model of 'o', loaded.
typedef struct {
    dg_obj *obj;                        // hidden; the segments are copies of it
    dg_kmd *kmd;
    int *lights;
} rasen_model;

// 572 bytes.
typedef struct {
    actor head;
    int map;
    int name;
    int bits;                           // the three maps' bits
    int n_models;
    unsigned short models[16];          // 'o'
    unsigned short seg_models[3][16];   // 'l': each map's segments, a model of 'o' each
    rasen_model loaded[16];
    dg_obj *segs[3][16];                // 4000 apart from -32250, in their map's group
    int shaded;
    int f234;
    actor *watch;                       // rasen_watch_new's
} rasen_work;

// The camera of rasen_camera, set by rasen_step.
typedef struct {
    SVECTOR eye;
    SVECTOR target;
    SVECTOR goal;                       // in view 2 the eye moves to it (message 29394)
    int dir;                            // from the eye to the target
    int shifted;                        // 1 the frame after a move
} rasen_view_state;

extern int GM_CurrentMap;
extern int map_shown;
extern SVECTOR zero_vector;
extern SVECTOR gamed_player_pos;
extern int rasen_floor;                 // 0 to 2: the map of rasen_maps the player is in
extern int rasen_shift;                 // this frame: 1 moved down to the next map up, 2 up to the next map down
extern int rasen_view;                  // the camera ('c'): 2 following the goal, 1 from beyond (500, -500), else above
extern int rasen_margin;                // 2250 with 11 models or more, else 0
extern int rasen_goal_y;                // added to message 29394's y
extern SVECTOR rasen_min;               // the camera's bounds in view 2
extern SVECTOR rasen_max;
extern char rasen_file[];               // "rasen.c"
extern rasen_work *rasen_self;
extern rasen_view_state rasen_cam;
extern unsigned short rasen_maps[3];    // 'n': bottom to top

void camera_set_callback(int i, void (*func)(void));
void camera_shift(SVECTOR *v);
void stageobj_none_2(void);

void rasen_shade(rasen_work *work);
void rasen_load(rasen_work *work);
dg_obj *rasen_copy(int i, rasen_work *work);
void rasen_free_copy(dg_obj *obj);
void rasen_camera(void);
void rasen_step(void);
actor *rasen_watch_new(void);

// Charges set down and mines on 'from' move to 'to' by the move; those on the far side of the middle go.
void rasen_move_placed(rasen_work *unused, map_record *from, map_record *to)
{
    bakudan_entry *b;
    jirai_entry *j;
    bakudan_work *bw;
    jirai_work *jw;
    int i;
    int dy;
    int side;

    if (rasen_shift == 1) {
        dy = -32000;
        side = 0;
    } else {
        dy = 32000;
        side = 0x8000;
    }
    if (bakudan_count) {
        for (b = bakudan_list, i = 16; i > 0; b++, i--) {
            bw = b->work;
            if (bw && bw->ctrl.map == from && !bw->on) {
                if ((bw->ctrl.pos.vy ^ side) & 0x8000) {
                    actor_destroy_listed(&bw->head);
                } else {
                    bw->ctrl.map = to;
                    bw->ctrl.pos.vy += dy;
                    bw->map = to->bits;
                }
            }
        }
    }
    if (jirai_count) {
        for (j = jirai_list, i = 8; i > 0; j++, i--) {
            jw = j->work;
            if (jw && jw->ctrl.map == from) {
                if ((jw->ctrl.pos.vy ^ side) & 0x8000) {
                    actor_destroy_listed(&jw->head);
                } else {
                    jw->ctrl.map = to;
                    jw->ctrl.pos.vy += dy;
                    jw->map = to->bits;
                    if (jw->target) {
                        jw->target->center.vy += dy;
                        jw->target->map = to->bits;
                    }
                }
            }
        }
    }
}

// Controls named below 64 on 'from', above the middle for move 1 and below it for 2, move to 'to'.
void rasen_move_controls(rasen_work *unused, map_record *from, map_record *to)
{
    control **c;
    int n;

    c = control_list;
    if (rasen_shift == 1) {
        for (n = control_count; n > 0; n--, c++) {
            if ((*c)->name && (*c)->name < 64 && (*c)->pos.vy > 0 && (*c)->map == from) {
                (*c)->pos.vy -= 32000;
                (*c)->map = to;
            }
        }
    } else if (rasen_shift == 2) {
        for (n = control_count; n > 0; n--, c++) {
            if ((*c)->name && (*c)->name < 64 && (*c)->pos.vy < 0 && (*c)->map == from) {
                (*c)->pos.vy += 32000;
                (*c)->map = to;
            }
        }
    }
}

// Channel 1's primitives at or above the middle for move 1, at or below it for 2, move: those in 'bits' (to
// 'to_bits') and those in no group.
void rasen_move_prims(rasen_work *unused, int bits, int to_bits)
{
    dg_prim **p;
    dg_prim *prim;
    int n;

    p = (dg_prim **)chanl_channels[1].queue + chanl_channels[1].prims;
    if (rasen_shift == 1) {
        for (n = chanl_channels[1].size - chanl_channels[1].prims; n > 0; n--) {
            prim = *p++;
            if (prim->world.t[1] >= 0) {
                if (prim->groups & bits) {
                    prim->world.t[1] -= 32000;
                    prim->groups = (prim->groups | to_bits) & ~bits;
                } else if (!prim->groups) {
                    prim->world.t[1] -= 32000;
                }
            }
        }
    } else if (rasen_shift == 2) {
        for (n = chanl_channels[1].size - chanl_channels[1].prims; n > 0; n--) {
            prim = *p++;
            if (prim->world.t[1] <= 0) {
                if (prim->groups & bits) {
                    prim->world.t[1] += 32000;
                    prim->groups = (prim->groups | to_bits) & ~bits;
                } else if (!prim->groups) {
                    prim->world.t[1] += 32000;
                }
            }
        }
    }
}

void rasen_act(rasen_work *work)
{
    message *msg;
    int n;
    int code;
    map_record *from;
    map_record *to;
    int shown;
    int at;
    int seg;
    int word;
    int i;
    int j;
    int off;
    int idx;

    if (!work->shaded) {
        work->shaded = 1;
        rasen_shade(work);
    }
    for (n = message_receive(work->name, &msg); n > 0; n--, msg++) {
        word = msg->data[0];
        if (word == 17736) {
            word = msg->data[1];
            if (word == -1) {
                camera_cam.flags &= ~2;
            } else {
                rasen_view = word;
                camera_cam.flags |= 2;
            }
        } else if (word == 29394) {
            rasen_cam.goal.vx = msg->data[1];
            rasen_cam.goal.vy = msg->data[2] + rasen_goal_y;
            rasen_cam.goal.vz = msg->data[3];
            if (rasen_shift == 1) {
                rasen_cam.goal.vy -= 32000;
            } else if (rasen_shift == 2) {
                rasen_cam.goal.vy += 32000;
            }
        }
    }
    if (rasen_shift) {
        code = rasen_maps[rasen_floor];
        from = gamed_player_control->map;
        to = map_from_bits(code);
        shown = map_shown;
        dg_shown_groups = code;
        GM_CurrentMap = code;
        map_shown = code;
        gamed_player_control->map->added = 0;
        gamed_player_control->map = to;
        to->added = 1;
        light_clear_fixed();
        light_add_fixed((dg_light *)(gamed_player_control->map->lights + 1), *gamed_player_control->map->lights);
        rasen_move_placed(work, from, to);
        rasen_move_controls(work, from, to);
        rasen_move_prims(work, shown, code);
    }
    at = gamed_player_control->pos.vy;
    if (at >= 0) {
        at = at / 4000;
    } else {
        at = at / 4000 - 1;
    }
    for (i = 0; i < 3; i++) {
        for (j = 0; j < 16; j++) {
            work->segs[i][j]->flags |= 0x80;
        }
    }
    if ((gamed_flags & 1) && !(camera_cam.flags & 0x100)) {
        if (map_shown & work->bits) {
            for (i = 0; i < 8; i++) {
                off = i + 4;
                seg = at + off;
                idx = seg & 15;
                if (seg >= 0 && seg < 16) {
                    work->segs[rasen_floor][idx]->flags &= ~0x80;
                }
            }
        }
    } else {
        if (map_shown & work->bits) {
            for (i = 0; i < 8; i++) {
                off = i + 4;
                seg = at + off;
                idx = seg & 15;
                if (seg >= 0 && seg < 16) {
                    work->segs[rasen_floor][idx]->flags &= ~0x80;
                }
            }
        }
    }
}

void rasen_die(rasen_work *work)
{
    int i;
    int j;

    camera_cam.flags &= ~2;
    camera_set_callback(1, 0);
    for (i = 0; i < 3; i++) {
        for (j = 0; j < 16; j++) {
            rasen_free_copy(work->segs[i][j]);
        }
    }
    for (i = work->n_models - 1; i >= 0; i--) {
        stageobj_free(work->loaded[i].obj);
    }
    stageobj_none_2();
    if (work->watch) {
        GV_DestroyActor(work->watch);
    }
}

int rasen_init(rasen_work *work, int name, int map)
{
    unsigned char *p;
    dg_obj *obj;
    int i;
    int j;

    if (!GCL_GetOption('n')) {
        return -1;
    }
    work->bits |= rasen_maps[0] = map_find(parse_int(parse_next()))->bits;
    work->bits |= rasen_maps[1] = map_find(parse_int(parse_next()))->bits;
    work->bits |= rasen_maps[2] = map_find(parse_int(parse_next()))->bits;
    if (GCL_GetOption('m')) {
        map = map_find(parse_int(parse_next()))->bits;
    }
    GM_CurrentMap = map;
    work->map = map;
    work->name = name;
    for (i = 0; i < 3; i++) {
        if (map == rasen_maps[i]) {
            rasen_floor = i;
        }
    }
    if (GCL_GetOption('o')) {
        work->n_models = 0;
        for (i = 0; i < 16; i++) {
            p = parse_next();
            if (p) {
                work->models[i] = parse_int(p);
                work->n_models++;
            }
        }
    }
    if (GCL_GetOption('l')) {
        for (i = 0; i < 3; i++) {
            for (j = 0; j < 16; j++) {
                work->seg_models[i][j] = parse_int(parse_next());
            }
        }
    }
    rasen_load(work);
    for (i = 0; i < 3; i++) {
        for (j = 0; j < 16; j++) {
            obj = rasen_copy(work->seg_models[i][j], work);
            work->segs[i][j] = obj;
            obj->world = prim_identity;
            obj->world.t[1] = j * 4000 - 32250;
            obj->groups = rasen_maps[i];
        }
    }
    if (GCL_GetOption('c')) {
        rasen_view = parse_int(parse_next());
    }
    camera_set_callback(1, rasen_camera);
    camera_cam.flags |= 2;
    if (work->n_models > 10) {
        rasen_margin = 2250;
    } else {
        rasen_margin = 0;
    }
    rasen_self = work;
    work->watch = rasen_watch_new();
    rasen_cam.eye = camera_cam.eye;
    rasen_cam.target = camera_cam.target;
    return 0;
}

void *rasen_new(int name, int map)
{
    rasen_work *work;

    work = actor_new(5, sizeof(rasen_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)rasen_act, (actor_routine)rasen_die, rasen_file);
        if (rasen_init(work, name, map) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        work->shaded = 0;
        work->f234 = 0;
    }
    return work;
}

void rasen_shade(rasen_work *work)
{
    int g;
    int i;

    for (i = 0; i < work->n_models; i++) {
        stageobj_shade(work->loaded[i].obj, work->loaded[i].lights);
    }
    for (g = 0; g < 3; g++) {
        for (i = 0; i < 16; i++) {
            stageobj_part_colors(work->segs[g][i]);
        }
    }
}

// Not built: kept as assembly until it matches (open-items.md).
void rasen_load(rasen_work *work)
{
    rasen_model *m;
    dg_kmd *kmd;
    int *lights;
    dg_obj *obj;
    int i;

    m = work->loaded;
    for (i = 0; i < work->n_models; i++, m++) {
        kmd = GV_GetCache(cache_id(work->models[i], 'k'));
        work->loaded[i].kmd = kmd;
        lights = GV_GetCache(cache_id(work->models[i], 'l'));
        work->loaded[i].lights = lights;
        m->obj = obj = dgobj_make(kmd, 0x57, 0);
        if (lights) {
            pshade_obj(obj, (dg_light *)(lights + 1), *lights);
        } else {
            pshade_obj(obj, 0, 0);
        }
        m->obj->flags |= 0x80;
    }
}

// An object of model i that shares its parts' colours.
dg_obj *rasen_copy(int i, rasen_work *work)
{
    rasen_model *m;
    dg_obj *obj;
    dg_part *to;
    dg_part *from;
    dg_part *d;
    dg_part *s;
    int n;

    m = &work->loaded[i];
    obj = dgobj_make(m->kmd, 0x57, 0);
    to = obj->parts;
    from = m->obj->parts;
    for (n = obj->n_parts; n > 0; n--) {
        s = from++;
        d = to++;
        while (d) {
            d->colors = s->colors;
            d = d->next;
            s = s->next;
        }
    }
    geom_set_matrix(&prim_identity);
    geom_read_matrix(&obj->world);
    chanl_queue_obj(obj);
    obj->groups = GM_CurrentMap;
    return obj;
}

// The colours are the model's (pshade_free would free them with the copy).
void rasen_free_copy(dg_obj *obj)
{
    chanl_dequeue_obj(obj);
    obj->parts[0].colors = 0;
    dgobj_free(obj);
}

void rasen_camera(void)
{
    SVECTOR d;

    if (rasen_view == 2) {
        camera_cam.eye = rasen_cam.eye;
        camera_cam.target = rasen_cam.target;
        camera_cam.interp = 0;
        vec_sub(&camera_cam.target, &camera_cam.eye, &d);
        pad_set_angle(vec_dir(&d) + 2048);
        camera_set_bounds(&rasen_min, &rasen_max, 0);
        camera_set_bounds2(&rasen_min, &rasen_max, 0);
        camera_cam.rot.vy = rasen_cam.dir;
    } else if (rasen_view == 1) {
        camera_cam.eye = rasen_cam.eye;
        camera_cam.target = rasen_cam.target;
        camera_cam.interp = 0;
        pad_set_angle(rasen_cam.dir + 2048);
        camera_cam.rot.vy = rasen_cam.dir;
    } else {
        camera_cam.eye = rasen_cam.eye;
        camera_cam.target = rasen_cam.target;
        camera_cam.interp = 0;
        pad_set_angle(0);
        camera_cam.rot.vy = 2048;
    }
}

#define ABS(x) ((x) < 0 ? -(x) : (x))

// The move to the next map when the player's floor passes 16000 (less the margin) up or down, and the view.
// Not built: kept as assembly until it matches (open-items.md).
void rasen_step(void)
{
    SVECTOR shift;
    SVECTOR d;
    SVECTOR at;
    SVECTOR to;
    SVECTOR p;
    int h[2];
    int y;
    int margin;

    shift = zero_vector;
    if (rasen_cam.shifted) {
        if (ABS(camera_subject.v.eye.vy - gamed_player_control->pos.vy) > 20000) {
            vec_add(&camera_subject.v.eye, &camera_cam.shift, &camera_subject.v.eye);
        }
    }
    rasen_cam.shifted = 0;
    if (actor_pause_mask) {
        return;
    }
    rasen_shift = 0;
    if (control_list[0]->name && (!camera_cam.mode || camera_cam.flags & 0x200)) {
        y = gamed_player_control->floor + 1100;
        margin = rasen_margin;
        if (y >= 16000 - margin && rasen_floor < 2) {
            shift.vy = -32000;
            camera_shift(&shift);
            camera_cam.shift.pad = 0;
            rasen_cam.shifted = 1;
            rasen_shift = 1;
            gamed_player_control->pos.vy -= 32000;
            gamed_player_pos.vy -= 32000;
            rasen_floor++;
        } else if (y < -16000 - margin && rasen_floor > 0) {
            shift.vy = 32000;
            camera_shift(&shift);
            camera_cam.shift.pad = 0;
            rasen_cam.shifted = 1;
            rasen_shift = 2;
            gamed_player_control->pos.vy += 32000;
            gamed_player_pos.vy += 32000;
            rasen_floor--;
        }
    }
    if (rasen_view == 2) {
        if (rasen_shift == 1) {
            rasen_cam.goal.vy -= 32000;
            rasen_cam.target.vy -= 32000;
            rasen_cam.eye.vy -= 32000;
        } else if (rasen_shift == 2) {
            rasen_cam.goal.vy += 32000;
            rasen_cam.target.vy += 32000;
            rasen_cam.eye.vy += 32000;
        }
        approach_quarter_v((short *)&rasen_cam.eye, (short *)&rasen_cam.goal, 3);
        approach_quarter_v((short *)&rasen_cam.target, (short *)&camera_subject.v.target, 3);
        vec_sub(&rasen_cam.target, &rasen_cam.eye, &d);
        rasen_cam.dir = vec_dir(&d);
    } else if (rasen_view == 1) {
        at = zero_vector;
        at.vy = camera_subject.v.target.vy + 2000;
        at.vx += 500;
        at.vz -= 500;
        vec_sub(&camera_subject.v.target, &at, &to);
        vec_scale(&to, &to, vec_length(&to), 3000);
        vec_sub(&at, &to, &rasen_cam.eye);
        rasen_cam.target = camera_subject.v.target;
        rasen_cam.dir = vec_dir(&to);
    } else {
        p = camera_subject.v.target;
        p.vz += 400;
        if (floor_find(map_from_bits(rasen_maps[rasen_floor])->hzd, &p, 3) & 2) {
            p.vy += 6000;
            floor_hit_heights(h);
            if (h[1] < p.vy) {
                p.vy = h[1];
            }
        } else {
            p.vy += 6000;
        }
        p.vy -= 300;
        rasen_cam.eye = p;
        rasen_cam.target = camera_subject.v.target;
    }
    camera_cam.shift.pad = 0;
}

void rasen_watch_act(actor *a)
{
    rasen_step();
}

void rasen_watch_die(actor *a)
{
}

// The actor that runs rasen_step.
actor *rasen_watch_new(void)
{
    actor *a;

    a = actor_new(1, sizeof(actor));
    if (a) {
        actor_set_routines(a, rasen_watch_act, rasen_watch_die, rasen_file);
    }
    mem_clear((char *)&rasen_cam, sizeof(rasen_cam));
    return a;
}
