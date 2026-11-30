// A searchlight's beam: a model of 7 by 7 points made in the work, spread round a followed matrix's z axis from its
// place down to a floor height, size across (in angle); shown only while the camera is above the floor.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "dgobj.h"
#include "chanl.h"
#include "object.h"
#include "control.h"
#include "prim.h"
#include "lit_mdl.h"

typedef struct {
    actor head;
    int map;
    gm_object object;
    MATRIX light[2];
    MATRIX world;
    MATRIX *follow;
    int floor;
    int height;                         // the followed matrix's above the floor
    int size;
    int step_too;                       // size / 6 as step; not read here or by searchli.c's code
    int step;                           // size / 6: the angle between rows and between columns
    int pitch;                          // the z axis's, from below, plus 1024
    int yaw;
    dg_kmd kmd;                         // lit_mdl_kmd, its arrays pointed here
    SVECTOR verts[49];
    unsigned char faces[36][4];
    SVECTOR normals[7];                 // the template's 6 used
    unsigned char normal_idx[36][4];
    unsigned char uvs[36][8];
    unsigned short textures[36];
} lit_mdl_work;

extern SVECTOR zero_vector;
// In each stage's data:
extern dg_kmd lit_mdl_kmd;              // one part: flags 0x403, 36 polygons, 49 points, 6 normals
extern char lit_mdl_file[];             // "lit_mdl.c"

void lit_mdl_build(lit_mdl_work *work, SVECTOR *unused);

// The points: row i at the pitch less 3 steps plus i steps, as far along z as the height reaches at that angle;
// column j turned the same way across. The first column's scales are kept in the scratchpad.
void lit_mdl_shape(lit_mdl_work *work)
{
    long *scale;
    SVECTOR *row;
    SVECTOR *v;
    int step;
    int height;
    int a;
    int s;
    int c;
    int d;
    int i;
    int j;

    row = work->verts;
    scale = (long *)getScratchAddr(0);
    step = work->step;
    height = work->height;
    a = work->pitch - step * 3;
    for (i = 7; i > 0; i--) {
        v = row;
        s = rsin(a);
        c = rcos(a);
        if (c != 0) {
            d = *scale = 0x1000000 / c;
        } else {
            *scale = 0x1000000;
            d = 0x1000000;
        }
        d = (height * s >> 12) * d >> 12;
        for (j = 7; j > 0; j--) {
            v->vz = d;
            v++;
        }
        a += step;
        row += 7;
        scale++;
    }
    row = work->verts;
    step = work->step;
    height = work->height;
    a = -(step * 6) / 2;
    for (i = 7; i > 0; i--) {
        d = height * rsin(a) / rcos(a);
        scale = (long *)getScratchAddr(0);
        v = row;
        for (j = 7; j > 0; j--) {
            v->vx = d * *scale >> 12;
            scale++;
            v += 7;
        }
        a += step;
        row++;
    }
    work->kmd.parts[0].box[1] = 0;
    work->kmd.parts[0].box[4] = 1;
    work->kmd.parts[0].box[2] = work->verts[0].vz;
    work->kmd.parts[0].box[5] = work->verts[42].vz;
    work->kmd.parts[0].box[0] = work->verts[42].vx;
    work->kmd.parts[0].box[3] = work->verts[48].vx;
}

void lit_mdl_act(lit_mdl_work *work)
{
    int x;
    int y;
    int z;
    int yaw;

    GM_CurrentMap = work->map;
    work->world = prim_identity;
    x = work->follow->m[0][2];
    z = work->follow->m[2][2];
    y = work->follow->m[1][2];
    yaw = ratan2(x, z);
    work->yaw = yaw;
    work->pitch = ratan2(y, SquareRoot0(x * x + z * z)) + 1024;
    RotMatrixY(yaw, &work->world);
    work->world.t[0] = work->follow->t[0];
    work->world.t[1] = work->floor;
    work->world.t[2] = work->follow->t[2];
    work->height = work->follow->t[1] - work->floor;
    if (!actor_pause_mask) {
        lit_mdl_shape(work);
    }
    if (chanl_channels[1].eye.t[1] > work->floor) {
        work->object.objs->flags &= ~0x80;
    } else {
        work->object.objs->flags |= 0x80;
    }
}

void lit_mdl_die(lit_mdl_work *work)
{
    GM_FreeObject(&work->object);
}

