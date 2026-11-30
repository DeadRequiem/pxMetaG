// Cape: a coat ("oce_skirt1") hung from a followed place and turn, four strands of seven points 30 apart that swing
// while nothing touches them and are pushed back off the body when they reach it.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "prim.h"
#include "chanl.h"
#include "pad.h"
#include "util.h"

typedef struct {
    actor head;
    dg_prim *prim;
    pad_state *pads;
    SVECTOR verts[96];
    SVECTOR anchors[4];
    SVECTOR points[4][7];
    SVECTOR left[4][7];
    SVECTOR right[4][7];
    SVECTOR mesh[5][7];
    int vx[4][7];
    int vz[4][7];
    SVECTOR *pos;
    SVECTOR *rot;
    int phase[4];
    int unknown_7F8[4];
    CVECTOR lit[5][7];
    CVECTOR shade[5][7];
    // One strand's, remade each step. Each array's [7] is the next one's [0], written as a zero end; pushz's is
    // touched.
    int dx[7];
    int dy[7];
    int dz[7];
    int nx[7];
    int ny[7];
    int nz[7];
    int loadx[7];
    int loadz[7];
    int fx[7];
    int fz[7];
    int pushx[7];
    int pushz[7];
    int touched;
    MATRIX *light;
    MATRIX *colour;
    SVECTOR centre;
} cape_work;

extern int GM_CurrentMap;
// In each stage's data:
extern unsigned char cape_texture[];    // "oce_skirt1"
extern char cape_file[];                // "cape.c"

void cape_set_anchors(cape_work *work)
{
    int i;
    int half;

    for (i = 0; i < 4; i++) {
        work->anchors[i].vx = -300;
        work->anchors[i].vy = -300;
    }
    half = 2;
    for (i = 0; i < half; i++) {
        work->anchors[i].vz = ((half - i) * 2 - 1) * 20;
    }
    for (i = 0; i < half; i++) {
        work->anchors[i + half].vz = -(i * 2 + 1) * 20;
    }
}

void cape_place(cape_work *work)
{
    SVECTOR rot;
    MATRIX m;
    SVECTOR base;
    int i;

    rot.vx = work->rot->vx;
    rot.vy = work->rot->vy - 1024;
    rot.vz = work->rot->vz;
    base.vx = -300;
    base.vy = -300;
    base.vz = 0;
    RotMatrix(&rot, &m);
    for (i = 0; i < 4; i++) {
        ApplyMatrixSV(&m, &work->anchors[i], &work->points[i][0]);
        ApplyMatrixSV(&m, &base, &work->centre);
        work->points[i][0].vx += work->pos->vx;
        work->points[i][0].vy += work->pos->vy;
        work->points[i][0].vz += work->pos->vz;
        work->centre.vx += work->pos->vx;
        work->centre.vy += work->pos->vy;
        work->centre.vz += work->pos->vz;
    }
}

void cape_hang(cape_work *work)
{
    int s;
    int j;

    for (s = 0; s < 4; s++) {
        for (j = 1; j < 7; j++) {
            work->points[s][j].vx = work->points[s][j - 1].vx;
            work->points[s][j].vy = work->points[s][j - 1].vy - 30;
            work->points[s][j].vz = work->points[s][j - 1].vz;
            work->vx[s][j] = 0;
            work->vz[s][j] = 0;
        }
    }
}

void cape_sides(cape_work *work)
{
    int s;
    int j;
    int offz;
    int offx;
    int swing;
    int cs;
    int oy;

    offz = rcos(work->rot->vy - 1024) * 20 >> 12;
    offx = rsin(work->rot->vy - 1024) * 20 >> 12;
    for (s = 0; s < 4; s++) {
        work->left[s][0].vx = work->points[s][0].vx + offx;
        work->right[s][0].vx = work->points[s][0].vx - offx;
        work->left[s][0].vy = work->points[s][0].vy;
        work->right[s][0].vy = work->points[s][0].vy;
        work->left[s][0].vz = work->points[s][0].vz + offz;
        work->right[s][0].vz = work->points[s][0].vz - offz;
        for (j = 1; j < 7; j++) {
            swing = j * (rsin(work->phase[s] + j * 64) << 6) >> 12;
            cs = rcos(swing);
            oy = rsin(swing) * 20 >> 12;
            work->left[s][j].vy = work->points[s][j].vy + oy;
            work->right[s][j].vy = work->points[s][j].vy - oy;
            work->left[s][j].vx = work->points[s][j].vx + (offx * cs >> 12);
            work->right[s][j].vx = work->points[s][j].vx - (offx * cs >> 12);
            work->left[s][j].vz = work->points[s][j].vz + (offz * cs >> 12);
            work->right[s][j].vz = work->points[s][j].vz - (offz * cs >> 12);
        }
        if (work->phase[s] == 4096) {
            work->phase[s] = 0;
        }
    }
}

