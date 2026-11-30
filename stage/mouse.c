// Rats running a route of the map's collision file; shot, they tumble, blink and vanish or start again.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "prim.h"
#include "object.h"
#include "target.h"
#include "control.h"
#include "map.h"
#include "hzd.h"
#include "light.h"
#include "blood.h"
#include "geom.h"
#include "sound.h"
#include "gamed.h"
#include "gcl.h"
#include "util.h"

typedef struct {
    target *target;
    gm_object_full obj;
    MATRIX light[2];
    int has_target;
    int from;
    int to;
    int frames;                         // of this turn or leg
    int turn_left;
    SVECTOR start;
    SVECTOR end;
    SVECTOR step;
    SVECTOR rot;
    char unknown_15C[8];
    SVECTOR pos;
    SVECTOR face;
    int turn_y;
    int turn_x;
    int state;
    int sub;
    int time;
} mouse_rat;

typedef struct {
    actor head;
    int n_points;
    int n;
    int spread;
    int frames;
    int revive;
    SVECTOR points[32];
    int kinds[32];                      // a leg from the point strays in: 0 x and z, 1 x, 2 z
    int route;
    int cur;
    int map;
    int unknown_1C0;
    int name;
    int unknown_1C8[2];
    int grey;
    int scale;
    int proc;
    int squeak;
    mouse_rat rats[1];                  // n of them
} mouse_work;

typedef struct {
    short x, z, y, pad;
} mouse_point;

// An entry of the collision file, read as a route.
typedef struct {
    short n;
    short unknown_2;
    mouse_point *points;
} mouse_route;

extern int GM_CurrentMap;
// In each stage's data:
extern unsigned char mouse_model[];     // "mouse"
extern char mouse_file[];               // "mouse.c"

// obj's matrix scaled by the work's scale on every axis.
void mouse_scale(mouse_work *work, gm_object *obj)
{
    VECTOR v;

    v.vx = work->scale;
    v.vy = work->scale;
    v.vz = work->scale;
    ScaleMatrix(&obj->objs->world, &v);
}

// rot faces from a towards b.
void mouse_face(SVECTOR *a, SVECTOR *b, SVECTOR *rot)
{
    SVECTOR d;
    int y;

    vec_sub(b, a, &d);
    rot->vy = ratan2(d.vx, d.vz) & 0xFFF;
    y = d.vy;
    d.vy = 0;
    rot->vx = (ratan2(vec_length(&d), y) & 0xFFF) - 1024;
    rot->vz = 0;
}

// The script's next vectors into out, while there are any; how many.
int mouse_parse_vectors(unsigned char *opt, SVECTOR *out)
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

void mouse_turn(mouse_work *work)
{
    mouse_rat *rat;
    SVECTOR rot;
    short d;

    rat = &work->rats[work->cur];
    switch (rat->sub) {
    case 0:
        mouse_face(&rat->start, &rat->end, &rot);
        rat->turn_left = 8;
        rat->frames = rat->turn_left + rand_below(16);
        if (rat->frames == 0) {
            rat->frames = 1;
        }
        rat->time = 0;
        rat->sub = 1;
        d = (rot.vy - rat->rot.vy) & 0xFFF;
        if (d > 2048) {
            d |= 0xF000;
        }
        rat->turn_y = d / rat->frames;
        d = (rot.vx - rat->rot.vx) & 0xFFF;
        if (d > 2048) {
            d |= 0xF000;
        }
        rat->turn_x = d / rat->frames;
    case 1:
        if (--rat->turn_left > 0) {
            rat->rot.vy += rat->turn_y;
            rat->rot.vx += rat->turn_x;
            rat->face = rat->rot;
        }
        if (rat->time >= rat->frames) {
            rat->state = 1;
            rat->sub = 0;
        }
        break;
    case 7:
        rat->state = 0;
        rat->sub = 0;
        rat->obj.head.objs->flags &= ~0x80;
        break;
    }
}

