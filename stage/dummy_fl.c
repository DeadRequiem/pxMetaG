// A trap floor (s04a and s15b): two models with a floor in the map's collision; when the player stands well inside
// it, it drops and its doors swing open, and 't' frames on the player falls through: 'e' runs and the game is over.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "control.h"
#include "object.h"
#include "hzd.h"
#include "map.h"
#include "geom.h"
#include "matrix.h"
#include "light.h"
#include "approach.h"
#include "sound.h"
#include "vibrate.h"
#include "gamed.h"
#include "gcl.h"
#include "error.h"
#include "stageutil.h"
#include "stageobj.h"
#include "stagegeom.h"

typedef struct {
    SVECTOR pos;
    SVECTOR rot;
    MATRIX m;
    dg_obj *objs;
    SVECTOR size;                       // the model's first part's box
    char unknown_3C[4];
    SVECTOR pts[5];                     // the floor's corners and its normal, in this half's space
} dummy_fl_half;

typedef struct {
    actor head;
    int name;
    int map;
    char unknown_28[4];
    dummy_fl_half halves[2];
    MATRIX world;
    MATRIX light[2];
    SVECTOR sound_pos;
    MATRIX m2;                          // the floor's space, for the player's and the grenades' places
    int timer;                          // frames left to the fall
    int state;                          // -1 at first, 0 dropping, 1 rising back, 2 fallen
    int ot;                             // 'r'
    int fall_time;                      // 't' (30)
    int falling;
    int on;                             // 1 while the player stands on it
    int base_y;
    int y;
    int door_state;                     // 1 opening, 2 closing
    int speed;
    int angle;
    int delay;
    int proc;                           // 'e'
    int thermal;                        // 1 while drawn for the thermal goggles
    int floor_on;
    hzd_handler *hzd;
    hzd_floor floors[2];
} dummy_fl_work;

extern int GM_CurrentMap;
extern int GM_GameStatus;
extern int gamed_over_state;
extern int player_shadow_off;
extern int tenage_count;
extern control *tenage_ctrls[16];
extern SVECTOR zero_vector;
// In each stage's data:
extern unsigned char dummy_fl_shake1[];         // 127, 1
extern unsigned char dummy_fl_shake2[];         // 80, 4
extern SVECTOR dummy_fl_up;             // 0, 4096, 0
extern char dummy_fl_file[];            // "dummy_fl.c"

void gamed_game_over(void);

// The scratchpad while the grenades are tested.
typedef struct {
    MATRIX m;
    SVECTOR v;
} dummy_fl_scratch;