void cape_mesh(cape_work *work)
{
    int j;
    int s;

    for (j = 0; j < 7; j++) {
        work->mesh[0][j].vx = work->left[0][j].vx;
        work->mesh[0][j].vy = work->left[0][j].vy;
        work->mesh[0][j].vz = work->left[0][j].vz;
        work->mesh[4][j].vx = work->right[3][j].vx;
        work->mesh[4][j].vy = work->right[3][j].vy;
        work->mesh[4][j].vz = work->right[3][j].vz;
        for (s = 1; s < 4; s++) {
            work->mesh[s][j].vx = (work->right[s - 1][j].vx + work->left[s][j].vx) / 2;
            work->mesh[s][j].vy = (work->right[s - 1][j].vy + work->left[s][j].vy) / 2;
            work->mesh[s][j].vz = (work->right[s - 1][j].vz + work->left[s][j].vz) / 2;
        }
    }
}

void cape_light(cape_work *work)
{
    VECTOR a;
    VECTOR b;
    VECTOR n;
    SVECTOR ns;
    CVECTOR c;
    int s;
    int j;

    SetLightMatrix(work->light);
    SetColorMatrix(work->colour);
    for (s = 0; s < 4; s++) {
        for (j = 1; j < 7; j++) {
            a.vx = work->mesh[s][j - 1].vx / 2 - work->mesh[s + 1][j - 1].vx / 2;
            a.vy = work->mesh[s][j - 1].vy / 2 - work->mesh[s + 1][j - 1].vy / 2;
            a.vz = work->mesh[s][j - 1].vz / 2 - work->mesh[s + 1][j - 1].vz / 2;
            b.vx = work->mesh[s + 1][j].vx / 2 - work->mesh[s + 1][j - 1].vx / 2;
            b.vy = work->mesh[s + 1][j].vy / 2 - work->mesh[s + 1][j - 1].vy / 2;
            b.vz = work->mesh[s + 1][j].vz / 2 - work->mesh[s + 1][j - 1].vz / 2;
            OuterProduct0(&a, &b, &n);
            VectorNormalS(&n, &ns);
            c.r = 128;
            c.g = 128;
            c.b = 128;
            NormalColorCol(&ns, &c, &work->lit[s + 1][j]);
        }
    }
    work->shade[0][0].r = work->lit[1][1].r;
    work->shade[0][0].g = work->lit[1][1].g;
    work->shade[0][0].b = work->lit[1][1].b;
    for (j = 1; j < 6; j++) {
        work->shade[0][j].r = (work->lit[1][j].r + work->lit[1][j + 1].r) >> 1;
        work->shade[0][j].g = (work->lit[1][j].g + work->lit[1][j + 1].g) >> 1;
        work->shade[0][j].b = (work->lit[1][j].b + work->lit[1][j + 1].b) >> 1;
    }
    work->shade[0][6].r = work->lit[1][6].r;
    work->shade[0][6].g = work->lit[1][6].g;
    work->shade[0][6].b = work->lit[1][6].b;
    for (s = 1; s < 4; s++) {
        work->shade[s][0].r = (work->lit[s][1].r + work->lit[s + 1][1].r) >> 1;
        work->shade[s][0].g = (work->lit[s][1].g + work->lit[s + 1][1].g) >> 1;
        work->shade[s][0].b = (work->lit[s][1].b + work->lit[s + 1][1].b) >> 1;
        for (j = 1; j < 6; j++) {
            work->shade[s][j].r = (work->lit[s][j].r + work->lit[s][j + 1].r + work->lit[s + 1][j].r +
                                   work->lit[s + 1][j + 1].r) / 4;
            work->shade[s][j].g = (work->lit[s][j].g + work->lit[s][j + 1].g + work->lit[s + 1][j].g +
                                   work->lit[s + 1][j + 1].g) / 4;
            work->shade[s][j].b = (work->lit[s][j].b + work->lit[s][j + 1].b + work->lit[s + 1][j].b +
                                   work->lit[s + 1][j + 1].b) / 4;
        }
        work->shade[s][6].r = (work->lit[s][6].r + work->lit[s + 1][6].r) >> 1;
        work->shade[s][6].g = (work->lit[s][6].g + work->lit[s + 1][6].g) >> 1;
        work->shade[s][6].b = (work->lit[s][6].b + work->lit[s + 1][6].b) >> 1;
    }
    work->shade[4][0].r = work->lit[4][1].r;
    work->shade[4][0].g = work->lit[4][1].g;
    work->shade[4][0].b = work->lit[4][1].b;
    for (j = 1; j < 6; j++) {
        work->shade[4][j].r = (work->lit[4][j].r + work->lit[4][j + 1].r) >> 1;
        work->shade[4][j].g = (work->lit[4][j].g + work->lit[4][j + 1].g) >> 1;
        work->shade[4][j].b = (work->lit[4][j].b + work->lit[4][j + 1].b) >> 1;
    }
    work->shade[4][6].r = work->lit[4][6].r;
    work->shade[4][6].g = work->lit[4][6].g;
    work->shade[4][6].b = work->lit[4][6].b;
}

