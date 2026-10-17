// GTE matrix helpers (set, place, move, turn, read back; transform/rotate/project arrays) and on-screen tests
// against channel 1's view.
#include "sdk.h"
#include "chanl.h"
#include "gte.h"
#include "geom.h"

void geom_set_matrix(MATRIX *m)
{
    gte_SetRotMatrix(m);
    gte_SetTransMatrix(m);
}

void geom_place(SVECTOR *pos, SVECTOR *rot)
{
    MATRIX m;

    RotMatrixYXZ_gte(rot, &m);
    m.t[0] = pos->vx;
    m.t[1] = pos->vy;
    m.t[2] = pos->vz;
    gte_SetRotMatrix(&m);
    gte_SetTransMatrix(&m);
}

// Moves the translation to a point given in the matrix's own space.
void geom_move(SVECTOR *v)
{
    VECTOR t;

    gte_ldv0(v);
    gte_rt();
    gte_stlvl(&t);
    gte_SetTransVector(&t);
}

void geom_turn(SVECTOR *rot)
{
    MATRIX m;

    RotMatrixYXZ_gte(rot, &m);
    MulRotMatrix(&m);
    gte_SetRotMatrix(&m);
}

void geom_read_matrix(MATRIX *m)
{
    gte_ReadRotMatrix(m);
}

// Identical to geom_read_matrix.
void geom_read_matrix_2(MATRIX *m)
{
    gte_ReadRotMatrix(m);
}

void geom_transform(SVECTOR *in, SVECTOR *out, int n)
{
    while (--n >= 0) {
        gte_ldv0(in);
        gte_rt();
        gte_stsv(out);
        in++;
        out++;
    }
}

void geom_rotate(SVECTOR *in, SVECTOR *out, int n)
{
    while (--n >= 0) {
        gte_ldsv(in);
        gte_rtir();
        gte_stsv(out);
        in++;
        out++;
    }
}

void geom_project(SVECTOR *in, DVECTOR *out, int n)
{
    while (--n >= 0) {
        gte_ldv0(in);
        gte_rtps();
        gte_stsxy(out);
        in++;
        out++;
    }
}

// pad = 1 if on screen (|x| <= 192, |y| <= 152) with a depth, else 0.
static inline void geom_mark(SVECTOR *u, DVECTOR *p, long *z, int n)
{
    for (; n > 0; n--, z++, p++, u++) {
        u->pad = 0;
        if (*z != 0 && (unsigned)(p->vx + 192) < 385 && (unsigned)(p->vy + 152) < 305) {
            u->pad = 1;
        }
    }
}

// Result in each vector's pad. The caller's GTE matrix is kept in the scratchpad and put back.
void geom_mark_visible(SVECTOR *v, int n)
{
    DVECTOR *sxy;
    long *sz;
    int k;

    gte_ReadRotMatrix(getScratchAddr(0));
    gte_SetRotMatrix(&chanl_channels[1].view);
    gte_SetTransMatrix(&chanl_channels[1].view);
    gte_ldv3c(v);
    sxy = (DVECTOR *)getScratchAddr(8);
    sz = (long *)getScratchAddr(11);
    v += 3;
    gte_rtpt_b();
    for (k = n - 3; k > 0; k -= 3) {
        gte_stsxy3c(sxy);
        gte_stsz3c(sz);
        gte_ldv3c(v);
        gte_rtpt();
        geom_mark(v - 3, sxy, sz, 3);
        v += 3;
        n -= 3;
    }
    gte_stsxy3c(sxy);
    gte_stsz3c(sz);
    geom_mark(v - 3, sxy, sz, n);
    gte_SetRotMatrix(getScratchAddr(0));
    gte_SetTransMatrix(getScratchAddr(0));
}

// Same test as geom_mark_visible, for one vector. Leaves channel 1's view in the GTE.
int geom_is_visible(SVECTOR *v)
{
    MATRIX *m;
    DVECTOR sxy;
    long sz;

    m = &chanl_channels[1].view;
    gte_SetRotMatrix(m);
    gte_SetTransMatrix(m);
    gte_ldv0(v);
    gte_rtps();
    gte_stsxy(&sxy);
    gte_stsz(&sz);
    if (sz == 0 || (unsigned)(sxy.vx + 192) >= 385) {
        return 0;
    }
    return (unsigned)(sxy.vy + 152) < 305;
}
