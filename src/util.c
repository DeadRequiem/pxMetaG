// Small helpers: name hash, SVECTOR math, angles (4096 = one turn), random numbers.
#include "util.h"

int name_code(unsigned char *name)
{
    unsigned short code;
    unsigned char c;

    code = 0;
    while ((c = *name++)) {
        code = ((code >> 11) | (code << 5)) + c;
    }
    return code;
}

void vec_add(SVECTOR *a, SVECTOR *b, SVECTOR *out)
{
    out->vx = a->vx + b->vx;
    out->vy = a->vy + b->vy;
    out->vz = a->vz + b->vz;
}

void vec_sub(SVECTOR *a, SVECTOR *b, SVECTOR *out)
{
    out->vx = a->vx - b->vx;
    out->vy = a->vy - b->vy;
    out->vz = a->vz - b->vz;
}

int vec_length(SVECTOR *v)
{
    VECTOR t;

    t.vx = v->vx;
    t.vy = v->vy;
    t.vz = v->vz;
    Square0(&t, &t);
    return SquareRoot0(t.vx + t.vy + t.vz);
}

void vec_scale(SVECTOR *in, SVECTOR *out, int div, int mul)
{
    mul <<= 12;
    if (div == 0) {
        div = 1;
    }
    mul /= div;
    out->vx = in->vx * mul / 4096;
    out->vy = in->vy * mul / 4096;
    out->vz = in->vz * mul / 4096;
}

int vec_distance(SVECTOR *a, SVECTOR *b)
{
    VECTOR t;

    t.vx = a->vx - b->vx;
    t.vy = a->vy - b->vy;
    t.vz = a->vz - b->vz;
    Square0(&t, &t);
    return SquareRoot0(t.vx + t.vy + t.vz);
}

int vec_dir(SVECTOR *v)
{
    return ratan2(v->vx, v->vz) & 0xFFF;
}

void vec_from_dir(int angle, int len, SVECTOR *out)
{
    out->vx = len * rsin(angle) / 4096;
    out->vy = 0;
    out->vz = len * rcos(angle) / 4096;
}

void vec_from_rot(SVECTOR *rot, int len, SVECTOR *out)
{
    MATRIX m;

    RotMatrixYXZ(rot, &m);
    out->vx = len * m.m[0][2] / 4096;
    out->vy = len * m.m[1][2] / 4096;
    out->vz = len * m.m[2][2] / 4096;
}

int angle_diff(int a, int b)
{
    return (b - a) & 0xFFF;
}

int angle_diff_signed(int a, int b)
{
    int d;

    d = (b - a) & 0xFFF;
    if (d > 2048) {
        d -= 4096;
    }
    return d;
}

int angle_dist(int a, int b)
{
    int d;

    d = (b - a) & 0xFFF;
    if (d <= 2048) {
        return d;
    }
    return 4096 - d;
}

// n must be a power of 2 (rand_below, rand_around).
int rand_below(int n)
{
    return (n - 1) & rand();
}

int rand_around(int n)
{
    return ((n * 2 - 1) & rand()) - n;
}
