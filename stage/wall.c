// Wall: a model the script places, one of three kinds or any model, shown on "go in" and hidden on "come out";
// with 'g' it is lit while GM_GameStatus bit 3 is set.
#include "sdk.h"
#include "actor.h"
#include "message.h"
#include "dg.h"
#include "object.h"
#include "control.h"
#include "map.h"
#include "geom.h"
#include "light.h"
#include "opack.h"
#include "gcl.h"
#include "util.h"

typedef struct {
    actor head;
    gm_object_full object;
    MATRIX light[2];                    // while lit
    SVECTOR pos;
    int name;
    int shown;
    short lights;                       // lit while GM_GameStatus bit 3 is set
    short lit;
} wall_work;

extern int GM_GameStatus;
extern SVECTOR zero_vector;
// In each stage's data:
extern char wall_die_text[];                // "destroy\n"
extern unsigned char wall_model0[];         // "box_01"
extern unsigned char wall_model1[];         // "dbx1"
extern unsigned char wall_model2[];         // "dbx2"
extern char wall_file[];                    // "wall.c"

void wall_messages(wall_work *work)
{
    message *msg;

    if (message_receive(work->name, &msg)) {
        if (msg->data[0] == 0xD5CC) {           // "come out"
            work->shown = 0;
        } else if (msg->data[0] == 0x0DD2) {    // "go in"
            work->shown = 1;
        }
    }
}

void wall_show(wall_work *work)
{
    if (work->shown) {
        work->object.head.objs->flags &= ~0x80;
    } else {
        work->object.head.objs->flags |= 0x80;
    }
}

void wall_part_colors(dg_obj *obj)
{
    dg_part *part;
    int n;

    part = obj->parts;
    for (n = obj->n_parts; n > 0; n--) {
        if (part->packs[0]) {
            opack_set_colors(part, 0);
        }
        if (part->packs[1]) {
            opack_set_colors(part, 1);
        }
        part++;
    }
}

void wall_light(wall_work *work)
{
    if (work->lights) {
        if (GM_GameStatus & 8) {
            if (!work->lit) {
                work->object.head.flags = 861;
                work->object.head.objs->flags = 861;
                DG_GetLightMatrix2(&work->pos, work->light);
                GM_ConfigObjectLight(&work->object.head, work->light);
                work->lit = 1;
            }
        } else if (work->lit) {
            work->object.head.flags = 599;
            work->object.head.objs->flags = 599;
            wall_part_colors(work->object.head.objs);
            work->lit = 0;
        }
    }
}

void wall_act(wall_work *work)
{
    wall_messages(work);
    wall_show(work);
    wall_light(work);
    if (GM_CheckMessage(work, work->name, 0x3223)) {     // "kill"
        GV_DestroyActor(&work->head);
    }
}

void wall_die(wall_work *work)
{
    printf(wall_die_text);
    work->object.head.objs->flags = 87;
    GM_FreeObject(&work->object.head);
}

// model 0 to 2: one of the three kinds; else a model's code.
int wall_init(wall_work *work, SVECTOR *pos, SVECTOR *dir, int model, int where)
{
    gm_object_full *obj;
    int code;
    SVECTOR p;
    VECTOR scale;

    p = *pos;
    switch (model) {
    case 0:
        code = name_code(wall_model0);
        scale.vx = 8192;
        scale.vy = 16384;
        scale.vz = 8192;
        p.vy += 200;
        break;
    case 1:
        code = name_code(wall_model1);
        scale.vx = 4096;
        scale.vy = 4096;
        scale.vz = 4096;
        break;
    case 2:
        code = name_code(wall_model2);
        scale.vx = 4096;
        scale.vy = 4096;
        scale.vz = 4096;
        break;
    default:
        code = model;
        scale.vx = 4096;
        scale.vy = 4096;
        scale.vz = 4096;
        break;
    }
    GM_CurrentMap = where;
    obj = &work->object;
    if (!work->lights) {
        GM_InitObject(obj, code, 87, where);
    } else {
        GM_InitObject(obj, code, 861, where);
    }
    GM_ConfigObjectJoint(&obj->head);
    work->pos = p;
    geom_place(&p, dir);
    geom_read_matrix(&work->object.head.objs->world);
    ScaleMatrix(&work->object.head.objs->world, &scale);
    map_reshade_obj(obj->head.objs);
    work->shown = 1;
    work->lit = 1;
    return 0;
}

// Nothing calls it. It passes wall_init only three of its five arguments.
void *wall_new(SVECTOR *pos, SVECTOR *dir)
{
    wall_work *work;

    work = actor_new(5, sizeof(wall_work));
    if (work) {
        actor_set_routines(&work->head, 0, (actor_routine)wall_die, wall_file);
        if (((int (*)())wall_init)(work, pos, dir) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}

void *wall_new_script(int name, int where)
{
    wall_work *work;
    unsigned char *p;
    int model;
    SVECTOR pos;
    SVECTOR dir;

    work = actor_new(5, sizeof(wall_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)wall_act, (actor_routine)wall_die, wall_file);
        if ((p = GCL_GetOption('t'))) {
            model = parse_int(p);
        } else {
            model = 0;
        }
        if ((p = GCL_GetOption('m'))) {
            model = parse_int(p);
        }
        if ((p = GCL_GetOption('p'))) {
            parse_vector(p, (short *)&pos);
        } else {
            pos = zero_vector;
        }
        if ((p = GCL_GetOption('d'))) {
            parse_vector(p, (short *)&dir);
        } else {
            dir = zero_vector;
        }
        if ((p = GCL_GetOption('g'))) {
            work->lights = parse_int(p);
        } else {
            work->lights = 0;
        }
        if (wall_init(work, &pos, &dir, model, where) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        work->name = name;
    }
    return work;
}