// The mesh drawn four times as far from the centre as it is kept.
void cape_packs(cape_work *work)
{
    POLY_GT4 *p0;
    POLY_GT4 *p1;
    int k;
    int s;
    int j;

    p0 = (POLY_GT4 *)work->prim->packs[0];
    p1 = (POLY_GT4 *)work->prim->packs[1];
    k = 0;
    for (s = 0; s < 4; s++) {
        for (j = 1; j < 7; j++) {
            work->verts[k].vx = work->centre.vx + (work->mesh[s][j - 1].vx - work->centre.vx) * 4;
            work->verts[k].vy = work->centre.vy + (work->mesh[s][j - 1].vy - work->centre.vy) * 4;
            work->verts[k].vz = work->centre.vz + (work->mesh[s][j - 1].vz - work->centre.vz) * 4;
            k++;
            p0->r0 = work->shade[s][j - 1].r;
            p0->g0 = work->shade[s][j - 1].g;
            p0->b0 = work->shade[s][j - 1].b;
            p1->r0 = work->shade[s][j - 1].r;
            p1->g0 = work->shade[s][j - 1].g;
            p1->b0 = work->shade[s][j - 1].b;
            work->verts[k].vx = work->centre.vx + (work->mesh[s + 1][j - 1].vx - work->centre.vx) * 4;
            work->verts[k].vy = work->centre.vy + (work->mesh[s + 1][j - 1].vy - work->centre.vy) * 4;
            work->verts[k].vz = work->centre.vz + (work->mesh[s + 1][j - 1].vz - work->centre.vz) * 4;
            k++;
            p0->r1 = work->shade[s + 1][j - 1].r;
            p0->g1 = work->shade[s + 1][j - 1].g;
            p0->b1 = work->shade[s + 1][j - 1].b;
            p1->r1 = work->shade[s + 1][j - 1].r;
            p1->g1 = work->shade[s + 1][j - 1].g;
            p1->b1 = work->shade[s + 1][j - 1].b;
            work->verts[k].vx = work->centre.vx + (work->mesh[s][j].vx - work->centre.vx) * 4;
            work->verts[k].vy = work->centre.vy + (work->mesh[s][j].vy - work->centre.vy) * 4;
            work->verts[k].vz = work->centre.vz + (work->mesh[s][j].vz - work->centre.vz) * 4;
            k++;
            p0->r2 = work->shade[s][j].r;
            p0->g2 = work->shade[s][j].g;
            p0->b2 = work->shade[s][j].b;
            p1->r2 = work->shade[s][j].r;
            p1->g2 = work->shade[s][j].g;
            p1->b2 = work->shade[s][j].b;
            work->verts[k].vx = work->centre.vx + (work->mesh[s + 1][j].vx - work->centre.vx) * 4;
            work->verts[k].vy = work->centre.vy + (work->mesh[s + 1][j].vy - work->centre.vy) * 4;
            work->verts[k].vz = work->centre.vz + (work->mesh[s + 1][j].vz - work->centre.vz) * 4;
            k++;
            p0->r3 = work->shade[s + 1][j].r;
            p0->g3 = work->shade[s + 1][j].g;
            p0->b3 = work->shade[s + 1][j].b;
            p1->r3 = work->shade[s + 1][j].r;
            p1->g3 = work->shade[s + 1][j].g;
            p1->b3 = work->shade[s + 1][j].b;
            p0++;
            p1++;
        }
    }
}