int lit_mdl_init(lit_mdl_work *work, MATRIX *follow, int floor, int size, int ot_offset)
{
    dg_obj *obj;
    int map;

    work->kmd = lit_mdl_kmd;
    lit_mdl_build(work, &zero_vector);
    work->object.flags = 349;
    work->object.light = work->light;
    work->object.map = GM_CurrentMap;
    obj = dgobj_make(&work->kmd, work->object.flags, 0);
    work->object.objs = obj;
    chanl_queue_obj(obj);
    map = work->object.map;
    work->object.objs->groups = map;
    work->object.objs->follow = &work->world;
    work->object.objs->light = work->light;
    work->object.objs->parts[0].ot_offset = ot_offset;
    work->map = GM_CurrentMap;
    work->world = prim_identity;
    work->height = 1;
    work->follow = follow;
    work->floor = floor;
    work->size = size;
    work->step = work->step_too = size / 6;
    return 0;
}

void *lit_mdl_new(MATRIX *follow, int floor, int size, int ot_offset)
{
    lit_mdl_work *work;

    work = actor_new(7, sizeof(lit_mdl_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)lit_mdl_act, (actor_routine)lit_mdl_die, lit_mdl_file);
        if (lit_mdl_init(work, follow, floor, size, ot_offset) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}

void lit_mdl_set_size(void *p, int size)
{
    lit_mdl_work *work = p;

    work->size = size;
    work->step = work->step_too = size / 6;
}

// The model's arrays: quads joining each row's points to the next row's, all with texture 0x59FC spread over the
// whole, normals and normal indices 0; the light's colour (56, 71, 47) and no light from any way.
void lit_mdl_build(lit_mdl_work *work, SVECTOR *unused)
{
    dg_model *m;
    unsigned char *p;
    unsigned char *q;
    SVECTOR *v;
    SVECTOR *n;
    unsigned short *t;
    int u0, u1, v0, v1;
    int k;
    int i;
    int j;
    unsigned short tex;

    m = &work->kmd.parts[0];
    m->vertices = work->verts;
    m->faces = work->faces[0];
    m->normals = work->normals;
    m->normal_idx = (unsigned long *)work->normal_idx;
    m->uvs = work->uvs[0];
    m->textures = work->textures;
    p = work->faces[0];
    for (i = 0; i < 6; i++) {
        k = i * 7;
        for (j = 6; j > 0; j--) {
            *p++ = k;
            *p++ = k + 7;
            *p++ = k + 8;
            *p++ = k + 1;
            k++;
        }
    }
    v = work->verts;
    for (j = 49; j > 0; j--) {
        ((long *)v)[0] = 0;
        ((long *)v)[1] = 0;
        v++;
    }
    tex = 0x59FC;
    text_get(tex);
    t = work->textures;
    for (j = 36; j > 0; j--) {
        *t++ = tex;
    }
    q = work->uvs[0];
    u1 = 0;
    for (i = 0; i < 6; i++) {
        u0 = u1;
        u1 = (i + 1) * 255 / 6;
        u1 *= 2;
        if (u1 > 255) {
            u1 = 511 - u1;
        }
        v1 = 0;
        for (j = 0; j < 6; j++) {
            v0 = v1;
            v1 = (j + 1) * 255 / 6;
            v1 *= 2;
            if (v1 > 255) {
                v1 = 511 - v1;
            }
            q[0] = u0;
            q[1] = v0;
            q[2] = u1;
            q[3] = v0;
            q[4] = u1;
            q[5] = v1;
            q[6] = u0;
            q[7] = v1;
            q += 8;
        }
    }
    p = work->normal_idx[0];
    for (i = 0; i < 6; i++) {
        for (j = 6; j > 0; j--) {
            *p++ = 0;
            *p++ = 0;
            *p++ = 0;
            *p++ = 0;
        }
    }
    n = work->normals;
    for (j = 6; j > 0; j--) {
        n->vx = 0;
        n->vy = 0;
        n++;
    }
    work->light[0].t[0] = 56;
    work->light[0].t[1] = 71;
    work->light[0].m[0][0] = 0;
    work->light[0].m[0][1] = 0;
    work->light[0].m[0][2] = 0;
    work->light[1].m[0][0] = 0;
    work->light[1].m[1][0] = 0;
    work->light[1].m[2][0] = 0;
    work->light[0].t[2] = 47;
}