void mouse_run(mouse_work *work)
{
    mouse_rat *rat;
    SVECTOR *end;
    SVECTOR *start;
    SVECTOR next;
    int r;

    rat = &work->rats[work->cur];
    end = &rat->end;
    start = &rat->start;
    switch (rat->sub) {
    case 0:
        if (rat->obj.head.objs->on_screen == 2 && rand_below(2) == 0 && (gamed_flags & 3)) {
            if (work->squeak) {
                sound_play_at(&rat->pos, 190);
            } else {
                sound_play_at(&rat->pos, 29);
            }
        }
        rat->frames = work->frames + rand_around(16);
        if (rat->frames == 0) {
            rat->frames = 1;
        }
        rat->time = 0;
        rat->sub = 2;
        switch (work->kinds[rat->from]) {
        case 0:
            r = rand_around(4096) % work->spread;
            rat->step.vx = (end->vx - start->vx + r) / rat->frames;
            rat->step.vy = (end->vy - start->vy) / rat->frames;
            r = rand_around(4096) % work->spread;
            rat->step.vz = (end->vz - start->vz + r) / rat->frames;
            break;
        case 1:
            r = rand_around(4096) % work->spread;
            rat->step.vx = (end->vx - start->vx + r) / rat->frames;
            rat->step.vy = (end->vy - start->vy) / rat->frames;
            rat->step.vz = (end->vz - start->vz) / rat->frames;
            break;
        case 2:
            rat->step.vx = (end->vx - start->vx) / rat->frames;
            rat->step.vy = (end->vy - start->vy) / rat->frames;
            r = rand_around(4096) % work->spread;
            rat->step.vz = (end->vz - start->vz + r) / rat->frames;
            break;
        }
        next.vx = rat->pos.vx + rat->step.vx;
        next.vy = rat->pos.vy + rat->step.vy;
        next.vz = rat->pos.vz + rat->step.vz;
        mouse_face(&rat->pos, &next, &rat->face);
    case 2:
        if (rat->time >= rat->frames) {
            rat->state = 2;
            rat->sub = 0;
            break;
        }
        rat->pos.vx += rat->step.vx;
        rat->pos.vy += rat->step.vy;
        rat->pos.vz += rat->step.vz;
        rat->rot = rat->face;
        switch (rat->time % 4) {
        case 0:
            rat->rot.vy -= 128;
            break;
        case 2:
            rat->rot.vy += 128;
            break;
        }
        break;
    }
}

void mouse_next(mouse_work *work)
{
    mouse_rat *rat;

    rat = &work->rats[work->cur];
    if (rat->sub == 0 || rat->sub == 3) {
        rat->time = 0;
        rat->state = 0;
        rat->sub = 0;
        rat->from = rat->to;
        rat->to++;
        if (rat->to >= work->n_points) {
            rat->to = 0;
        }
        rat->start.vx = rat->pos.vx;
        rat->start.vy = rat->pos.vy;
        rat->start.vz = rat->pos.vz;
        rat->end.vx = work->points[rat->to].vx;
        rat->end.vy = work->points[rat->to].vy;
        rat->end.vz = work->points[rat->to].vz;
    }
}

void mouse_shot(mouse_work *work)
{
    mouse_rat *rat;
    MATRIX m;
    SVECTOR d;
    int y;
    int drop;

    rat = &work->rats[work->cur];
    switch (rat->sub) {
    case 0:
        if (work->squeak) {
            sound_play_with(0, 127, 191);
        } else if (var_link[6] != 18075) {
            sound_play_with(0, 127, 176);
        }
        rat->sub = 4;
        rat->time = 0;
        rat->rot.vx -= rand_around(4096);
        rat->rot.vy -= rand_around(4096);
        rat->rot.vz -= rand_around(4096);
        RotMatrixYXZ_gte(&rat->rot, &m);
        m.t[0] = rat->pos.vx;
        m.t[1] = rat->pos.vy;
        m.t[2] = rat->pos.vz;
        if (work->proc != -1) {
            GCL_ExecProc(work->proc, 0);
        }
    case 4:
        rat->rot.vx -= rand_around(256);
        rat->rot.vy -= rand_around(256);
        rat->rot.vz -= rand_around(256);
        RotMatrixYXZ_gte(&rat->rot, &m);
        drop = (rat->time - 8) * 8;
        m.t[0] = rat->pos.vx;
        rat->pos.vy = m.t[1] = rat->pos.vy - drop;
        m.t[2] = rat->pos.vz;
        if (rat->time >= 16) {
            rat->sub = 5;
            rat->time = 0;
        }
        break;
    case 5:
        if (rat->time % 4 >= 2) {
            rat->obj.head.objs->flags |= 0x80;
        } else {
            rat->obj.head.objs->flags &= ~0x80;
        }
        if (rat->time >= 64) {
            rat->sub = 6;
            rat->time = 0;
        }
        break;
    case 6:
        rat->obj.head.objs->flags |= 0x80;
        if (!work->revive) {
            rat->has_target = 0;
            GM_FreeTarget(rat->target);
            break;
        }
        if (rat->time >= 100) {
            rat->state = 0;
            rat->sub = 7;
            rat->target->damaged &= ~4;
            rat->from = 0;
            rat->time = 0;
            rat->to = 1;
            rat->start.vx = work->points[rat->from].vx;
            rat->start.vy = work->points[rat->from].vy;
            rat->start.vz = work->points[rat->from].vz;
            rat->pos.vx = rat->start.vx;
            rat->pos.vy = rat->start.vy;
            rat->pos.vz = rat->start.vz;
            rat->end.vx = work->points[rat->to].vx;
            rat->end.vy = work->points[rat->to].vy;
            rat->end.vz = work->points[rat->to].vz;
            vec_sub(&rat->end, &rat->start, &d);
            rat->rot.vy = rat->face.vy = ratan2(d.vx, d.vz) & 0xFFF;
            y = d.vy;
            d.vy = 0;
            rat->rot.vx = rat->face.vx = ratan2(vec_length(&d), y) & 0xFFF;
            rat->face.vx -= 1024;
            if (rat->face.vx < 0) {
                rat->face.vx += 4096;
            }
            rat->face.vz = 0;
            rat->rot.vz = 0;
            GM_MoveTarget(rat->target, &rat->pos);
        }
        break;
    }
}

