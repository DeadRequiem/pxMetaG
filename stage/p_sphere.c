// Two spinning spheres (s08b and s08br) on parts 0 and 4 of an object, lit from the camera with a wobble, the first
// with two flickering arcs; *state sets their sizes (3 shrinks them and ends it). One at a time.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "chanl.h"
#include "object.h"
#include "geom.h"
#include "util.h"

typedef struct {
    actor head;
    gm_object_full obj[2];
    MATRIX light[2][2];                 // per sphere: the light directions, then their colours
    MATRIX *follow[2];
    SVECTOR pos[2];
    SVECTOR rot[2];
    int size[2];                        // 4096 = the model's own
    int goal[2];
    int time[2];
    int f2A8[2];                        // f2A8 to f2BC: not read in this file
    int f2B0[2];
    int f2B8;
    int f2BC;
    int *state;
    SVECTOR arc_rot[2];
    SVECTOR arc_end[2];
} p_sphere_work;

extern int GM_CurrentMap;
extern int map_shown;
extern int gv_frame_count;
// In each stage's data:
extern int p_sphere_exists;             // 1 while one lives (0 at first)
extern unsigned char p_sphere_model[];  // "nja_ball"
extern unsigned char p_sphere_texture[];        // "ballhlf"
extern char p_sphere_file[];            // "p_sphere.c"

// Units of no file:
void *plasma_l_new(SVECTOR *from, SVECTOR *to, int end);       // plasma_l.c's maker: an arc

void p_sphere_scale(p_sphere_work *work, gm_object_full *obj, int size)
{
    VECTOR v;

    v.vx = size;
    v.vy = size;
    v.vz = size;
    ScaleMatrix(&obj->head.objs->world, &v);
}

void p_sphere_act(p_sphere_work *work)
{
    SVECTOR v;
    gm_object_full *obj;
    SVECTOR *rot;
    int *size;
    int *goal;
    SVECTOR *pos;
    int i;
    int j;
    int s;
    int x;
    int y;
    int z;
    int rg;
    int blue;

    GM_CurrentMap = map_shown;
    obj = work->obj;
    pos = work->pos;
    rot = work->rot;
    size = work->size;
    goal = work->goal;
    if (*work->state != -1) {
        switch (*work->state) {
        case 0:
            break;
        case 1:
            *work->state = 0;
            work->size[0] = 2048;
            work->goal[0] = 4096;
            work->size[1] = 2048;
            work->goal[1] = 2048;
            break;
        case 2:
            *work->state = 0;
            work->size[0] = 4096;
            work->goal[0] = 2048;
            work->size[1] = 2048;
            work->goal[1] = 2048;
            break;
        case 3:
            *work->state = -1;
            work->goal[0] = 0;
            work->goal[1] = 0;
            break;
        }
    }
    for (i = 0; i < 2; i++, obj++, pos++, rot++, size++, goal++) {
        work->time[i]++;
        work->f2A8[i]++;
        pos->vx = work->follow[i]->t[0];
        pos->vy = work->follow[i]->t[1];
        pos->vz = work->follow[i]->t[2];
        rot->vx += 32;
        rot->vy += 123;
        rot->vz += 295;
        if (*size > *goal) {
            *size = *size * 31 / 32;
        } else {
            *size = *goal;
        }
        s = *size;
        if (*work->state == -1 && s < 500) {
            GV_DestroyActor(&work->head);
            return;
        }
        x = chanl_channels[1].eye.m[0][2];
        y = chanl_channels[1].eye.m[1][2];
        z = chanl_channels[1].eye.m[2][2];
        if (i == 0) {
            for (j = 0; j < 2; j++) {
                if ((gv_frame_count + j) % 2 == j) {
                    work->arc_rot[j].vx += (short)(rand_below(128) + 128);
                    work->arc_rot[j].vy += (short)(rand_below(128) + 128);
                    work->arc_rot[j].vz += (short)(rand_below(128) + 128);
                    v.vx = 0;
                    v.vy = 0;
                    v.vz = s * 1000 / 4096;
                    geom_place(pos, &work->arc_rot[j]);
                    geom_transform(&v, &v, 1);
                    plasma_l_new(&work->arc_end[j], &v, 2);
                    work->arc_end[j] = v;
                }
            }
        }
        geom_place(pos, rot);
        object_act(&obj->head);
        p_sphere_scale(work, obj, s);
        if (s > 4096) {
            s = 4096;
        }
        rg = s / 8;
        blue = s / 4;
        work->light[i][0].m[0][0] = x + rsin(work->time[i] * 64) / 8;
        work->light[i][0].m[0][1] = y + rsin(work->time[i] * 154) / 8;
        work->light[i][0].m[0][2] = z + rsin(work->time[i] * 334) / 8;
        work->light[i][1].m[0][0] = rg;
        work->light[i][1].m[1][0] = rg;
        work->light[i][1].m[2][0] = blue;
        work->light[i][0].m[1][0] = x + rsin(work->time[i] * 164) / 2;
        work->light[i][0].m[1][1] = y + rsin(work->time[i] * 254) / 2;
        work->light[i][0].m[1][2] = z + rsin(work->time[i] * 384) / 2;
        work->light[i][1].m[0][1] = rg;
        work->light[i][1].m[1][1] = rg;
        work->light[i][1].m[2][1] = blue;
        work->light[i][0].m[2][0] = x + rsin(work->time[i] * 264);
        work->light[i][0].m[2][1] = y + rsin(work->time[i] * 354);
        work->light[i][0].m[2][2] = z + rsin(work->time[i] * 434);
        work->light[i][1].m[0][2] = rg;
        work->light[i][1].m[1][2] = rg;
        work->light[i][1].m[2][2] = blue;
    }
}

