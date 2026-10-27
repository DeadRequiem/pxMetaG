// A line (a control's step) against the map's collision records: each wall's and floor's test, and the
// nearest crossing, kept in the scratchpad for line_hit_rec and the others. Points there are x, z, y.
#include "sdk.h"
#include "gte.h"
#include "hzd.h"
#include "line.h"
#include "map.h"

// A point as two words: x and z, then y and a spare.
typedef struct {
    short x, z, y, pad;
} __attribute__ ((aligned (4))) hzd_point;

// The scratchpad, reached through this structure (a constant address at each use) or through the
// pointers below (a register the compiler can share between uses), as the original does at each place.
typedef struct {
    long f00;
    xz_pair turned;
    long product;
    xzy_vec from;
    short f12;
    xzy_vec to;
    short f1A;
    xzy_vec dir;
    short f22;
    xyz_vec lo;                         // the line's box
    short f2A;
    xyz_vec hi;
    short f32;
    hzd_rec rec;                        // the record being tested
    xz_pair rel;
    xz_pair rec_dir;
    xzy_vec cand;
    short f52;
    hzd_point hit;
    int best;
    int level_from;                     // the last level_from walls of the list keep their own height
    struct hzd_rec *hit_rec;
    short hit_code;
    unsigned short code_add;            // added to the code: 0x80 for a handler's walls
    int count;
    unsigned char *codes_end;           // end of the list's flag bytes; byte -n is the crossing code
    int level_y;
    int level_dist;
    long dots[3];
    long f88;
    int saved;                          // 1 once the GTE's matrix is saved
    MATRIX matrix;
    MATRIX rows;
} line_work;

#define LINE_WORK ((line_work *)0x1F800000)

#define LINE_TURNED ((xz_pair *)0x1F800004)
#define LINE_PRODUCT ((long *)0x1F800008)
#define LINE_FROM ((xzy_vec *)0x1F80000C)
#define LINE_TO ((xzy_vec *)0x1F800014)
#define LINE_DIR ((xzy_vec *)0x1F80001C) // to - from, then scaled to 256 over its length in x and z
#define LINE_LO ((xyz_vec *)0x1F800024)
#define LINE_HI ((xyz_vec *)0x1F80002C)
#define LINE_REC ((hzd_rec *)0x1F800034)
#define LINE_REL ((xz_pair *)0x1F800044) // from - the record's first end
#define LINE_REC_DIR ((xz_pair *)0x1F800048) // the record's second end - its first
#define LINE_CAND ((xzy_vec *)0x1F80004C) // where the line crosses it
#define LINE_HIT ((hzd_point *)0x1F800054) // the nearest crossing so far
#define LINE_BEST ((int *)0x1F80005C)   // its distance along the line
#define LINE_LEVEL_FROM ((int *)0x1F800060)
#define LINE_HIT_REC ((hzd_rec **)0x1F800064) // its record (a floor's with the top bit cleared)
#define LINE_HIT_CODE ((short *)0x1F800068)
#define LINE_CODE_ADD ((unsigned short *)0x1F80006A)
#define LINE_COUNT ((int *)0x1F80006C)  // records crossed
#define LINE_CODES_END ((unsigned char **)0x1F800070)
#define LINE_LEVEL_Y ((int *)0x1F800074) // the height line_at_height last worked out
#define LINE_LEVEL_DIST ((int *)0x1F800078) // and its answer
#define LINE_DOTS ((long *)0x1F80007C)  // a floor's normal, then its products
#define LINE_SAVED ((int *)0x1F80008C)
#define LINE_MATRIX ((MATRIX *)0x1F800090) // the GTE's matrix, saved
#define LINE_ROWS ((MATRIX *)0x1F8000B0) // the line's direction and the floor's corner, as rows

static __inline__ int xz_dot(void *a, void *b)
{
    LINE_TURNED->x = -((xz_pair *)b)->z;
    LINE_TURNED->z = ((xz_pair *)b)->x;
    gte_ldsxy3(0, *(long *)a, *(long *)LINE_TURNED);
    gte_nclip();
    gte_stopz(LINE_PRODUCT);
    return *LINE_PRODUCT;
}

