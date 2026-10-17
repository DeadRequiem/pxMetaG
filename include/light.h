#ifndef LIGHT_H
#define LIGHT_H

#include "sdk.h"

typedef struct {
    SVECTOR pos;
    unsigned short radius;              // strength 3072 at this distance, 0 at twice it (light_point_dir)
    unsigned short range;               // searched within this on each axis
    unsigned char r, g, b, pad;
} dg_light;

typedef struct {
    short r, g, b;
} light_rgb;

extern light_rgb light_ambient;
// Colour words for unlit polygons: code 0x3C (+ semi-transparent for code2) with half the ambient's complement.
extern long light_ambient_code;
extern long light_ambient_code2;

void light_init(void);
void light_set_ambient(int r, int g, int b);
void light_set_dir(int x, int y, int z);
void light_set_color(int r, int g, int b);
void light_clear_fixed(void);
void light_add_fixed(dg_light *lights, int n);
void light_clear_frame(void);
int light_add(SVECTOR *pos, int radius, int range);
void light_point_dir(VECTOR *v, int radius, SVECTOR *out);
int light_get_matrix(SVECTOR *pos, MATRIX *out);
int DG_GetLightMatrix2(SVECTOR *pos, MATRIX *out);

#endif