void mouse_state(mouse_work *work)
{
    int i;

    i = work->cur;
    work->rats[i].time++;
    switch (work->rats[i].state) {
    case 0:
        mouse_turn(work);
        break;
    case 1:
        mouse_run(work);
        break;
    case 2:
        mouse_next(work);
        break;
    case 3:
        mouse_shot(work);
        break;
    }
}

void mouse_act(mouse_work *work)
{
    mouse_rat *rat;
    target *t;
    gm_object *obj;
    MATRIX m;
    SVECTOR pos;
    int i;

    GM_CurrentMap = work->map;
    rat = work->rats;
    for (i = 0; i < work->n; i++, rat++) {
        if (rat->has_target == 1) {
            t = rat->target;
            pos = rat->pos;
            GM_MoveTarget(t, &pos);
            if ((t->damaged & 4) && rat->state != 3) {
                rat->state = 3;
                rat->sub = 0;
                m = prim_identity;
                m.t[0] = pos.vx;
                m.t[1] = pos.vy;
                m.t[2] = pos.vz;
                blood_new(&m, 1);
            }
        }
        geom_place(&pos, &rat->rot);
        obj = &rat->obj.head;
        rat->obj.head.objs->flags &= ~0x80;
        object_act(obj);
        if (work->grey) {
            rat->obj.head.objs->light->t[0] = 64;
            rat->obj.head.objs->light->t[1] = 64;
            rat->obj.head.objs->light->t[2] = 64;
            rat->obj.head.objs->flags |= 0x100;
        } else {
            rat->obj.head.objs->flags &= ~0x100;
        }
        mouse_scale(work, obj);
        if (var_link[15] == 6) {
            obj->objs->flags |= 0x100;
            DG_GetLightMatrix2(&pos, rat->light);
        }
        work->cur = i;
        mouse_state(work);
    }
}