void dummy_fl_act(dummy_fl_work *work)
{
    VECTOR rel;
    control **pc;
    dummy_fl_scratch *sc;
    dummy_fl_half *h;
    int i;
    int k;

    GM_CurrentMap = work->map;
    stagegeom_to_local(&work->m2, &gamed_player_control->pos, &rel);
    rel.vx = abs(rel.vx);
    rel.vy = abs(rel.vy);
    rel.vz = abs(rel.vz);
    if (rel.vx < work->halves[0].size.vx - 100 && rel.vz < work->halves[0].size.vz / 2) {
        if (work->floor_on) {
            work->state = 0;
            work->speed = 0;
            work->floor_on = 0;
            work->falling = 1;
            work->timer = work->fall_time;
            sound_play_at(&work->sound_pos, 187);
            vibrate_new_pattern(dummy_fl_shake1, 1);
            vibrate_new_pattern(dummy_fl_shake2, 2);
        }
        work->on = 1;
    } else {
        if (work->delay) {
            work->delay--;
        } else if (!work->floor_on && !work->falling) {
            work->state = 1;
            work->timer = 0;
            work->door_state = 2;
            work->floor_on = 1;
        }
        work->on = 0;
    }
    if (work->falling) {
        work->timer--;
    }
    switch (work->state) {
    case 0:
        if (work->timer < 0 && !gamed_over_state) {
            sound_play_at(&work->sound_pos, 186);
            if (!gamed_over_state) {
                if (work->on == 1) {
                    var_link[80]++;
                    player_shadow_off = 1;
                    if (work->proc) {
                        GCL_ExecProc(work->proc, 0);
                    }
                    gamed_game_over();
                }
                work->state = 2;
                work->door_state = 1;
                work->delay = 40;
            }
            hzd_clear_placed(0, 0, 2, work->floors);
            sc = (dummy_fl_scratch *)getScratchAddr(0);
            sc->m = work->m2;
            matrix_transpose(&sc->m, &sc->m);
            geom_set_matrix(&sc->m);
            if (tenage_count) {
                pc = tenage_ctrls;
                for (k = 16; k > 0; k--, pc++) {
                    if (*pc) {
                        sc->v = (*pc)->pos;
                        sc->v.vx -= sc->m.t[0];
                        sc->v.vy -= sc->m.t[1];
                        sc->v.vz -= sc->m.t[2];
                        geom_rotate(&sc->v, &sc->v, 1);
                        sc->v.vx = abs(sc->v.vx);
                        sc->v.vy = abs(sc->v.vy);
                        sc->v.vz = abs(sc->v.vz);
                        if (sc->v.vx < work->halves[0].size.vx && sc->v.vz < work->halves[0].size.vz / 2 &&
                            sc->v.vy < 150) {
                            (*pc)->pos.pad = 1;
                        }
                    }
                }
            }
            work->falling = 0;
        }
        work->y = work->base_y - 100;
        break;
    case 1:
        work->y = approach_step(work->y, work->base_y, 32);
        break;
    case 2:
        if (!gamed_over_state && work->on == 1) {
            work->door_state = work->on;
            var_link[80]++;
            player_shadow_off = 1;
            if (work->proc) {
                GCL_ExecProc(work->proc, 0);
            }
            gamed_game_over();
        }
        break;
    }
    switch (work->door_state) {
    case 0:
        break;
    case 1:
        work->speed += rcos(work->angle) * 40 / 4096;
        work->angle += work->speed;
        if (work->angle > 1024) {
            work->angle = 2048 - work->angle;
            work->speed = -work->speed / 4;
        }
        work->halves[0].rot.vz = -work->angle;
        work->halves[1].rot.vz = work->angle;
        break;
    case 2:
        work->angle = approach_eighth(work->angle, 0);
        if (work->angle < 8) {
            work->angle = 0;
            work->door_state = 0;
            sound_play_at(&work->sound_pos, 188);
        }
        work->halves[0].rot.vz = -work->angle;
        work->halves[1].rot.vz = work->angle;
        break;
    }
    work->world.t[1] = work->y;
    for (i = 0; i < 2; i++) {
        h = &work->halves[i];
        geom_place(&h->pos, &h->rot);
        ReadRotMatrix(&h->m);
        CompMatrix(&work->world, &h->m, &h->objs->world);
    }
    if (GM_GameStatus & 8) {
        if (!work->thermal) {
            work->halves[0].objs->flags = 861;
            work->halves[1].objs->flags = 861;
            work->halves[0].objs->light = work->light;
            work->halves[1].objs->light = work->light;
            DG_GetLightMatrix2(&zero_vector, work->light);
            work->thermal = 1;
        }
    } else if (work->thermal) {
        work->halves[0].objs->flags = 599;
        work->halves[1].objs->flags = 599;
        stageobj_part_colors(work->halves[0].objs);
        stageobj_part_colors(work->halves[1].objs);
        work->thermal = 0;
    }
}

void dummy_fl_die(dummy_fl_work *work)
{
    if (work->floor_on) {
        hzd_remove_floor(work->hzd, &work->floors[0]);
        hzd_remove_floor(work->hzd, &work->floors[1]);
    }
    work->halves[0].objs->flags = 599;
    stageobj_free(work->halves[0].objs);
    work->halves[1].objs->flags = 599;
    stageobj_free(work->halves[1].objs);
}

void dummy_fl_half_init(dummy_fl_work *work, dummy_fl_half *h, int model, int map);
void dummy_fl_make_floor(SVECTOR *pts, hzd_floor *floor);

