// Geometry helpers some stage files call: turns from a matrix's y axis, a line cut into the short range, a point in a
// matrix's space. A file of ours (no name found), always between other files.
#include "sdk.h"
#include "stagegeom.h"

// rot towards m's y axis with its x and z reversed: heading ratan2(x, z) (0 when both are 0), pitch from the
// across length; no roll.
void stagegeom_y_turn(MATRIX *m, SVECTOR *rot)
{
    short x;
    short z;

    x = -m->m[0][1];
    z = -m->m[2][1];
    if (!x && !z) {
        rot->vy = 0;
    } else {
        rot->vy = ratan2(x, z) & 0xFFF;
    }
    rot->vx = ratan2(m->m[1][1], SquareRoot0(x * x + z * z)) & 0xFFF;
    rot->vz = 0;
}

// As stagegeom_y_turn, the axis as it is, the pitch's arguments the other way round and not wrapped.
void stagegeom_y_turn_raw(MATRIX *m, SVECTOR *rot)
{
    short x;
    short z;

    x = m->m[0][1];
    z = m->m[2][1];
    if (!x && !z) {
        rot->vy = 0;
    } else {
        rot->vy = ratan2(x, z) & 0xFFF;
    }
    rot->vx = ratan2(SquareRoot0(x * x + z * z), m->m[1][1]);
    rot->vz = 0;
}

// The line's end on axis a put at c, the other two moved along the line with it; c then 1.
#define STAGEGEOM_CUT(a, b, d)                                          \
    {                                                                   \
        v.a = c;                                                        \
        k = (c - from->a) >> 4;                                         \
        old = (old - from->a) >> 4;                                     \
        v.b = (v.b - from->b) * k / old + from->b;                      \
        v.d = (v.d - from->d) * k / old + from->d;                      \
        c = 1;                                                          \
    }

// to brought within -32752 to 32751 along the line from `from`, an axis at a time; the line's length when it was cut
// or max is -1, else max.
int stagegeom_clip_line(SVECTOR *from, VECTOR *to, SVECTOR *out, int max)
{
    VECTOR v;
    VECTOR d;
    int c;
    int old;
    int k;

    v = *to;
    c = 0;
    old = v.vx;
    if (old < -32752) {
        c = -32752;
        STAGEGEOM_CUT(vx, vy, vz)
    } else if (old >= 32752) {
        c = 32751;
        STAGEGEOM_CUT(vx, vy, vz)
    }
    old = v.vy;
    if (old < -32752) {
        c = -32752;
        STAGEGEOM_CUT(vy, vx, vz)
    } else if (old >= 32752) {
        c = 32751;
        STAGEGEOM_CUT(vy, vx, vz)
    }
    old = v.vz;
    if (old < -32752) {
        c = -32752;
        STAGEGEOM_CUT(vz, vy, vx)
    } else if (old >= 32752) {
        c = 32751;
        STAGEGEOM_CUT(vz, vy, vx)
    }
    if (c == 1 || max == -1) {
        d.vx = (v.vx - from->vx) >> 4;
        d.vy = (v.vy - from->vy) >> 4;
        d.vz = (v.vz - from->vz) >> 4;
        Square0(&d, &d);
        max = SquareRoot0(d.vx + d.vy + d.vz) << 4;
    }
    out->vx = v.vx;
    out->vy = v.vy;
    out->vz = v.vz;
    return max;
}

// pos in m's space: less m's place, turned back by m.
void stagegeom_to_local(MATRIX *m, SVECTOR *pos, VECTOR *out)
{
    MATRIX t;
    VECTOR d;

    t.m[0][0] = m->m[0][0];
    t.m[0][1] = m->m[1][0];
    t.m[0][2] = m->m[2][0];
    t.m[1][0] = m->m[0][1];
    t.m[1][1] = m->m[1][1];
    t.m[1][2] = m->m[2][1];
    t.m[2][0] = m->m[0][2];
    t.m[2][1] = m->m[1][2];
    t.m[2][2] = m->m[2][2];
    d.vx = pos->vx - m->t[0];
    d.vy = pos->vy - m->t[1];
    d.vz = pos->vz - m->t[2];
    ApplyMatrixLV(&t, &d, out);
}
