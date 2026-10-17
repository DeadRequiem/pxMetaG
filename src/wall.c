// Pushing a control out of the walls it touches, and a wall's or floor's normal. xz_dot uses NCLIP:
// on the screen points 0, a and b turned a quarter it gives a.x * b.x + a.z * b.z (on 0, a, b: the cross product).
#include "sdk.h"
#include "gte.h"
#include "util.h"
#include "hzd.h"
#include "wall.h"

// The scratchpad, through one structure at 0x1F800000 so each field is a constant address.
typedef struct {
    long f00;
    xz_pair turned;                     // b turned a quarter
    long product;                       // NCLIP's result
    xz_pair wall[2];                    // towards each wall
    xz_pair push[2];                    // from each wall's point at the radius
} wall_work;

#define WORK ((wall_work *)0x1F800000)

static __inline__ int xz_dot(wall_work *w, xz_pair *a, xz_pair *b)
{
    w->turned.x = -b->z;
    w->turned.z = b->x;
    gte_ldsxy3(0, *(long *)a, *(long *)&w->turned);
    gte_nclip();
    gte_stopz(&w->product);
    return w->product;
}

static __inline__ int xz_cross(wall_work *w, xz_pair *a, xz_pair *b)
{
    gte_ldsxy3(0, *(long *)a, *(long *)b);
    gte_nclip();
    gte_stopz(&w->product);
    return w->product;
}

// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
// n walls (1 or 2) given as vectors towards them; out gets the push to radius r in x and z; 0 if on a wall's line.
// With two walls both nearer than r, the push is to the point r from both, at most 4r long.
int wall_push(SVECTOR *walls, int n, int r, SVECTOR *out)
{
    int len0, len1, x0, z0, x1, z1, dd0, dd1, dot, cross, len;

    out->vx = out->vy = out->vz = 0;
    if (!n) {
        return 1;
    }
    WORK->wall[0].x = walls[0].vx;
    WORK->wall[0].z = walls[0].vz;
    len0 = SquareRoot0(xz_dot(WORK, &WORK->wall[0], &WORK->wall[0]));
    if (len0 >= r) {
        return 1;
    }
    if (!len0) {
        return 0;
    }
    if (n == 2) {
        WORK->wall[1].x = walls[1].vx;
        WORK->wall[1].z = walls[1].vz;
        len1 = SquareRoot0(xz_dot(WORK, &WORK->wall[1], &WORK->wall[1]));
        if (len1 < r) {
            x0 = WORK->wall[0].x * r / len0;
            z0 = WORK->wall[0].z * r / len0;
            x1 = WORK->wall[1].x * r / len1;
            z1 = WORK->wall[1].z * r / len1;
            WORK->push[0].x = x0;
            WORK->push[0].x -= WORK->wall[0].x;
            WORK->push[0].z = z0;
            WORK->push[0].z -= WORK->wall[0].z;
            WORK->push[1].x = x1;
            WORK->push[1].x -= WORK->wall[1].x;
            WORK->push[1].z = z1;
            WORK->push[1].z -= WORK->wall[1].z;
            dd0 = xz_dot(WORK, &WORK->push[0], &WORK->push[0]);
            dd1 = xz_dot(WORK, &WORK->push[1], &WORK->push[1]);
            dot = xz_dot(WORK, &WORK->push[0], &WORK->push[1]);
            if (dot < dd0 && dot < dd1) {
                cross = xz_cross(WORK, &WORK->push[0], &WORK->push[1]);
                if (!cross) {
                    return 1;
                }
                out->vx = (WORK->push[0].z * dd1 - WORK->push[1].z * dd0) / cross;
                out->vz = (WORK->push[1].x * dd0 - WORK->push[0].x * dd1) / cross;
                len = vec_length(out);
                if (r * 4 < len) {
                    vec_scale(out, out, len, r * 4);
                }
                return 1;
            }
        }
    }
    x0 = WORK->wall[0].x * r / len0;
    z0 = WORK->wall[0].z * r / len0;
    WORK->push[0].x = x0;
    WORK->push[0].x = WORK->wall[0].x - x0;
    WORK->push[0].z = z0;
    WORK->push[0].z = WORK->wall[0].z - z0;
    out->vx = WORK->push[0].x;
    out->vz = WORK->push[0].z;
    return 1;
}

// A wall record's normal (4096 long, from its ends), or for a floor (h0 < 0) its stored normal times 16.
void wall_normal(short *s, SVECTOR *out)
{
    if (s[3] >= 0) {
        out->vx = s[5] - s[1];
        out->vy = 0;
        out->vz = s[0] - s[4];
        vec_scale(out, out, vec_length(out), 4096);
    } else {
        out->vx = s[11] * 16;           // * 16, not << 4: the shift makes the compiler load them unsigned
        out->vy = s[19] * 16;
        out->vz = s[15] * 16;
    }
}
