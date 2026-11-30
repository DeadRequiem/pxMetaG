// A laser beam (s17a and s17ar; Metal Gear REX's, by the name): a band of see-through quads (texture 0xBFE8) from a
// followed matrix to 30000 ahead, its rows the last 8 frames' beams so that it trails; hidden its first 8 frames.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "dgobj.h"
#include "chanl.h"
#include "object.h"
#include "control.h"
#include "geom.h"
#include "prim.h"

typedef struct {
    actor head;
    int map;
    MATRIX *follow;
    SVECTOR start;                      // the matrix's place
    SVECTOR end;                        // 30000 ahead of it
    gm_object object;
    MATRIX light[2];
    int frame;                          // 0 to 7, back one each frame
    SVECTOR verts[144];                 // 16 rows of 9 points; each frame's row written again 8 rows on
    unsigned char faces[56][4];
    SVECTOR normals[8];
    unsigned char normal_idx[56][4];
    unsigned char uvs[56][8];
    short textures[56];
    int timer;
} mgrexlzr_work;

// In each stage's data:
extern dg_kmd mgrexlzr_kmd;             // one part: flags 0x403, 56 polygons, 72 points, 8 normals
extern char mgrexlzr_file[];            // "mgrexlzr.c"

void mgrexlzr_act(mgrexlzr_work *work);
void mgrexlzr_die(mgrexlzr_work *work);

// The model's arrays: quads joining each row's 9 points to the next row's, the texture spread over the band,
// normals round a circle, and every point at the matrix's place.
// Not built: kept as assembly until it matches (open-items.md).
void *mgrexlzr_new(MATRIX *follow)
{
    mgrexlzr_work *work;
    SVECTOR p0;
    unsigned char *p;
    unsigned char *r;
    unsigned char *s;
    short *t;
    SVECTOR *n;
    int a0;
    int a1;
    int b0;
    int b1;
    int v;
    int i;
    int j;
    int angle;
    int step;
    int map;

    work = actor_new(5, sizeof(mgrexlzr_work));
    if (!work) {
        return 0;
    }
    actor_set_routines(&work->head, (actor_routine)mgrexlzr_act, (actor_routine)mgrexlzr_die, mgrexlzr_file);
    work->timer = 8;
    work->follow = follow;
    work->map = GM_CurrentMap;
    mgrexlzr_kmd.parts[0].vertices = work->verts;
    mgrexlzr_kmd.parts[0].normals = work->normals;
    mgrexlzr_kmd.parts[0].normal_idx = (unsigned long *)work->normal_idx;
    mgrexlzr_kmd.parts[0].uvs = &work->uvs[0][0];
    mgrexlzr_kmd.parts[0].faces = &work->faces[0][0];
    mgrexlzr_kmd.parts[0].textures = (unsigned short *)work->textures;
    p = &work->faces[0][0];
    for (i = 0; i < 7; i++) {
        v = i * 9;
        for (j = 8; j > 0; j--) {
            *p++ = v;
            *p++ = v + 9;
            *p++ = v + 10;
            *p++ = v + 1;
            v++;
        }
    }
    geom_set_matrix(follow);
    memset(&p0, 0, sizeof(SVECTOR));
    geom_transform(&p0, &p0, 1);
    // verts[144] to verts[1]: the first lands past the array, on faces[0] and faces[1].
    for (i = 144; i > 0; i--) {
        work->verts[i] = p0;
    }
    t = work->textures;
    for (i = 56; i > 0; i--) {
        *t++ = 0xBFE8;
    }
    r = &work->uvs[0][0];
    a1 = 0;
    for (i = 0; i < 7; i++) {
        a0 = a1;
        a1 = 255 * (i + 1) / 7;
        b1 = 0;
        for (j = 0; j < 8;) {
            b0 = b1;
            j++;
            b1 = j * 255 / 8;
            r[0] = a0;
            r[1] = b0;
            r[2] = a1;
            r[3] = b0;
            r[4] = a1;
            r[5] = b1;
            r[6] = a0;
            r[7] = b1;
            r += 8;
        }
    }
    s = &work->normal_idx[0][0];
    for (i = 0; i < 7; i++) {
        for (j = 8; j > 0; j--) {
            *s++ = i;
            *s++ = i + 1;
            *s++ = i + 1;
            *s++ = i;
        }
    }
    n = work->normals;
    angle = 0;
    step = 128;
    for (i = 8; i > 0; i--) {
        n->vx = rcos(angle);
        n->vy = rsin(angle);
        angle += step;
        n++;
    }
    work->object.flags = 349;
    work->light[0].m[0][0] = 4096;
    work->light[1].m[0][0] = 2048;
    work->light[1].m[1][0] = 2048;
    work->light[1].m[2][0] = 2048;
    work->light[0].m[0][1] = 0;
    work->light[0].m[0][2] = 0;
    work->object.light = work->light;
    work->object.map = GM_CurrentMap;
    work->object.objs = dgobj_make(&mgrexlzr_kmd, work->object.flags, 0);
    chanl_queue_obj(work->object.objs);
    map = work->object.map;
    work->object.objs->groups = map;
    work->object.objs->world = prim_identity;
    work->object.objs->light = work->light;
    work->object.objs->parts[0].ot_offset = 1000;
    work->object.objs->flags |= 0x80;
    return work;
}

void mgrexlzr_act(mgrexlzr_work *work)
{
    MATRIX m;
    SVECTOR v;
    SVECTOR *pt;
    SVECTOR *row;
    int dx;
    int dy;
    int dz;
    int i;

    if (--work->timer < 0) {
        work->object.objs->flags &= ~0x80;
    }
    geom_set_matrix(work->follow);
    memset(&work->start, 0, sizeof(SVECTOR));
    geom_transform(&work->start, &work->start, 1);
    geom_set_matrix(work->follow);
    memset(&v, 0, sizeof(SVECTOR));
    v.vz = 30000;
    geom_move(&v);
    ReadRotMatrix(&m);
    memset(&work->end, 0, sizeof(SVECTOR));
    geom_transform(&work->end, &work->end, 1);
    geom_set_matrix(work->follow);
    work->frame = (work->frame + 7) & 7;
    row = &work->verts[work->frame * 9];
    ((dg_kmd *)work->object.objs->model)->parts[0].vertices = row;
    pt = (SVECTOR *)0x1F800000;         // the scratchpad
    dx = (work->start.vx - work->end.vx) / 8;
    dy = (work->start.vy - work->end.vy) / 8;
    dz = (work->start.vz - work->end.vz) / 8;
    *pt = work->end;
    for (i = 9; i > 0; i--) {
        row[0] = *pt;
        row[72] = *pt;
        row++;
        pt->vx += dx;
        pt->vy += dy;
        pt->vz += dz;
    }
}

void mgrexlzr_die(mgrexlzr_work *work)
{
    GM_FreeObject(&work->object);
}