// Each strand: links pulled by their slope and slowed by their speed, moved, pushed out to 300 behind the place
// along its facing, and set back to 30 long; then the sides, straight if a point was pushed, else swinging.
void cape_step(cape_work *work)
{
    int s;
    int j;
    int c;
    int sn;
    int c20;
    int sn20;
    int offx;
    int offz;
    int vx;
    int depth;
    int ax;
    int az;
    int dx;
    int dy;
    int dz;
    int len;
    int mx;
    int my;
    int mz;
    int swing;
    int cs;
    int ox;
    int oy;
    int gain;
    int i;
    int num;
    int pull;
    int vz;

    c = rcos(work->rot->vy - 1024);
    sn = rsin(work->rot->vy - 1024);
    sn20 = sn * 20;
    offx = sn20 >> 12;
    c20 = c * 20;
    offz = c20 >> 12;
    for (s = 0; s < 4; s++) {
        for (j = 1; j < 7; j++) {
            work->dx[j] = work->points[s][j - 1].vx - work->points[s][j].vx;
            work->dy[j] = work->points[s][j - 1].vy - work->points[s][j].vy;
            work->dz[j] = work->points[s][j - 1].vz - work->points[s][j].vz;
            work->nx[j] = (work->dx[j] << 12) / 30;
            work->ny[j] = (work->dy[j] << 12) / 30;
            work->nz[j] = (work->dz[j] << 12) / 30;
            pull = work->dy[j] * 3;
            vx = work->vx[s][j];
            gain = 3;
            work->fx[j] = ((pull * gain) << 12) / 80 - ((abs(vx) * vx) >> 12) * 30 / 100;
            vz = work->vz[s][j];
            work->fz[j] = -(((abs(vz) * vz) >> 12) * 30 / 100);
        }
        work->fx[7] = 0;
        work->fz[7] = 0;
        work->pushx[7] = 0;
        work->pushz[7] = 0;
        for (j = 1; j < 7; j++) {
            work->pushx[j] = work->fx[j] + work->fx[j + 1] - work->nx[j] * 10;
            work->pushz[j] = work->fz[j] + work->fz[j + 1] - work->nz[j] * 10;
        }
        work->loadx[7] = 0;
        work->loadz[7] = 0;
        for (j = 0; j < 6; j++) {
            i = 6 - j;
            dx = abs(work->ny[i]) * 10;
            work->loadx[i] = work->loadx[i + 1] + dx;
            work->loadz[i] = work->loadz[i + 1] + dx;
        }
        for (j = 1; j < 7; j++) {
            ax = 0;
            num = work->pushx[j] << 12;
            if (work->loadx[j]) {
                ax = num / work->loadx[j];
            }
            az = 0;
            num = work->pushz[j] << 12;
            if (work->loadz[j]) {
                az = num / work->loadz[j];
            }
            work->vx[s][j] += ax;
            work->vz[s][j] += az;
            work->points[s][j].vx -= work->vx[s][j] * work->ny[j] >> 24;
            work->points[s][j].vy += work->vx[s][j] * work->nx[j] >> 24;
            work->points[s][j].vz -= work->vz[s][j] * work->ny[j] >> 24;
            work->points[s][j].vy += work->vz[s][j] * work->nz[j] >> 24;
            depth = ((c * (work->points[s][j].vx - work->pos->vx) -
                      sn * (work->points[s][j].vz - work->pos->vz)) >> 12) + 300;
            if (depth > 0) {
                work->points[s][j].vx -= depth * c >> 12;
                work->points[s][j].vz += depth * sn >> 12;
                work->vx[s][j] = 0;
                work->vz[s][j] = 0;
                work->touched = 1;
            }
            dx = work->points[s][j].vx - work->points[s][j - 1].vx;
            dy = work->points[s][j].vy - work->points[s][j - 1].vy;
            dz = work->points[s][j].vz - work->points[s][j - 1].vz;
            len = SquareRoot0(dx * dx + dy * dy + dz * dz);
            if (len) {
                mx = dx * 30 / len;
                my = dy * 30 / len;
                mz = dz * 30 / len;
            } else {
                mx = 0;
                my = 0;
                mz = 0;
            }
            work->points[s][j].vx = work->points[s][j - 1].vx + mx;
            work->points[s][j].vy = work->points[s][j - 1].vy + my;
            work->points[s][j].vz = work->points[s][j - 1].vz + mz;
        }
        work->left[s][0].vx = work->points[s][0].vx + offx;
        work->right[s][0].vx = work->points[s][0].vx - offx;
        work->left[s][0].vy = work->points[s][0].vy;
        work->right[s][0].vy = work->points[s][0].vy;
        work->left[s][0].vz = work->points[s][0].vz + offz;
        work->right[s][0].vz = work->points[s][0].vz - offz;
        for (j = 1; j < 7; j++) {
            if (work->touched) {
                work->left[s][j].vx = work->points[s][j].vx + offx;
                work->right[s][j].vx = work->points[s][j].vx - offx;
                work->left[s][j].vy = work->points[s][j].vy;
                work->right[s][j].vy = work->points[s][j].vy;
                work->left[s][j].vz = work->points[s][j].vz + offz;
                work->right[s][j].vz = work->points[s][j].vz - offz;
                work->phase[s] = 0;
            } else {
                swing = (j << 7) * rsin(work->phase[s] + j * 128) >> 12;
                ox = sn20 * rcos(swing) >> 24;
                oy = rsin(swing) * 20 >> 12;
                cs = rcos(swing);
                work->left[s][j].vx = work->points[s][j].vx + ox;
                work->right[s][j].vx = work->points[s][j].vx - ox;
                work->left[s][j].vy = work->points[s][j].vy + oy;
                work->right[s][j].vy = work->points[s][j].vy - oy;
                work->left[s][j].vz = work->points[s][j].vz + (c20 * cs >> 24);
                work->right[s][j].vz = work->points[s][j].vz - (c20 * cs >> 24);
                work->phase[s] += 5;
            }
        }
    }
}