int mouse_init(mouse_work *work, int name, int map)
{
    unsigned char *opt;
    map_record *rec;
    mouse_route *route;
    mouse_point *p;
    mouse_rat *rat;
    target *t;
    SVECTOR *a;
    SVECTOR *b;
    SVECTOR d;
    SVECTOR size;
    int x;
    int z;
    int i;

    work->name = name;
    opt = GCL_GetOption('r');
    if (opt) {
        work->spread = parse_int(opt);
        if (work->spread <= 0) {
            work->spread = 1;
        }
    } else {
        work->spread = 1;
    }
    opt = GCL_GetOption('l');
    if (opt) {
        work->frames = parse_int(opt) + 1;
    }
    opt = GCL_GetOption('d');
    if (opt) {
        work->revive = parse_int(opt);
    }
    opt = GCL_GetOption('v');
    if (opt) {
        work->n_points = mouse_parse_vectors(opt, work->points);
    } else {
        work->n_points = 0;
    }
    opt = GCL_GetOption('w');
    if (opt) {
        work->grey = parse_int(opt);
    } else {
        work->grey = 0;
    }
    opt = GCL_GetOption('s');
    if (opt) {
        work->scale = parse_int(opt);
        if (work->scale > 24576) {
            work->scale = 24576;
        }
    } else {
        work->scale = 4096;
    }
    rec = map_from_bits(work->map);
    opt = GCL_GetOption('n');
    if (opt) {
        work->route = parse_int(opt);
    } else {
        work->route = 0;
    }
    if (rec->hzd->hzm->n_entries < work->route + 1) {
        work->route = 0;
    }
    route = (mouse_route *)&rec->hzd->hzm->entries[work->route];
    work->n_points = route->n;
    if (work->n_points <= 0) {
        return -1;
    }
    if (work->n_points >= 32) {
        return -1;
    }
    p = route->points;
    for (i = 0; i < work->n_points; i++) {
        work->points[i].vx = p->x;
        work->points[i].vy = p->y;
        work->points[i].vz = p->z;
        p++;
    }
    for (i = 0; i < work->n; i++) {
        rat = &work->rats[i];
        rat->from = 0;
        rat->state = 0;
        rat->sub = 0;
        rat->time = 0;
        rat->to = 1;
        rat->start.vx = work->points[rat->from].vx;
        rat->start.vy = work->points[rat->from].vy;
        rat->start.vz = work->points[rat->from].vz;
        rat->pos.vx = rat->start.vx;
        rat->pos.vy = rat->start.vy;
        rat->pos.vz = rat->start.vz;
        rat->end.vx = work->points[rat->to].vx;
        rat->end.vy = work->points[rat->to].vy;
        rat->end.vz = work->points[rat->to].vz;
        vec_sub(&rat->end, &rat->start, &d);
        rat->face.vy = ratan2(d.vx, d.vz) & 0xFFF;
        rat->target = t = target_alloc();
        if (t) {
            rat->has_target = 1;
            size.vx = work->scale * 100 / 4096;
            size.vy = work->scale * 100 / 4096;
            size.vz = work->scale * 100 / 4096;
            target_set(t, 21, 2, &size);
        } else {
            rat->has_target = 0;
        }
    }
    for (i = 0; i < work->n_points; i++) {
        work->kinds[i] = 0;
        if (i == work->n_points - 2) {
            b = &work->points[i + 1];
            a = &work->points[0];
        } else if (i == work->n_points - 1) {
            b = &work->points[0];
            a = &work->points[1];
        } else {
            b = &work->points[i + 1];
            a = &work->points[i + 2];
        }
        if (a->vy != b->vy) {
            x = a->vx - b->vx;
            x = x < 0 ? -x : x;
            z = a->vz - b->vz;
            z = z < 0 ? -z : z;
            if (x < z) {
                work->kinds[i] = 1;
            } else {
                work->kinds[i] = 2;
            }
        }
        b = &work->points[i];
        if (i == work->n_points - 1) {
            a = &work->points[0];
        } else {
            a = &work->points[i + 1];
        }
        if (a->vy != b->vy) {
            x = a->vx - b->vx;
            x = x < 0 ? -x : x;
            z = a->vz - b->vz;
            z = z < 0 ? -z : z;
            if (x < z) {
                work->kinds[i] = 1;
            } else {
                work->kinds[i] = 2;
            }
        }
    }
    opt = GCL_GetOption('k');
    if (opt) {
        work->proc = parse_int(opt);
    } else {
        work->proc = -1;
    }
    if (GCL_GetOption('h')) {
        work->squeak = 1;
    } else {
        work->squeak = 0;
    }
    return 0;
}

int mouse_init_objects(mouse_work *work, int name, int map)
{
    mouse_rat *rat;
    int i;

    work->map = map;
    for (i = 0; i < work->n; i++) {
        rat = &work->rats[i];
        GM_InitObject(&rat->obj, name_code(mouse_model), 621, 0);
        GM_ConfigObjectJoint(&rat->obj.head);
        GM_ConfigObjectLight(&rat->obj.head, rat->light);
    }
    return 0;
}

void mouse_die(mouse_work *work)
{
    int i;

    for (i = 0; i < work->n; i++) {
        GM_FreeObject(&work->rats[i].obj.head);
        if (work->rats[i].has_target) {
            GM_FreeTarget(work->rats[i].target);
        }
    }
}

void *mouse_new(int name, int map)
{
    mouse_work *work;
    unsigned char *opt;
    int n;

    opt = GCL_GetOption('m');
    if (opt) {
        n = parse_int(opt);
        if (n > 16) {
            n = 16;
        }
    } else {
        n = 1;
    }
    work = actor_new(4, sizeof(mouse_work) - sizeof(mouse_rat) + n * sizeof(mouse_rat));
    if (work) {
        work->n = n;
        actor_set_routines(&work->head, (actor_routine)mouse_act, (actor_routine)mouse_die, mouse_file);
        if (mouse_init_objects(work, name, map) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        mouse_init(work, name, map);
    }
    return work;
}