void p_sphere_die(p_sphere_work *work)
{
    int i;

    for (i = 0; i < 2; i++) {
        GM_FreeObject(&work->obj[i].head);
    }
    p_sphere_exists = 0;
}

int p_sphere_init(p_sphere_work *work, gm_object *parent, int *state)
{
    gm_object_full *obj;
    SVECTOR *pos;
    SVECTOR *rot;
    int *size;
    dg_texture *tex;
    int i;
    int j;

    obj = work->obj;
    pos = work->pos;
    rot = work->rot;
    size = work->size;
    work->state = state;
    work->follow[0] = &parent->objs->parts[0].world;
    work->follow[1] = &parent->objs->parts[4].world;
    work->f2B8 = 0;
    work->f2BC = 8;
    for (i = 0; i < 2; i++, obj++, pos++, rot++, size++) {
        work->light[i][0].t[0] = 0;
        work->light[i][0].t[1] = 0;
        work->light[i][0].t[2] = 0;
        GM_InitObject(obj, name_code(p_sphere_model), 365, 0);
        GM_ConfigObjectJoint(&obj->head);
        GM_ConfigObjectLight(&obj->head, work->light[i]);
        pos->vx = work->follow[i]->t[0];
        pos->vy = work->follow[i]->t[1];
        pos->vz = work->follow[i]->t[2];
        rot->vx = rand_below(4096);
        rot->vy = rand_below(4096);
        rot->vz = rand_below(4096);
        *size = 128;
        work->time[i] = rand_below(4096);
        work->f2A8[i] = 0;
        work->f2B0[i] = 0;
        if (i == 0) {
            for (j = 0; j < 2; j++) {
                work->arc_rot[j].vx = rand_below(4096);
                work->arc_rot[j].vy = rand_below(4096);
                work->arc_rot[j].vz = rand_below(4096);
                work->arc_end[j] = *pos;
            }
        }
    }
    tex = text_get(name_code(p_sphere_texture));
    if (!tex) {
        return -1;
    }
    tex->tpage = (tex->tpage & ~0x60) | 0x20;
    return 0;
}

void *p_sphere_new(gm_object *parent, int *state)
{
    p_sphere_work *work;

    if (p_sphere_exists == 1) {
        return 0;
    }
    work = actor_new(4, sizeof(p_sphere_work));
    if (work) {
        p_sphere_exists = 1;
        actor_set_routines(&work->head, (actor_routine)p_sphere_act, (actor_routine)p_sphere_die, p_sphere_file);
        if (p_sphere_init(work, parent, state) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}
