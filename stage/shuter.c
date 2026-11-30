// Rolling shutter: a model with two walls and a floor in the map's collision, raised and lowered by messages
// or the alert.
#include "sdk.h"
#include "actor.h"
#include "mem.h"
#include "dg.h"
#include "object.h"
#include "target.h"
#include "hzd.h"
#include "control.h"
#include "map.h"
#include "geom.h"
#include "approach.h"
#include "sound.h"
#include "gcl.h"
#include "util.h"
#include "error.h"
#include "stageutil.h"
#include "stageobj.h"

typedef struct {
    actor head;
    int map;
    int name;
    gm_object_full obj;
    hzd_handler *hzd;
    hzd_floor floors[1];
    hzd_rec walls[2];
    SVECTOR pos;
    SVECTOR now;
    SVECTOR rot;
    target *target;
    SVECTOR size;
    int unknown_184;
    int lift;
    int height;
    int open;                           // how far it rises
    int speed;
    int unknown_198;
    int unknown_19C;
    int ot;
    int wait;
    int state;                          // 1 open
    int alarm;                          // opens and closes with the alert
    SVECTOR centre;
    int tick;
    int proc_closed;
    int proc_opened;
    int moving;
} shuter_work;

// A wall's end as a floor's corner, copied as two words.
typedef struct {
    short x, z, y, n;
} __attribute__ ((aligned (4))) shuter_end;

extern int GM_CurrentMap;
extern int gamed_alert_phase;           // gamed.c's
// In each stage's data:
extern unsigned short shuter_messages[2];  // name codes of "open", "close" in Japanese
extern char shuter_open[];              // "open\n"
extern char shuter_close[];             // "close\n"
extern char shuter_file[];              // "shuter.c"

// Units of no file:
void shuter_object(gm_object_full *obj, int model, int flags);  // this file's own, at its end

void shuter_move(shuter_work *work);
void shuter_remove_floors(shuter_work *work);
void shuter_remove_walls(shuter_work *work);
void shuter_make_floor(shuter_work *work);
void shuter_add_floors(shuter_work *work);
void shuter_add_walls(shuter_work *work);

void shuter_act(shuter_work *work)
{
    int msg;

    GM_CurrentMap = work->map;
    msg = message_which(work->name, 2, shuter_messages);
    if (msg == 0 && work->state != 1) {
        if (work->state == 0) {
            work->moving = 1;
        }
        work->state = 1;
        work->wait = 5;
        sound_play_less(&work->centre, 124, 2000);
        printf(shuter_open);
    } else if (msg == 1 && work->state != 0) {
        if (work->state == 1) {
            work->moving = 1;
        }
        work->state = 0;
        work->wait = 5;
        sound_play_less(&work->centre, 124, 2000);
        printf(shuter_close);
    }
    if (work->alarm) {
        if (gamed_alert_phase == 3 && work->state == 1) {
            work->state = 0;
            work->moving = 1;
            work->wait = 5;
            sound_play_less(&work->centre, 124, 2000);
        } else if (gamed_alert_phase == 0 && work->state == 0) {
            work->state = 1;
            work->moving = 1;
            work->wait = 5;
            sound_play_less(&work->centre, 124, 2000);
        }
    }
    if (work->wait) {
        work->wait--;
    } else {
        switch (work->state) {
        case 0:
            work->lift = approach_step(work->lift, 0, work->speed);
            if (work->lift == 0) {
                if (work->moving) {
                    if (work->proc_closed) {
                        GCL_ExecProc(work->proc_closed, 0);
                    }
                    sound_play_less(&work->centre, 110, 2000);
                    work->moving = 0;
                }
            } else if (work->moving) {
                if (++work->tick >= 14) {
                    work->tick = 0;
                }
                if (work->tick == 0) {
                    sound_play_less(&work->centre, 111, 2000);
                }
            }
            break;
        case 1:
            work->lift = approach_step(work->lift, work->open, work->speed);
            if (work->lift == work->open) {
                if (work->moving) {
                    if (work->proc_opened) {
                        GCL_ExecProc(work->proc_opened, 0);
                    }
                    sound_play_less(&work->centre, 110, 2000);
                    work->moving = 0;
                }
            } else if (work->moving) {
                if (++work->tick >= 14) {
                    work->tick = 0;
                }
                if (work->tick == 0) {
                    sound_play_less(&work->centre, 111, 2000);
                }
            }
            break;
        }
    }
    shuter_move(work);
    geom_place(&work->now, &work->rot);
    object_act(&work->obj.head);
    work->target->center.vx = work->centre.vx;
    work->target->center.vz = work->centre.vz;
    work->target->center.vy = work->centre.vy - work->height / 2 + work->lift + 250;
}

void shuter_die(shuter_work *work)
{
    shuter_remove_floors(work);
    shuter_remove_walls(work);
    GM_FreeTarget(work->target);
    stageobj_free(work->obj.head.objs);
}

void shuter_make_target(shuter_work *work)
{
    target *t;

    work->target = t = target_alloc();
    if (!t) {
        assertion_failed(shuter_file, 253);
    }
    target_set(t, 8, 0, &work->size);
}

