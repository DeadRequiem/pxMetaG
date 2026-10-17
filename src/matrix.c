// Rotation-matrix helpers: angles back from a matrix (3 turn orders), transpose, flatten onto the floor (shadows),
// reflection in a plane. Angles and matrix elements in 4096ths.
#include "sdk.h"
#include "gte.h"
#include "matrix.h"

// Inverse of RotMatrix (X, then Y, then Z). Near Y = +-90 deg (cos Y < 128/4096) X takes the whole turn, Z = 0.
void matrix_angles_xyz(MATRIX *m, SVECTOR *r)
{
    int s, c;

    s = m->m[0][2];
    c = SquareRoot0(0x1000000 - s * s);
    if (c < 128) {
        if (s > 0) {
            r->vy = 1024;
        } else {
            r->vy = 3072;
        }
        r->vx = ratan2(m->m[1][2], m->m[1][1]);
        r->vz = 0;
    } else {
        r->vy = ratan2(s, c) & 0xFFF;
        r->vx = ratan2((-m->m[1][2] << 12) / c, (m->m[2][2] << 12) / c) & 0xFFF;
        r->vz = ratan2((-m->m[0][1] << 12) / c, (m->m[0][0] << 12) / c) & 0xFFF;
    }
}

// Inverse of RotMatrixYXZ, the same way; if |Z| > 90 deg, the other angle set for the same matrix.
void matrix_angles_yxz(MATRIX *m, SVECTOR *r)
{
    int s, c;

    s = -m->m[1][2];
    c = SquareRoot0(0x1000000 - s * s);
    if (c < 128) {
        if (s > 0) {
            r->vx = 1024;
        } else {
            r->vx = 3072;
        }
        r->vy = ratan2(-m->m[2][0], m->m[0][0]);
        r->vz = 0;
    } else {
        r->vx = ratan2(s, c) & 0xFFF;
        r->vy = ratan2((m->m[0][2] << 12) / c, (m->m[2][2] << 12) / c) & 0xFFF;
        r->vz = ratan2((m->m[1][0] << 12) / c, (m->m[1][1] << 12) / c) & 0xFFF;
    }
    if (abs(r->vz) > 1024) {
        r->vz = (r->vz + 2048) & 0xFFF;
        r->vy = (r->vy + 2048) & 0xFFF;
        r->vx = (2048 - r->vx) & 0xFFF;
    }
}

// Inverse of RotMatrixZYX, as matrix_angles_xyz.
void matrix_angles_zyx(MATRIX *m, SVECTOR *r)
{
    int s, c;

    s = -m->m[2][0];
    c = SquareRoot0(0x1000000 - s * s);
    if (c < 128) {
        if (s > 0) {
            r->vy = 1024;
        } else {
            r->vy = 3072;
        }
        r->vx = ratan2(-m->m[1][2], m->m[1][1]);
        r->vz = 0;
    } else {
        r->vy = ratan2(s, c) & 0xFFF;
        r->vx = ratan2((m->m[2][1] << 12) / c, (m->m[2][2] << 12) / c) & 0xFFF;
        r->vz = ratan2((m->m[1][0] << 12) / c, (m->m[0][0] << 12) / c) & 0xFFF;
    }
}

// to may be from.
void matrix_transpose(MATRIX *from, MATRIX *to)
{
    short a, b;

    a = from->m[0][1];
    b = from->m[1][0];
    to->m[1][0] = a;
    to->m[0][1] = b;
    a = from->m[0][2];
    b = from->m[2][0];
    to->m[2][0] = a;
    to->m[0][2] = b;
    a = from->m[1][2];
    b = from->m[2][1];
    to->m[2][1] = a;
    to->m[1][2] = b;
    if (from != to) {
        to->m[0][0] = from->m[0][0];
        to->m[1][1] = from->m[1][1];
        to->m[2][2] = from->m[2][2];
    }
}

// Onto the floor h below m's origin, along dir's column sums if that direction points down (a cast shadow);
// then the Y row is cleared and the origin lowered by h.
void matrix_flatten(MATRIX *m, MATRIX *dir, int h)
{
    int x, y, z, t, i;
    short *p;

    x = dir->m[0][0] + dir->m[1][0] + dir->m[2][0];
    y = dir->m[0][1] + dir->m[1][1] + dir->m[2][1];
    z = dir->m[0][2] + dir->m[1][2] + dir->m[2][2];
    if (y < 0) {

        p = m->m[0];                    // down a column: p[0] X row, p[3] Y row, p[6] Z row
        for (i = 3; i > 0; i--) {
            t = (p[3] << 12) / y;
            p[0] -= x * t / 4096;
            p[6] -= z * t / 4096;
            p++;
        }
        t = (h << 12) / y;
        m->t[0] -= x * t / 4096;
        m->t[2] -= z * t / 4096;
    }
    m->m[1][0] = 0;
    m->m[1][1] = 0;
    m->m[1][2] = 0;
    m->t[1] -= h;
}

// v - 2 (n . v) n, n of length 4096, on the GTE. Only the GTE matrix's first row and column are set: all
// that is used.
void matrix_reflect_vector(SVECTOR *n, SVECTOR *v, SVECTOR *out)
{
    MATRIX m;

    m.m[0][0] = n->vx;
    m.m[0][1] = m.m[1][0] = n->vy;
    m.m[0][2] = m.m[2][0] = n->vz;
    m.t[0] = v->vx;
    m.t[1] = v->vy;
    m.t[2] = v->vz;
    gte_SetRotMatrix(&m);
    gte_SetTransMatrix(&m);
    gte_ldsv(v);
    gte_rtir();
    gte_stsv(out);
    out->vz = 0;
    out->vy = 0;
    out->vx = -(out->vx * 2);
    gte_ldv0(out);
    gte_rt();
    gte_stsv(out);
}

// (I - 2 n n') from, n of length 4096.
void matrix_reflect(SVECTOR *n, MATRIX *from, MATRIX *to)
{
    MATRIX t;
    SVECTOR v;
    int k;

    matrix_transpose(from, &t);
    gte_SetRotMatrix(&t);
    gte_ldsv(n);
    gte_rtir();
    gte_stsv(&v);
    k = v.vx;
    to->m[0][0] = from->m[0][0] - n->vx * k / 2048;
    to->m[1][0] = from->m[1][0] - n->vy * k / 2048;
    to->m[2][0] = from->m[2][0] - n->vz * k / 2048;
    k = v.vy;
    to->m[0][1] = from->m[0][1] - n->vx * k / 2048;
    to->m[1][1] = from->m[1][1] - n->vy * k / 2048;
    to->m[2][1] = from->m[2][1] - n->vz * k / 2048;
    k = v.vz;
    to->m[0][2] = from->m[0][2] - n->vx * k / 2048;
    to->m[1][2] = from->m[1][2] - n->vy * k / 2048;
    to->m[2][2] = from->m[2][2] - n->vz * k / 2048;
}