void cape_act(cape_work *work)
{
    work->touched = 0;
    cape_place(work);
    cape_step(work);
    cape_mesh(work);
    cape_light(work);
    cape_packs(work);
}

void cape_die(cape_work *work)
{
    dg_prim *prim;

    prim = work->prim;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
}

static __inline__ dg_prim *cape_get_prim(int flags, int n, int chanl, SVECTOR *v, void *extra)
{
    dg_prim *prim;

    prim = prim_make(flags, n, chanl, v, extra);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    return prim;
}

int cape_init(cape_work *work, SVECTOR *pos, SVECTOR *rot, MATRIX *light, MATRIX *colour)
{
    dg_prim *prim;
    dg_texture *tex;
    POLY_GT4 *p0;
    POLY_GT4 *p1;
    int i;
    int u;
    int v;
    int w;
    int h;

    work->pos = pos;
    work->rot = rot;
    work->light = light;
    work->pads = pads;
    work->colour = colour;
    prim = cape_get_prim(20, 24, 0, work->verts, 0);
    work->prim = prim;
    p0 = (POLY_GT4 *)prim->packs[0];
    p1 = (POLY_GT4 *)prim->packs[1];
    tex = text_get(name_code(cape_texture));
    for (i = 0; i < 24; i++) {
        SetPolyGT4(p0);
        SetPolyGT4(p1);
        u = tex->u;
        w = tex->w;
        v = tex->v;
        h = tex->h;
        p0->u0 = u;
        p0->v0 = v;
        p0->u1 = u + w + 1;
        p0->v1 = v;
        p0->u2 = u;
        p0->v2 = v + h + 1;
        p0->u3 = u + w + 1;
        p0->v3 = v + h + 1;
        p0->tpage = tex->tpage;
        p0->clut = tex->clut;
        u = tex->u;
        w = tex->w;
        v = tex->v;
        h = tex->h;
        p1->u0 = u;
        p1->v0 = v;
        p1->u1 = u + w + 1;
        p1->v1 = v;
        p1->u2 = u;
        p1->v2 = v + h + 1;
        p1->u3 = u + w + 1;
        p1->v3 = v + h + 1;
        p1->tpage = tex->tpage;
        p1->clut = tex->clut;
        setRGB0(p0, 128, 128, 128);
        setRGB1(p0, 128, 128, 128);
        setRGB2(p0, 128, 128, 128);
        setRGB3(p0, 128, 128, 128);
        p0++;
        setRGB0(p1, 128, 128, 128);
        setRGB1(p1, 128, 128, 128);
        setRGB2(p1, 128, 128, 128);
        setRGB3(p1, 128, 128, 128);
        p1++;
    }
    work->touched = 0;
    for (i = 0; i < 4; i++) {
        work->phase[i] = 0;
        work->unknown_7F8[i] = 5;
    }
    cape_set_anchors(work);
    cape_place(work);
    cape_hang(work);
    cape_sides(work);
    cape_mesh(work);
    cape_light(work);
    cape_packs(work);
    return 0;
}

void *cape_new(SVECTOR *pos, SVECTOR *rot, MATRIX *light, MATRIX *colour)
{
    cape_work *work;

    work = actor_new(5, sizeof(cape_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)cape_act, (actor_routine)cape_die, cape_file);
        if (cape_init(work, pos, rot, light, colour) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}
