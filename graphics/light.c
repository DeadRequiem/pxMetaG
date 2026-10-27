// Lighting: ambient + one directional main light, and point lights (fixed sets other files register + up to 8
// added per frame). light_get_matrix builds the GTE light/colour matrices for a point from the main light and
// the two nearest point lights in range.
#include "sdk.h"
#include "gvd.h"
#include "light.h"
#include "error.h"
#include "gte.h"

typedef struct {
    int n;
    dg_light lights[8];
} dg_light_set;

typedef struct {
    int n;
    dg_light *lights;
} dg_light_fixed;

extern int GM_GameStatus;

typedef struct {
    long w[5];
} light_rows;                           // 3x3 of a MATRIX with its padding, copied as one

light_rgb light_ambient = {0, 0, 0};
long light_ambient_code = 0x3C808080;
long light_ambient_code2 = 0x3E808080;

MATRIX light_matrix = {{{0, 0, 4096}, {0, 0, 0}, {0, 0, 0}}, {0, 0, 0}}; // row 0: main light direction

// Column 0: the main light's colour.
MATRIX light_colors = {{{4096, 4096, 4096}, {4096, 4096, 4096}, {4096, 4096, 4096}}, {0, 0, 0}};

// Only the first 7 are filled: the 8th, always empty, ends light_get_matrix's walk.
dg_light_fixed light_fixed[8];
// By frame parity: lights added this frame are seen by light_get_matrix next frame.
dg_light_set light_frames[2];

void light_init(void)
{
    light_clear_fixed();
    light_frames[0].n = 0;
    light_frames[1].n = 0;
    light_set_ambient(0, 0, 0);
}

void light_set_ambient(int r, int g, int b)
{
    if (!(r < 256)) {
        assertion_failed("light.c", 182);
    }
    if (!(g < 256)) {
        assertion_failed("light.c", 183);
    }
    if (!(b < 256)) {
        assertion_failed("light.c", 184);
    }
    light_ambient.r = r;
    light_ambient.g = g;
    light_ambient.b = b;
    gte_SetBackColor(r, g, b);
    r = ((256 - r) >> 1) & 0xFF;
    g = ((256 - g) << 7) & 0xFF00;
    b = ((256 - b) << 15) & 0xFF0000;
    light_ambient_code = 0x3C000000 | r | g | b;
    light_ambient_code2 = light_ambient_code | 0x02000000;
}

void light_set_dir(int x, int y, int z)
{
    VECTOR v, n;

    v.vx = x;
    v.vy = y;
    v.vz = z;
    VectorNormal(&v, &n);
    light_matrix.m[0][0] = n.vx;
    light_matrix.m[0][1] = n.vy;
    light_matrix.m[0][2] = n.vz;
}

void light_set_color(int r, int g, int b)
{
    light_colors.m[0][0] = r << 4;
    light_colors.m[1][0] = g << 4;
    light_colors.m[2][0] = b << 4;
}

void light_clear_fixed(void)
{
    dg_light_fixed *f;
    int i;

    f = light_fixed;
    i = 8;
    while (i > 0) {
        i--;
        f->n = 0;
        f->lights = 0;
        f++;
    }
}

void light_add_fixed(dg_light *lights, int n)
{
    dg_light_fixed *f;
    int i;

    f = light_fixed;
    for (i = 7; i > 0; i--, f++) {
        if (f->lights == lights) {
            return;
        }
        if (f->n == 0) {
            f->n = n;
            f->lights = lights;
            return;
        }
    }
}

void light_clear_frame(void)
{
    light_frames[gv_frame_count & 1].n = 0;
}

// White. -1 when this frame's 8 are used.
int light_add(SVECTOR *pos, int radius, int range)
{
    dg_light_set *s;
    dg_light *l;

    s = &light_frames[gv_frame_count & 1];
    if (s->n >= 8) {
        return -1;
    }
    l = &s->lights[s->n++];
    l->pos = *pos;
    l->radius = radius;
    l->range = range;
    *(long *)&l->r = 0xFFFFFF;
    return 0;
}

// v: point -> light. Length 3072 * (2r - d) / r, not capped: 6144 at the light, 3072 at r, 0 from 2r on.
void light_point_dir(VECTOR *v, int radius, SVECTOR *out)
{
    VECTOR sq;
    int len, k;

    Square0(v, &sq);
    len = SquareRoot0(sq.vx + sq.vy + sq.vz);
    if (len == 0) {
        len = 1;
    }
    k = radius * 2 - len;
    if (k < 0) {
        k = 0;
    }
    out->vx = v->vx * 3072 / len * k / radius;
    out->vy = v->vy * 3072 / len * k / radius;
    out->vz = v->vz * 3072 / len * k / radius;
}

// out[0] light matrix (row 0 main light, rows 1-2 point lights), out[1] colour matrix. Returns how many
// point lights were found (0-2).
int light_get_matrix(SVECTOR *pos, MATRIX *out)
{
    dg_light_set *set;
    dg_light_fixed *f;
    dg_light *l;
    short *dir, *col;
    VECTOR d;
    int count, n, left, range;

    *(light_rows *)&out[0] = *(light_rows *)&light_matrix;
    *(light_rows *)&out[1] = *(light_rows *)&light_colors;
    dir = &out[0].m[1][0];
    col = &out[1].m[0][1];
    f = light_fixed;
    left = 2;
    set = &light_frames[~gv_frame_count & 1];
    l = set->lights;
    count = set->n;
    for (;;) {
        for (n = count; n > 0; n--, l++) {
            range = l->range;
            d.vx = pos->vx - l->pos.vx;
            if (d.vx < -range || range < d.vx) {
                continue;
            }
            d.vy = pos->vy - l->pos.vy;
            if (d.vy < -range || range < d.vy) {
                continue;
            }
            d.vz = pos->vz - l->pos.vz;
            if (d.vz < -range || range < d.vz) {
                continue;
            }
            light_point_dir(&d, l->radius, (SVECTOR *)dir);
            dir += 3;
            col[0] = l->r << 4;
            col[3] = l->g << 4;
            col[6] = l->b << 4;
            col++;
            if (--left == 0) {
                goto done;
            }
        }
        if ((count = f->n) == 0) {
            break;
        }
        l = f->lights;
        f++;
    }
done:
    return 2 - left;
}

void light_unused(char *p, int v)
{
    *(int *)(p + 52) = v;
}

// Ambient colour goes in out[0]'s translation. While GM_GameStatus bit 3 (same bit bound.c marks cluts
// with): no lights, fixed colour (130, 104, 80).
int DG_GetLightMatrix2(SVECTOR *pos, MATRIX *out)
{
    int n;

    n = 2;
    if (GM_GameStatus & 8) {
        ((long *)&out[1])[0] = 0;
        ((long *)&out[1])[1] = 0;
        ((long *)&out[1])[2] = 0;
        ((long *)&out[1])[3] = 0;
        ((long *)&out[1])[4] = 0;
        out[0].t[0] = 130;
        out[0].t[1] = 104;
        out[0].t[2] = 80;
    } else {
        n = light_get_matrix(pos, out);
        out[0].t[0] = light_ambient.r;
        out[0].t[1] = light_ambient.g;
        out[0].t[2] = light_ambient.b;
    }
    return n;
}
