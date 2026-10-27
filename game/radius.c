// The walls within a radius of a point (a control's position): for each, its nearest point in x and z;
// the nearest two kept in the scratchpad. Points there are x, z, y.
#include "sdk.h"
#include "gte.h"
#include "hzd.h"
#include "radius.h"

// A wall met (28 bytes).
typedef struct {
    int at_end;                         // 1 if the nearest point is one of its ends
    int dist;                           // the distance to it squared, in x and z
    hzd_rec *rec;
    int code;                           // as line.c's
    xz_pair v;                          // from the point to the nearest point
    long end0;                          // its two ends (x and z as words), kept when
    long end1;                          // the nearest point is between them
} radius_cand;

// The scratchpad, reached through this structure (a constant address at each use) or through the
// pointers below (a register the compiler can share between uses), as the original does at each place.
typedef struct {
    long f00;
    xz_pair turned;
    long product;
    xzy_vec point;
    short f12;
    xyz_vec lo;                         // the box of the radius around the point
    short f1A;
    xyz_vec hi;
    short f22;
    hzd_rec rec;                        // the wall being tested
    xz_pair rel;                        // the point - the wall's first end
    xz_pair rec_dir;                    // the wall's second end - its first
    long f3C[2];
    int level_from;                     // the last level_from walls of the list keep their own height
    int count;                          // walls within the radius
    radius_cand cand;                   // the wall being tested
    radius_cand best;                   // the nearest
    radius_cand second;                 // the next
    xz_pair end;                        // the second's nearest point
    long lzc;                           // leading bits counted by the GTE
    int t_num;                          // where along the wall the nearest point is,
    int t_den;                          // as t_num / t_den
    int code_add;                       // added to the code: 0x80 for a handler's walls
    unsigned char *codes_end;           // end of the list's flag bytes; byte -n is the crossing code
} radius_work;

#define RADIUS_WORK ((radius_work *)0x1F800000)

#define RADIUS_TURNED ((xz_pair *)0x1F800004)
#define RADIUS_PRODUCT ((long *)0x1F800008)
#define RADIUS_POINT ((xzy_vec *)0x1F80000C)
#define RADIUS_REC ((hzd_rec *)0x1F800024)
#define RADIUS_LEVEL_FROM ((int *)0x1F800044)
#define RADIUS_COUNT ((int *)0x1F800048)
#define RADIUS_CAND ((radius_cand *)0x1F80004C)
#define RADIUS_BEST ((radius_cand *)0x1F800068)
#define RADIUS_SECOND ((radius_cand *)0x1F800084)
#define RADIUS_LZC ((long *)0x1F8000A4)
#define RADIUS_T_DEN ((int *)0x1F8000AC)

static __inline__ int xz_dot(void *a, void *b)
{
    RADIUS_TURNED->x = -((xz_pair *)b)->z;
    RADIUS_TURNED->z = ((xz_pair *)b)->x;
    gte_ldsxy3(0, *(long *)a, *(long *)RADIUS_TURNED);
    gte_nclip();
    gte_stopz(RADIUS_PRODUCT);
    return *RADIUS_PRODUCT;
}

static __inline__ int xz_cross(void *a, void *b)
{
    gte_ldsxy3(0, *(long *)a, *(long *)b);
    gte_nclip();
    gte_stopz(RADIUS_PRODUCT);
    return *RADIUS_PRODUCT;
}

// Walls keep x0 <= x1; z may be either way.
static __inline__ int radius_box_meets(hzd_rec *rec)
{
    int lo, hi, s, t, y0, y1;

    if (rec->x0 > RADIUS_WORK->hi.x || rec->x1 < RADIUS_WORK->lo.x) {
        return 0;
    }
    lo = rec->z0;
    hi = rec->z1;
    if (hi < lo) {
        s = lo;
        lo = hi;
        hi = s;
    }
    if (RADIUS_WORK->hi.z < lo || hi < RADIUS_WORK->lo.z) {
        return 0;
    }
    t = RADIUS_WORK->lo.y;
    y0 = rec->y0;
    y1 = rec->y1;
    if (t < y0 && t < y1) {
        return 0;
    }
    t = RADIUS_WORK->hi.y;
    y0 += rec->h0;
    y1 += rec->h1;
    if (y0 < t && y1 < t) {
        return 0;
    }
    return 1;
}