// Returns the line's length in x and z; for 0 the direction is left unscaled.
int line_dir(void)
{
    int len;

    LINE_DIR->x = LINE_TO->x - LINE_FROM->x;
    LINE_DIR->y = LINE_TO->y - LINE_FROM->y;
    LINE_DIR->z = LINE_TO->z - LINE_FROM->z;
    len = SquareRoot0(xz_dot(LINE_DIR, LINE_DIR));
    if (!len) {
        return 0;
    }
    LINE_DIR->x = (LINE_DIR->x << 8) / len;
    LINE_DIR->y = (LINE_DIR->y << 8) / len;
    LINE_DIR->z = (LINE_DIR->z << 8) / len;
    return len;
}

// Kept x, y, z.
void line_box(xzy_vec *a, xzy_vec *b)
{
    int lo, hi, t;

    lo = a->x;
    hi = b->x;
    if (hi < lo) {
        t = lo;
        lo = hi;
        hi = t;
    }
    LINE_LO->x = lo;
    LINE_HI->x = hi;
    lo = a->y;
    hi = b->y;
    if (hi < lo) {
        t = lo;
        lo = hi;
        hi = t;
    }
    LINE_LO->y = lo;
    LINE_HI->y = hi;
    lo = a->z;
    hi = b->z;
    if (hi < lo) {
        t = lo;
        lo = hi;
        hi = t;
    }
    LINE_LO->z = lo;
    LINE_HI->z = hi;
}

// Records keep x0 <= x1; z may be either way.
int line_box_meets(void)
{
    int lo, hi, s, t, y0, y1;

    if (LINE_REC->x0 > LINE_HI->x) {
        return 0;
    }
    if (LINE_REC->x1 < LINE_LO->x) {
        return 0;
    }
    lo = LINE_REC->z0;
    hi = LINE_REC->z1;
    if (hi < lo) {
        s = lo;
        lo = hi;
        hi = s;
    }
    if (LINE_HI->z < lo) {
        return 0;
    }
    if (hi < LINE_LO->z) {
        return 0;
    }
    t = LINE_HI->y;
    y0 = LINE_REC->y0;
    y1 = LINE_REC->y1;
    if (t < y0 && t < y1) {
        return 0;
    }
    t = LINE_LO->y;
    y0 += LINE_REC->h0;
    y1 += LINE_REC->h1;
    if (y0 < t && y1 < t) {
        return 0;
    }
    return 1;
}

// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
// How far along the line (in x and z, as the direction is 256 long) it crosses the record's line;
// 1000000 for none (parallel, or behind).
int line_rec_cross(void)
{
    int c, d, t;
    long dir;

    LINE_WORK->rec_dir.x = LINE_WORK->rec.x1 - LINE_WORK->rec.x0;
    LINE_WORK->rec_dir.z = LINE_WORK->rec.z1 - LINE_WORK->rec.z0;
    dir = *(long *)LINE_REC_DIR;
    gte_ldsxy3(0, dir, *(long *)LINE_DIR);
    gte_nclip();
    LINE_WORK->rel.x = LINE_FROM->x - LINE_REC->x0;
    LINE_WORK->rel.z = LINE_FROM->z - LINE_REC->z0;
    gte_getopz(c);
    d = *(volatile long *)LINE_REL;
    c = c / 16;
    if (!c) {
        return 1000000;
    }
    gte_ldsxy3(0, d, dir);
    gte_nclip();
    gte_getopz(d);
    if (d < 0) {
        d = -d;
        c = -c;
    }
    if (d > 0x8FFFFFF) {
        t = d / (c / 16);
    } else {
        t = (d << 4) / c;
    }
    if (t < 0) {
        return 1000000;
    }
    return t;
}

// 1 if the point at t is on the record in x, 2 in z (a record along z), within 32 past its ends; 0 not.
int line_point(int t)
{
    LINE_CAND->x = LINE_FROM->x + LINE_DIR->x * t / 256;
    LINE_CAND->y = LINE_FROM->y + LINE_DIR->y * t / 256;
    LINE_CAND->z = LINE_FROM->z + LINE_DIR->z * t / 256;
    if (LINE_REC_DIR->x) {
        if (LINE_CAND->x < LINE_REC->x0 - 32 || LINE_REC->x1 + 32 < LINE_CAND->x) {
            return 0;
        }
        return 1;
    }
    if (LINE_CAND->z < LINE_REC->z0 - 32 || LINE_REC->z1 + 32 < LINE_CAND->z) {
        return 0;
    }
    return 2;
}

