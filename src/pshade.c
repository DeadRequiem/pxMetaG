// An object's colours from its lights: for each vertex the two point lights in range of it, and from them,
// the main light and the part's turn, a colour for each corner of each polygon (the GTE's NCS), written to
// the colour words of the object's packets.

#include "sdk.h"
#include "dg.h"
#include "error.h"
#include "gte.h"
#include "light.h"
#include "mem.h"
#include "opack.h"
#include "pshade.h"

extern MATRIX light_matrix;             // light.c's
extern MATRIX light_colors;             // light.c's

// The vertices from the 43rd on (the first 42 are kept in the scratchpad, 0x1F800000).
pshade_vertex pshade_buffer[84];

// For each vertex, put where the GTE's matrix takes it: the directions and colours of the first two lights in
// range, the colours of those not found 0.
void pshade_vertex_lights(SVECTOR *verts, int n, pshade_vertex *out, dg_light *lights, int n_lights)
{
    dg_light *l;
    VECTOR d, v;
    int i, k, left, range, radius;

    for (i = n - 1; i >= 0; verts++, out++, i--) {
        gte_ldv0(verts);
        gte_rt();
        gte_stlvnl0(&v.vx);
        gte_stlvnl1(&v.vy);
        gte_stlvnl2(&v.vz);
        l = lights;
        left = 2;
        for (k = n_lights; k > 0; k--, l++) {
            range = l->range;
            d.vx = v.vx - l->pos.vx;
            if (d.vx < -range || range < d.vx) {
                continue;
            }
            d.vy = v.vy - l->pos.vy;
            if (d.vy < -range || range < d.vy) {
                continue;
            }
            d.vz = v.vz - l->pos.vz;
            if (d.vz < -range || range < d.vz) {
                continue;
            }
            radius = l->radius;
            if (--left == 0) {
                light_point_dir(&d, radius, &out->dir[1]);
                *(long *)&out->r1 = *(long *)&l->r;
                break;
            }
            light_point_dir(&d, radius, &out->dir[0]);
            *(long *)&out->r0 = *(long *)&l->r;
        }
        switch (left) {
        case 2:
            *(long *)&out->r0 = 0;
        case 1:
            *(long *)&out->r1 = 0;
        }
    }
}

// The lights of a model's vertices: the first 42 in the scratchpad, the rest in pshade_buffer.
void pshade_model_lights(dg_model *m, dg_light *lights, int n_lights)
{
    SVECTOR *verts;
    pshade_vertex *out;
    unsigned int n;

    n = m->n_vertices;
    verts = m->vertices;
    out = (pshade_vertex *)0x1F800000;
    if (n > 42) {
        pshade_vertex_lights(verts, 42, out, lights, n_lights);
        verts += 42;
        n -= 42;
        out = pshade_buffer;
    }
    pshade_vertex_lights(verts, n, out, lights, n_lights);
}

// A model without lighting (flag 4): the same colour word for each corner of each polygon (half see-through
// with flag 2). Returns where the next model's colours go.
long *pshade_unlit(dg_model *m, long *out)
{
    long code;
    int k;

    code = 0x3C808080;
    if (m->flags & 2) {
        code = 0x3E808080;
    }
    for (k = m->n_polys * 4; k > 0; k--) {
        *out++ = code;
    }
    return out;
}

// A lit model: each corner's colour from its normal, the main light and its vertex's two lights, turned by
// the part's matrix. Returns where the next model's colours go.
long *pshade_lit(dg_model *m, long *out, MATRIX *world)
{
    MATRIX lm, lc, r;
    pshade_vertex *p;
    unsigned char *faces, *normals;
    SVECTOR *nv;
    long *code;
    int k;
    unsigned int v;

    *(SVECTOR *)&lm.m[0][0] = *(SVECTOR *)&light_matrix.m[0][0];
    lc.m[0][0] = light_colors.m[0][0];
    lc.m[1][0] = light_colors.m[1][0];
    lc.m[2][0] = light_colors.m[2][0];
    code = &light_ambient_code;
    if (m->flags & 2) {
        code = &light_ambient_code2;
    }
    gte_ldrgb(code);
    faces = m->faces;
    normals = (unsigned char *)m->normal_idx;
    nv = m->normals;
    for (k = m->n_polys * 4; k > 0; k--) {
        v = *faces;
        if (v < 42) {
            p = &((pshade_vertex *)0x1F800000)[v];
        } else {
            p = &pshade_buffer[v - 42];
        }
        *(SVECTOR *)&lm.m[1][0] = p->dir[0];
        *(SVECTOR *)&lm.m[2][0] = p->dir[1];
        gte_SetRotMatrix(&lm);
        gte_ldclmv(&world->m[0][0]);
        gte_rtir();
        gte_stclmv(&r.m[0][0]);
        gte_ldclmv(&world->m[0][1]);
        gte_rtir();
        gte_stclmv(&r.m[0][1]);
        gte_ldclmv(&world->m[0][2]);
        gte_rtir();
        gte_stclmv(&r.m[0][2]);
        gte_SetLightMatrix(&r);
        lc.m[0][1] = p->r0 << 4;
        lc.m[1][1] = p->g0 << 4;
        lc.m[2][1] = p->b0 << 4;
        lc.m[0][2] = p->r1 << 4;
        lc.m[1][2] = p->g1 << 4;
        lc.m[2][2] = p->b1 << 4;
        gte_SetColorMatrix(&lc);
        gte_ldv0(&nv[*normals++]);
        gte_ncs();
        gte_strgb(out);
        out++;
        faces++;
    }
    return out;
}

// The bytes of colour words a model file's polygons need (four words each).
int pshade_size(dg_kmd *kmd)
{
    dg_model *m;
    int n, total;

    total = 0;
    for (n = kmd->n_parts, m = kmd->parts; n > 0; m++, n--) {
        total += m->n_polys;
    }
    return total * 16;
}

// An object shaded from the lights given: its colour words made (once) and filled part by part, then copied
// into its packets. Returns 0, or -1 if there is no room.
int pshade_obj(dg_obj *obj, dg_light *lights, int n_lights)
{
    dg_kmd *kmd;
    dg_part *part;
    dg_model *model;
    long *colors;
    MATRIX saved;
    int n;

    kmd = (dg_kmd *)obj->model;
    if (!kmd) {
        assertion_failed("pshade.c", 263);
    }
    colors = (long *)obj->parts[0].colors;
    if (!colors) {
        colors = mem_alloc_area2(pshade_size(kmd));
        if (!colors) {
            return -1;
        }
    }
    gte_ReadRotMatrix(&saved);
    for (n = kmd->n_parts, part = obj->parts; n > 0; n--, part++) {
        part->colors = (unsigned long *)colors;
        model = part->model;
        gte_SetRotMatrix(&obj->world);
        gte_SetTransMatrix(&obj->world);
        pshade_model_lights(model, lights, n_lights);
        if (model->flags & 4) {
            colors = pshade_unlit(model, colors);
        } else {
            colors = pshade_lit(model, colors, &obj->world);
        }
    }
    for (n = obj->n_parts, part = obj->parts; n > 0; part++, n--) {
        if (part->packs[0]) {
            opack_set_colors(part, 0);
        }
        if (part->packs[1]) {
            opack_set_colors(part, 1);
        }
    }
    gte_SetRotMatrix(&saved);
    gte_SetTransMatrix(&saved);
    return 0;
}

// An object's colour words freed (all its parts share the first part's).
void pshade_free(dg_obj *obj)
{
    if (obj->parts[0].colors) {
        mem_free_area2((char *)obj->parts[0].colors);
        obj->parts[0].colors = 0;
    }
}