void radius_point(SVECTOR *in, xzy_vec *out)
{
    out->x = in->vx;
    out->y = in->vy;
    out->z = in->vz;
}

void radius_box(xzy_vec *p, int r)
{
    int x;

    x = p->x;
    RADIUS_WORK->lo.x = x - r;
    RADIUS_WORK->hi.x = x + r;
    x = p->z;
    RADIUS_WORK->lo.z = x - r;
    RADIUS_WORK->hi.z = x + r;
    RADIUS_WORK->lo.y = RADIUS_WORK->hi.y = p->y;
}

// The wall's nearest point to the point, in x and z, into the candidate; returns the distance squared.
int radius_rec_nearest(void)
{
    int dot, len, cross, sh, x;

    RADIUS_WORK->rec_dir.x = RADIUS_WORK->rec.x1 - RADIUS_WORK->rec.x0;
    RADIUS_WORK->rec_dir.z = RADIUS_WORK->rec.z1 - RADIUS_WORK->rec.z0;
    RADIUS_WORK->rel.x = RADIUS_WORK->point.x - RADIUS_WORK->rec.x0;
    RADIUS_WORK->rel.z = RADIUS_WORK->point.z - RADIUS_WORK->rec.z0;
    dot = xz_dot(&RADIUS_WORK->rec_dir, &RADIUS_WORK->rel);
    RADIUS_WORK->cand.at_end = 1;
    *RADIUS_T_DEN = 1;
    if (dot < 0) {
        RADIUS_WORK->t_num = 0;
        RADIUS_WORK->cand.v.x = RADIUS_WORK->rec.x0 - RADIUS_WORK->point.x;
        RADIUS_WORK->cand.v.z = RADIUS_WORK->rec.z0 - RADIUS_WORK->point.z;
    } else {
        len = xz_dot(&RADIUS_WORK->rec_dir, &RADIUS_WORK->rec_dir);
        if (len < dot) {
            RADIUS_WORK->t_num = 1;
            RADIUS_WORK->cand.v.x = RADIUS_WORK->rec.x1 - RADIUS_WORK->point.x;
            RADIUS_WORK->cand.v.z = RADIUS_WORK->rec.z1 - RADIUS_WORK->point.z;
        } else {
            cross = xz_cross(&RADIUS_WORK->rec_dir, &RADIUS_WORK->rel);
            gte_ldlzc(len);
            gte_stlzc(RADIUS_LZC);
            sh = 16 - *RADIUS_LZC;
            if (sh > 0) {
                dot >>= sh;
                cross >>= sh;
                len >>= sh;
            }
            x = RADIUS_WORK->rec_dir.z * cross;
            RADIUS_WORK->t_num = dot;
            *RADIUS_T_DEN = len;
            RADIUS_WORK->cand.v.x = x / len;
            if (!RADIUS_WORK->cand.v.x && x) {
                RADIUS_WORK->cand.v.x = x > 0 ? 1 : -1;
            }
            x = -RADIUS_WORK->rec_dir.x * cross;
            RADIUS_WORK->cand.v.z = x / len;
            if (!RADIUS_WORK->cand.v.z && x) {
                RADIUS_WORK->cand.v.z = x > 0 ? 1 : -1;
            }
            RADIUS_WORK->cand.at_end = 0;
            RADIUS_WORK->cand.end0 = *(long *)&RADIUS_WORK->rec.x0;
            RADIUS_WORK->cand.end1 = *(long *)&RADIUS_WORK->rec.x1;
        }
    }
    return RADIUS_WORK->cand.dist = xz_dot(&RADIUS_WORK->cand.v, &RADIUS_WORK->cand.v);
}

void radius_rec_level(void)
{
    gte_lddp((RADIUS_WORK->t_num << 12) / RADIUS_WORK->t_den);
    gte_ldfcs(&RADIUS_REC->y1);
    gte_ldsvs(&RADIUS_REC->y0);
    gte_intpl();
    gte_stsv(&RADIUS_REC->y0);
}

