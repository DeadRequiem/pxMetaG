#ifndef PSHADE_H
#define PSHADE_H

#include "sdk.h"
#include "dg.h"
#include "light.h"

// A vertex's two point lights: their directions (light_point_dir) and colours (a dg_light's r, g, b), 0 for a
// light not found (24 bytes).
typedef struct {
    SVECTOR dir[2];
    unsigned char r0, g0, b0, pad0;
    unsigned char r1, g1, b1, pad1;
} pshade_vertex;

void pshade_vertex_lights(SVECTOR *verts, int n, pshade_vertex *out, dg_light *lights, int n_lights);
void pshade_model_lights(dg_model *m, dg_light *lights, int n_lights);
long *pshade_unlit(dg_model *m, long *out);
long *pshade_lit(dg_model *m, long *out, MATRIX *world);
int pshade_size(dg_kmd *kmd);
int pshade_obj(dg_obj *obj, dg_light *lights, int n_lights);
void pshade_free(dg_obj *obj);

#endif