int shuter_init(shuter_work *work, int name, int map)
{
    gm_object_full *obj;
    unsigned short model;
    long *box;
    MATRIX m;
    SVECTOR a;
    SVECTOR b;

    GM_CurrentMap = map;
    work->map = map;
    work->name = name;
    work->unknown_198 = 0;
    work->hzd = map_from_bits(map)->hzd;
    option_vector0('p', &work->pos);
    option_vector0('d', &work->rot);
    work->alarm = option_int0('a');
    work->ot = option_int0('r');
    work->speed = option_int('s', 20);
    work->open = option_int0('h');
    work->state = option_int0('o');
    if (GCL_GetOption('e')) {
        work->proc_closed = parse_int(parse_next());
        work->proc_opened = parse_int(parse_next());
    }
    geom_place(&work->pos, &work->rot);
    obj = &work->obj;
    model = option_short0('m');
    if (!model) {
        return -1;
    }
    shuter_object(obj, model, 87);
    box = ((dg_kmd *)obj->head.objs->model)->parts[0].box;
    work->height = box[4] - box[1];
    a.vx = box[0];
    a.vy = box[1];
    b.vx = box[3];
    b.vy = box[4];
    geom_place(&work->pos, &work->rot);
    ReadRotMatrix(&m);
    a.vz = b.vz = box[5];
    hzd_wall_between(&work->walls[0], &m, &a, &b);
    a.vz = b.vz = box[2];
    hzd_wall_between(&work->walls[1], &m, &a, &b);
    work->centre.vx = (box[3] + box[0]) / 2;
    work->centre.vy = (box[4] + box[1]) / 2;
    work->centre.vz = (box[5] + box[2]) / 2;
    geom_transform(&work->centre, &work->centre, 1);
    work->size.vx = (box[3] - box[0]) / 2;
    work->size.vz = (box[5] - box[2]) / 2 - 100;
    work->size.vy = 200;
    if (work->alarm) {
        work->walls[0].h0 -= 250;
        work->walls[0].h1 -= 250;
        work->walls[1].h0 -= 250;
        work->walls[1].h1 -= 250;
    }
    shuter_make_floor(work);
    shuter_add_floors(work);
    shuter_add_walls(work);
    work->now = work->pos;
    work->unknown_184 = 0;
    work->unknown_19C = 0;
    work->moving = 0;
    if (!work->open) {
        work->open = work->height;
    }
    if (!work->state) {
        work->lift = 0;
    } else {
        work->lift = work->open;
    }
    shuter_make_target(work);
    obj->head.objs->parts[0].ot_offset = work->ot;
    return 0;
}

void *shuter_new(int name, int map)
{
    shuter_work *work;

    work = actor_new(5, sizeof(shuter_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)shuter_act, (actor_routine)shuter_die, shuter_file);
        if (shuter_init(work, name, map) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}

void shuter_add_walls(shuter_work *work)
{
    hzd_rec *w;
    int i;

    w = work->walls;
    for (i = 2; i > 0; i--) {
        hzd_add_wall(work->hzd, w++, 272);
    }
}

void shuter_remove_walls(shuter_work *work)
{
    hzd_rec *w;
    int i;

    w = work->walls;
    for (i = 2; i > 0; i--) {
        hzd_remove_wall(work->hzd, w++);
    }
}

void shuter_make_floor(shuter_work *work)
{
    hzd_floor *f;
    hzd_rec *w;
    int maxx, maxz, minx, minz;
    int x, z;
    shuter_end *v;
    int i;

    f = work->floors;
    w = work->walls;
    *(shuter_end *)&f->v[0] = *(shuter_end *)&w[0].x0;
    *(shuter_end *)&f->v[1] = *(shuter_end *)&w[0].x1;
    *(shuter_end *)&f->v[2] = *(shuter_end *)&w[1].x1;
    *(shuter_end *)&f->v[3] = *(shuter_end *)&w[1].x0;
    f->v[0].n = 0;
    f->v[1].n = 0;
    f->v[2].n = 256;
    v = (shuter_end *)f->v;
    maxx = -32000;
    maxz = -32000;
    minx = 32000;
    minz = 32000;
    for (i = 4; i > 0; i--, v++) {
        x = v->x;
        if (maxx < x) {
            maxx = x;
        }
        z = v->z;
        if (maxz < z) {
            maxz = z;
        }
        if (x < minx) {
            minx = x;
        }
        if (z < minz) {
            minz = z;
        }
    }
    f->box.x0 = minx;
    f->box.z0 = minz;
    f->box.x1 = maxx;
    f->box.z1 = maxz;
    f->box.y0 = w->y0 - 100;
    f->box.y1 = w->y0 + 100;
}

void shuter_add_floors(shuter_work *work)
{
    hzd_floor *f;
    int i;

    f = work->floors;
    for (i = 1; i > 0; i--) {
        hzd_add_floor(work->hzd, f++);
    }
}

void shuter_remove_floors(shuter_work *work)
{
    hzd_floor *f;
    int i;

    f = work->floors;
    for (i = 1; i > 0; i--) {
        hzd_remove_floor(work->hzd, f++);
    }
}

void shuter_move(shuter_work *work)
{
    SVECTOR d;
    SVECTOR p;
    int y;

    p = work->pos;
    p.vy += work->lift;
    vec_sub(&p, &work->now, &d);
    work->now = p;
    work->walls[0].y0 += d.vy;
    work->walls[0].y1 += d.vy;
    work->walls[1].y0 += d.vy;
    work->walls[1].y1 += d.vy;
    if (work->lift > 750 && work->lift < 1250) {
        y = work->pos.vy + 1250;
    } else {
        y = work->pos.vy + work->lift;
    }
    work->floors[0].v[0].y = y;
    work->floors[0].v[1].y = y;
    work->floors[0].v[2].y = y;
    work->floors[0].v[3].y = y;
    work->floors[0].box.y0 = y;
    work->floors[0].box.y1 = y;
}

// A plain object (no motion) of model, in the maps in use.
void shuter_object(gm_object_full *obj, int model, int flags)
{
    mem_clear((char *)obj, sizeof(gm_object_full));
    obj->head.flags = flags;
    obj->head.map = GM_CurrentMap;
    obj->head.objs = stageobj_new(model, map_from_bits(GM_CurrentMap)->lights);
}