// n counts down the list's walls. A second wall whose nearest point is the nearest's is not kept.
void radius_rec_test(hzd_rec *rec, int n, int flags)
{
    int d, h;
    radius_cand *second, *cand, *best;

    if (!radius_box_meets(rec)) {
        return;
    }
    second = RADIUS_SECOND;
    *RADIUS_REC = *rec;
    d = radius_rec_nearest();
    if (d >= RADIUS_WORK->second.dist) {
        return;
    }
    if (RADIUS_WORK->level_from < n) {
        radius_rec_level();
        h = RADIUS_WORK->point.y - RADIUS_WORK->rec.y0;
        if (h < 0 || RADIUS_WORK->rec.h0 < h) {
            return;
        }
    }
    cand = RADIUS_CAND;
    best = RADIUS_BEST;
    cand->rec = rec;
    cand->code = (flags & 0x7F) | RADIUS_WORK->code_add | (RADIUS_WORK->codes_end[-n] << 8);
    if (d < best->dist) {
        *second = *best;
        *best = *cand;
    } else {
        if (*(long *)&cand->v == *(long *)&best->v) {
            return;
        }
        *second = *cand;
    }
    (*RADIUS_COUNT)++;
}

// flags: 4 the handler's area's walls, 8 those added to it; walls whose flag byte shares a bit with mask are passed
// through. Returns how many of the nearest two there are (0 to 2).
int radius_test(hzd_handler *hzd, SVECTOR *pos, int r, int flags, int mask)
{
    hzd_area *area;
    hzd_rec *rec;
    hzd_rec **recp;
    unsigned char *fb;
    int k;

    area = hzd->area;
    radius_point(pos, RADIUS_POINT);
    radius_box(RADIUS_POINT, r);
    RADIUS_WORK->count = 0;
    if (flags & 4) {
        *RADIUS_LEVEL_FROM = area->level_from;
        RADIUS_WORK->best.dist = RADIUS_WORK->second.dist = r * r;
        rec = area->walls;
        fb = area->wall_flags;
        RADIUS_WORK->codes_end = fb + area->n_walls * 2;
        RADIUS_WORK->code_add = 0;
        for (k = area->n_walls; k > 0; k--, rec++, fb++) {
            if (!(*fb & mask)) {
                radius_rec_test(rec, k, *fb);
            }
        }
    }
    if (flags & 8) {
        recp = (hzd_rec **)hzd->walls;
        fb = hzd->wall_flags;
        *RADIUS_LEVEL_FROM = 0;
        RADIUS_WORK->codes_end = fb + hzd->max_walls + hzd->n_walls;
        RADIUS_WORK->code_add = 128;
        for (k = hzd->n_walls; k > 0; k--, recp++, fb++) {
            if (!(*fb & mask)) {
                radius_rec_test(*recp, k, *fb);
            }
        }
    }
    if (*RADIUS_COUNT >= 2) {
        *RADIUS_COUNT = 2;
        if (RADIUS_WORK->second.at_end) {
            if (RADIUS_WORK->best.at_end) {
                if (*(long *)&RADIUS_WORK->best.v != *(long *)&RADIUS_WORK->second.v) {
                    goto done;
                }
            } else {
                RADIUS_WORK->end.x = RADIUS_WORK->point.x + RADIUS_WORK->second.v.x;
                RADIUS_WORK->end.z = RADIUS_WORK->point.z + RADIUS_WORK->second.v.z;
                if (*(long *)&RADIUS_WORK->end != RADIUS_WORK->best.end0
                    && *(long *)&RADIUS_WORK->end != RADIUS_WORK->best.end1) {
                    goto done;
                }
            }
            RADIUS_WORK->count = 1;
        }
    }
done:
    return RADIUS_WORK->count;
}

void radius_hit_recs(hzd_rec **out)
{
    out[0] = RADIUS_WORK->best.rec;
    out[1] = RADIUS_WORK->second.rec;
}

// Only the codes' low bytes: the flag bits, 0x80 for a handler's wall.
void radius_hit_codes(unsigned char *out)
{
    out[0] = RADIUS_WORK->best.code;
    out[1] = RADIUS_WORK->second.code;
}

void radius_hit_vectors(SVECTOR *out)
{
    out[0].vx = RADIUS_WORK->best.v.x;
    out[0].vy = 0;
    out[0].vz = RADIUS_WORK->best.v.z;
    out[1].vx = RADIUS_WORK->second.v.x;
    out[1].vy = 0;
    out[1].vz = RADIUS_WORK->second.v.z;
}