// The record's height and top at the point (axis 1 x, 2 z) into its first end, by GTE interpolation.
void line_rec_level(int axis)
{
    int f;

    if (axis == 1) {
        f = ((LINE_CAND->x - LINE_REC->x0) << 12) / LINE_REC_DIR->x;
    } else {
        f = ((LINE_CAND->z - LINE_REC->z0) << 12) / LINE_REC_DIR->z;
    }
    gte_lddp(f);
    gte_ldfcs(&LINE_REC->y1);
    gte_ldsvs(&LINE_REC->y0);
    gte_intpl();
    gte_stsv(&LINE_REC->y0);
}

// n counts down the list's records; the low bits of flags go in the code.
void line_rec_test(hzd_rec *rec, int n, int flags)
{
    int t, r, d;

    *LINE_REC = *rec;
    if (!line_box_meets()) {
        return;
    }
    t = line_rec_cross();
    r = line_point(t);
    if (!r) {
        return;
    }
    if (*LINE_LEVEL_FROM < n) {
        line_rec_level(r);
    }
    d = LINE_CAND->y - LINE_REC->y0;
    if (d < 0 || LINE_REC->h0 < d) {
        return;
    }
    (*LINE_COUNT)++;
    if (*LINE_BEST < t) {
        return;
    }
    *LINE_HIT = *(hzd_point *)LINE_CAND;
    *LINE_BEST = t;
    *LINE_HIT_REC = rec;
    *LINE_HIT_CODE = *LINE_CODE_ADD | (flags & 0x7F) | ((*LINE_CODES_END)[-n] << 8);
}

int line_dist(xzy_vec *p)
{
    int d, e;

    d = p->x - LINE_FROM->x;
    if (d < 0) {
        d = -d;
    }
    e = p->y - LINE_FROM->y;
    if (e < 0) {
        e = -e;
    }
    d += e;
    e = p->z - LINE_FROM->z;
    if (e < 0) {
        e = -e;
    }
    return d + e;
}

// The distance to where the line reaches the record's y; kept for the next call at the same height.
int line_at_height(void)
{
    int y, f, d;

    y = LINE_REC->y0;
    if (y == *LINE_LEVEL_Y) {
        return *LINE_LEVEL_DIST;
    }
    f = ((y - LINE_FROM->y) << 12) / (LINE_TO->y - LINE_FROM->y);
    gte_lddp(f);
    gte_ldfcs(LINE_TO);
    gte_ldsvs(LINE_FROM);
    gte_intpl();
    gte_stsv(LINE_CAND);
    *LINE_LEVEL_Y = y;
    d = line_dist(LINE_CAND);
    *LINE_LEVEL_DIST = d;
    return d;
}

// Inside the floor's four corners in x and z, wound either way.
int line_in_floor(hzd_floor *f)
{
    long p, a, b, c, d;

    p = *(long *)LINE_CAND;
    a = *(long *)&f->v[0];
    b = *(long *)&f->v[1];
    gte_ldsxy3(a, b, p);
    gte_nclip();
    c = *(long *)&f->v[2];
    gte_stopz(LINE_PRODUCT);
    if (*LINE_PRODUCT >= 0) {
        gte_ldsxy3(b, c, p);
        gte_nclip();
        d = *(long *)&f->v[3];
        gte_stopz(LINE_PRODUCT);
        if (*LINE_PRODUCT < 0) {
            return 0;
        }
        gte_ldsxy3(c, d, p);
        gte_nclip();
        gte_stopz(LINE_PRODUCT);
        if (*LINE_PRODUCT < 0) {
            return 0;
        }
        gte_ldsxy3(d, a, p);
        gte_nclip();
        gte_stopz(LINE_PRODUCT);
        return *LINE_PRODUCT >= 0;
    }
    gte_ldsxy3(b, c, p);
    gte_nclip();
    d = *(long *)&f->v[3];
    gte_stopz(LINE_PRODUCT);
    if (*LINE_PRODUCT > 0) {
        return 0;
    }
    gte_ldsxy3(c, d, p);
    gte_nclip();
    gte_stopz(LINE_PRODUCT);
    if (*LINE_PRODUCT <= 0) {
        gte_ldsxy3(d, a, p);
        gte_nclip();
        gte_stopz(LINE_PRODUCT);
        return *LINE_PRODUCT <= 0;
    }
    return 0;
}