// 'p' and 'd' the place and turn, 'm' the two models, 'r' the drop, 't' the frames to the fall, 'e' a procedure.
int dummy_fl_init(dummy_fl_work *work, int name, int map)
{
    SVECTOR pos;
    SVECTOR rot;
    SVECTOR out[5];
    dummy_fl_half *h;
    dummy_fl_half *h0;
    dummy_fl_half *h1;
    SVECTOR *p;
    int min_x;
    int max_x;
    int min_z;
    int max_z;
    int i;
    int k;

    GM_CurrentMap = map;
    option_vector0('p', &pos);
    option_vector0('d', &rot);
    work->ot = option_int0('r');
    work->fall_time = option_int('t', 30);
    work->proc = option_int0('e');
    geom_place(&pos, &rot);
    ReadRotMatrix(&work->world);
    work->base_y = pos.vy;
    h0 = &work->halves[0];
    if (!GCL_GetOption('m')) {
        assertion_failed(dummy_fl_file, 387);
    }
    h1 = &work->halves[1];
    dummy_fl_half_init(work, h0, parse_int(parse_next()), work->map);
    work->halves[0].objs->light = work->light;
    dummy_fl_half_init(work, h1, parse_int(parse_next()), work->map);
    work->halves[1].objs->light = work->light;
    ReadRotMatrix(&work->halves[0].m);
    ReadRotMatrix(&work->halves[0].objs->world);
    stageobj_shade(work->halves[0].objs, map_from_bits(map)->lights);
    work->halves[1].pos.vx = work->halves[0].size.vx + work->halves[1].size.vx;
    geom_move(&h1->pos);
    ReadRotMatrix(&work->halves[1].m);
    ReadRotMatrix(&work->halves[1].objs->world);
    stageobj_shade(work->halves[1].objs, map_from_bits(map)->lights);
    work->sound_pos.vx = work->halves[0].size.vx;
    work->sound_pos.vy = 0;
    work->sound_pos.vz = work->halves[0].size.vz / 2;
    geom_set_matrix(&work->halves[0].m);
    geom_transform(&work->sound_pos, &work->sound_pos, 1);
    geom_place(&work->sound_pos, &rot);
    ReadRotMatrix(&work->m2);
    for (i = 0; i < 2; i++) {
        h = &work->halves[i];
        p = h->pts;
        min_x = ((dg_kmd *)h->objs->model)->parts[0].box[0];
        max_x = ((dg_kmd *)h->objs->model)->parts[0].box[3];
        min_z = ((dg_kmd *)h->objs->model)->parts[0].box[2];
        max_z = ((dg_kmd *)h->objs->model)->parts[0].box[5];
        for (k = 4; k > 0; k--) {
            p->vx = (k & 2) ? min_x : max_x;
            p->vy = 0;
            p->vz = ((k + 1) & 2) ? min_z : max_z;
            p++;
        }
        p->vx = 0;
        p->vy = 4096;
        p->vz = 0;
        geom_set_matrix(&h->m);
        geom_transform(h->pts, out, 4);
        geom_rotate(&dummy_fl_up, &out[4], 1);
        work->hzd = map_from_bits(map)->hzd;
        dummy_fl_make_floor(out, &work->floors[i]);
        hzd_add_floor(work->hzd, &work->floors[i]);
    }
    work->floor_on = 1;
    work->timer = 0;
    work->state = -1;
    work->thermal = 0;
    work->speed = 0;
    return 0;
}

void *dummy_fl_new(int name, int map)
{
    dummy_fl_work *work;

    work = actor_new(5, sizeof(dummy_fl_work));
    if (work) {
        work->name = name;
        work->map = map;
        actor_set_routines(&work->head, (actor_routine)dummy_fl_act, (actor_routine)dummy_fl_die, dummy_fl_file);
        if (dummy_fl_init(work, name, map) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}

void dummy_fl_half_init(dummy_fl_work *work, dummy_fl_half *h, int model, int map)
{
    dg_kmd *kmd;

    h->objs = stageobj_new(model, 0);
    h->objs->flags = 599;
    kmd = (dg_kmd *)h->objs->model;
    h->size.vx = kmd->parts[0].box[3] - kmd->parts[0].box[0];
    h->size.vy = kmd->parts[0].box[4] - kmd->parts[0].box[1];
    h->size.vz = kmd->parts[0].box[5] - kmd->parts[0].box[2];
    h->objs->parts[0].ot_offset = work->ot;
}

// A floor through the four points, its normal the fifth.
void dummy_fl_make_floor(SVECTOR *pts, hzd_floor *floor)
{
    SVECTOR *p;
    hzd_corner *v;
    int i;
    int c;
    int minx, miny, minz;
    int maxx, maxy, maxz;

    maxz = -32000;
    maxy = -32000;
    maxx = -32000;
    minz = 32000;
    miny = 32000;
    minx = 32000;
    p = pts;
    v = floor->v;
    for (i = 4; i > 0; i--) {
        c = p->vx;
        if (maxx < c) {
            maxx = c;
        }
        if (c < minx) {
            minx = c;
        }
        v->x = c;
        c = p->vy;
        if (maxy < c) {
            maxy = c;
        }
        if (c < miny) {
            miny = c;
        }
        v->y = c;
        c = p->vz;
        if (maxz < c) {
            maxz = c;
        }
        if (c < minz) {
            minz = c;
        }
        v->z = c;
        p++;
        v++;
    }
    floor->v[0].n = pts[4].vx >> 4;
    floor->v[1].n = pts[4].vz >> 4;
    floor->v[2].n = pts[4].vy >> 4;
    if (pts[4].vy == 0) {
        floor->v[2].n++;
    }
    floor->box.z0 = minz;
    floor->box.z1 = maxz;
    floor->box.x0 = minx;
    floor->box.x1 = maxx;
    floor->box.y0 = miny;
    floor->box.y1 = maxy;
    floor->box.h0 = 0;
}