static __inline__ int line_floor_box(void)
{
    if (LINE_REC->z0 > LINE_HI->z || LINE_REC->z1 < LINE_LO->z) {
        return 0;
    }
    if (LINE_REC->x0 > LINE_HI->x || LINE_REC->x1 < LINE_LO->x) {
        return 0;
    }
    if (LINE_REC->y0 > LINE_HI->y || LINE_REC->y1 < LINE_LO->y) {
        return 0;
    }
    return 1;
}

static __inline__ int line_in_box(void)
{
    if (LINE_CAND->x < LINE_REC->x0 || LINE_REC->x1 < LINE_CAND->x) {
        return 0;
    }
    if (LINE_CAND->z < LINE_REC->z0 || LINE_REC->z1 < LINE_CAND->z) {
        return 0;
    }
    return 1;
}

// A floor met is kept with its address's top bit cleared. Callers (claymore.c, bullet.c) tell it from a wall by
// the sign and read through it: on the PS1 the cleared address reaches the same RAM (docs/open-items.md).
void line_floor_test(hzd_floor *f)
{
    int flags, d, a, b, x, y, z;

    *LINE_REC = f->box;
    if (!line_floor_box()) {
        return;
    }
    flags = LINE_REC->h0;
    if (flags & 2) {
        if (LINE_FROM->y == LINE_TO->y) {
            return;
        }
        d = line_at_height();
    } else {
        if (!LINE_WORK->saved) {
            gte_ReadRotMatrix(LINE_MATRIX);
            LINE_WORK->saved = 1;
        }
        LINE_WORK->dots[0] = f->v[0].n;
        LINE_WORK->dots[1] = f->v[2].n;
        LINE_WORK->dots[2] = f->v[1].n;
        gte_ldlvl(LINE_DOTS);
        LINE_ROWS->m[0][0] = LINE_TO->x - LINE_FROM->x;
        LINE_ROWS->m[0][1] = LINE_TO->y - LINE_FROM->y;
        LINE_ROWS->m[0][2] = LINE_TO->z - LINE_FROM->z;
        LINE_ROWS->m[1][0] = f->v[0].x - LINE_FROM->x;
        LINE_ROWS->m[1][1] = f->v[0].y - LINE_FROM->y;
        LINE_ROWS->m[1][2] = f->v[0].z - LINE_FROM->z;
        gte_SetRotMatrix(LINE_ROWS);
        gte_rtir();
        gte_stlvl(LINE_DOTS);
        a = LINE_DOTS[0];
        b = LINE_DOTS[1];
        if ((a < 0 && b < 0) || (a > 0 && b > 0)) {
            x = LINE_ROWS->m[0][0] * b / a;
            y = LINE_ROWS->m[0][1] * b / a;
            z = LINE_ROWS->m[0][2] * b / a;
            *LINE_LEVEL_Y = 1000000;
            LINE_CAND->x = LINE_FROM->x + x;
            LINE_CAND->y = LINE_FROM->y + y;
            LINE_CAND->z = LINE_FROM->z + z;
            d = line_dist(LINE_CAND);
        } else {
            d = 1000000;
        }
    }
    if (d >= *LINE_BEST) {
        return;
    }
    if (!line_in_box()) {
        return;
    }
    if (!(flags & 1) && !line_in_floor(f)) {
        return;
    }
    (*LINE_COUNT)++;
    *LINE_HIT = *(hzd_point *)LINE_CAND;
    *LINE_BEST = d;
    *LINE_HIT_REC = (hzd_rec *)((long)f & 0x7FFFFFFF);
}

// flags: 4 the walls of map_hzd_areas' areas, 8 those added to the maps' handlers, 1 and 2 the floors likewise.
// Walls whose flag byte shares a bit with mask are passed through. Returns the records crossed, 0 if none was kept.
int line_test(hzd_handler *hzd, SVECTOR *from, SVECTOR *to, int flags, int mask)
{
    int bits, i, bit, k;
    hzd_area *area;
    hzd_rec *rec;
    unsigned char *fb;
    hzd_handler *p;
    hzd_floor *fl;
    hzd_floor **flp;
    hzd_rec **recp;
    hzd_handler *q;
    int i2, bit2;
    hzd_area *area2;

    bits = map_hzd_areas;
    LINE_WORK->from.x = from->vx;
    LINE_WORK->from.y = from->vy;
    LINE_WORK->from.z = from->vz;
    *LINE_COUNT = 0;
    *LINE_HIT_REC = 0;
    LINE_WORK->to.x = to->vx;
    LINE_WORK->to.y = to->vy;
    LINE_WORK->to.z = to->vz;
    *LINE_HIT = *(hzd_point *)LINE_TO;
    *LINE_SAVED = 0;
    line_box(LINE_FROM, (xzy_vec *)LINE_HIT);
    *LINE_BEST = line_dir();
    if (!*LINE_BEST) {
        return 0;
    }
    if (flags & 4) {
        i = hzd->hzm->n_areas;
        area = hzd->hzm->areas;
        for (bit = 1; i > 0; i--, bit <<= 1, area++) {
            if (bits & bit) {
                rec = area->walls;
                fb = area->wall_flags;
                *LINE_LEVEL_FROM = area->level_from;
                LINE_WORK->codes_end = fb + area->n_walls * 2;
                LINE_WORK->code_add = 0;
                for (k = area->n_walls; k > 0; k--, rec++, fb++) {
                    if (!(*fb & mask)) {
                        line_rec_test(rec, k, *fb);
                    }
                }
            }
        }
    }
    if (flags & 8) {
        for (p = 0; (p = map_next_hzd(p));) {
            recp = (hzd_rec **)p->walls;
            fb = p->wall_flags;
            *LINE_LEVEL_FROM = 0;
            LINE_WORK->codes_end = fb + p->max_walls + p->n_walls;
            LINE_WORK->code_add = 128;
            for (k = p->n_walls; k > 0; k--, recp++, fb++) {
                if (!(*fb & mask)) {
                    line_rec_test(*recp, k, *fb);
                }
            }
        }
    }
    line_box(LINE_FROM, (xzy_vec *)LINE_HIT);
    *LINE_BEST = line_dist((xzy_vec *)LINE_HIT);
    *LINE_LEVEL_Y = 1000000;
    if (flags & 1) {
        i2 = hzd->hzm->n_areas;
        area2 = hzd->hzm->areas;
        for (bit2 = 1; i2 > 0; i2--, bit2 <<= 1, area2++) {
            if (bits & bit2) {
                fl = area2->floors;
                for (k = area2->n_floors; k > 0; k--, fl++) {
                    line_floor_test(fl);
                }
            }
        }
    }
    if (flags & 2) {
        for (q = 0; (q = map_next_hzd(q));) {
            flp = (hzd_floor **)q->floors;
            for (k = q->n_floors; k > 0; k--, flp++) {
                line_floor_test(*flp);
            }
        }
    }
    if (*LINE_SAVED) {
        gte_SetRotMatrix(LINE_MATRIX);
    }
    if (*LINE_HIT_REC) {
        return *LINE_COUNT;
    }
    return 0;
}

// A floor's with the top bit cleared.
hzd_rec *line_hit_rec(void)
{
    return *LINE_HIT_REC;
}

// The wall's flag bits, 0x80 for a handler's wall, and its crossing byte in the high byte.
int line_hit_code(void)
{
    return *LINE_HIT_CODE;
}

void line_hit_offset(SVECTOR *out)
{
    out->vx = LINE_HIT->x - LINE_FROM->x;
    out->vy = LINE_HIT->y - LINE_FROM->y;
    out->vz = LINE_HIT->z - LINE_FROM->z;
}

void line_hit_point(SVECTOR *out)
{
    out->vx = LINE_HIT->x;
    out->vy = LINE_HIT->y;
    out->vz = LINE_HIT->z;
}
