// The floor below and the ceiling above a point: of the floors whose box holds it in x and z, the highest
// at or below it and the lowest above it, kept in the scratchpad. Points there are x, z, y.
#include "sdk.h"
#include "gte.h"
#include "hzd.h"
#include "floor.h"

// The scratchpad, reached through this structure (a constant address at each use) or through the
// pointers below (a register the compiler can share between uses), as the original does at each place.
typedef struct {
    long f00;
    xz_pair turned;
    long product;
    xzy_vec point;
    char f12[0x22];
    xz_pair rel;                        // the point - the floor's first corner
    xz_pair normal;                     // the floor's normal, x and z
    hzd_floor *floor;                   // the floor below, or 0
    hzd_floor *ceiling;                 // the floor above, or 0
    int floor_y;                        // its height there, -1000000 for none
    int ceiling_y;                      // 1000000 for none
} floor_work;

#define FLOOR_WORK ((floor_work *)0x1F800000)

#define FLOOR_TURNED ((xz_pair *)0x1F800004)
#define FLOOR_PRODUCT ((long *)0x1F800008)
#define FLOOR_POINT ((xzy_vec *)0x1F80000C)
#define FLOOR_REL ((xz_pair *)0x1F800034)
#define FLOOR_NORMAL ((xz_pair *)0x1F800038)

static __inline__ int xz_dot(void *a, void *b)
{
    FLOOR_TURNED->x = -((xz_pair *)b)->z;
    FLOOR_TURNED->z = ((xz_pair *)b)->x;
    gte_ldsxy3(0, *(long *)a, *(long *)FLOOR_TURNED);
    gte_nclip();
    gte_stopz(FLOOR_PRODUCT);
    return *FLOOR_PRODUCT;
}

static __inline__ int floor_in_box(hzd_floor *f)
{
    if (f->box.z0 > FLOOR_WORK->point.z || f->box.z1 < FLOOR_WORK->point.z) {
        return 0;
    }
    if (f->box.x0 > FLOOR_WORK->point.x || f->box.x1 < FLOOR_WORK->point.x) {
        return 0;
    }
    return 1;
}

static __inline__ void floor_clear(void)
{
    FLOOR_WORK->ceiling = 0;
    FLOOR_WORK->floor = 0;
    FLOOR_WORK->floor_y = -1000000;
    FLOOR_WORK->ceiling_y = 1000000;
}

// The same as radius.c's radius_point.
void floor_point(SVECTOR *in, xzy_vec *out)
{
    out->x = in->vx;
    out->y = in->vy;
    out->z = in->vz;
}

// Inside the floor's four corners in x and z, wound either way (line.c's line_in_floor is the same test).
int floor_inside(hzd_floor *f)
{
    long p, a, b, c, d;

    p = *(long *)FLOOR_POINT;
    a = *(long *)&f->v[0];
    b = *(long *)&f->v[1];
    gte_ldsxy3(a, b, p);
    gte_nclip();
    c = *(long *)&f->v[2];
    gte_stopz(FLOOR_PRODUCT);
    if (*FLOOR_PRODUCT >= 0) {
        gte_ldsxy3(b, c, p);
        gte_nclip();
        d = *(long *)&f->v[3];
        gte_stopz(FLOOR_PRODUCT);
        if (*FLOOR_PRODUCT < 0) {
            return 0;
        }
        gte_ldsxy3(c, d, p);
        gte_nclip();
        gte_stopz(FLOOR_PRODUCT);
        if (*FLOOR_PRODUCT < 0) {
            return 0;
        }
        gte_ldsxy3(d, a, p);
        gte_nclip();
        gte_stopz(FLOOR_PRODUCT);
        return *FLOOR_PRODUCT >= 0;
    }
    gte_ldsxy3(b, c, p);
    gte_nclip();
    d = *(long *)&f->v[3];
    gte_stopz(FLOOR_PRODUCT);
    if (*FLOOR_PRODUCT > 0) {
        return 0;
    }
    gte_ldsxy3(c, d, p);
    gte_nclip();
    gte_stopz(FLOOR_PRODUCT);
    if (*FLOOR_PRODUCT <= 0) {
        gte_ldsxy3(d, a, p);
        gte_nclip();
        gte_stopz(FLOOR_PRODUCT);
        return *FLOOR_PRODUCT <= 0;
    }
    return 0;
}

// The plane's height under the point: the first corner's y less (rel . normal in x, z) / normal y.
int floor_height(hzd_floor *f)
{
    FLOOR_WORK->rel.x = FLOOR_WORK->point.x - f->v[0].x;
    FLOOR_WORK->rel.z = FLOOR_WORK->point.z - f->v[0].z;
    FLOOR_NORMAL->x = f->v[0].n;
    FLOOR_NORMAL->z = f->v[1].n;
    return f->v[0].y - xz_dot(&FLOOR_WORK->rel, &FLOOR_WORK->normal) / f->v[2].n;
}

// Kept as the floor if the highest at or below the point so far, as the ceiling if the lowest above it.
void floor_test(hzd_floor *f)
{
    int flags, y;

    flags = f->box.h0;
    if (!(flags & 1) && !floor_inside(f)) {
        return;
    }
    if (flags & 2) {
        y = f->box.y0;
    } else {
        y = floor_height(f);
    }
    if (y <= FLOOR_WORK->point.y) {
        if (FLOOR_WORK->floor_y < y) {
            FLOOR_WORK->floor_y = y;
            FLOOR_WORK->floor = f;
        }
    } else {
        if (y < FLOOR_WORK->ceiling_y) {
            FLOOR_WORK->ceiling_y = y;
            FLOOR_WORK->ceiling = f;
        }
    }
}

// flags: 1 the handler's area's floors, 2 those added to it. Returns 1 a floor, 2 a ceiling, 3 both.
int floor_find(hzd_handler *hzd, SVECTOR *pos, int flags)
{
    hzd_area *area;
    hzd_floor *f;
    hzd_floor **fp;
    int k;

    area = hzd->area;
    floor_point(pos, FLOOR_POINT);
    floor_clear();
    if (flags & 1) {
        f = area->floors;
        for (k = area->n_floors; k > 0; k--, f++) {
            if (floor_in_box(f)) {
                floor_test(f);
            }
        }
    }
    if (flags & 2) {
        fp = (hzd_floor **)hzd->floors;
        for (k = hzd->n_floors; k > 0; k--, fp++) {
            if (floor_in_box(*fp)) {
                floor_test(*fp);
            }
        }
    }
    if (!FLOOR_WORK->ceiling) {
        return FLOOR_WORK->floor != 0;
    }
    return !FLOOR_WORK->floor ? 2 : 3;
}

void floor_hit_recs(hzd_floor **out)
{
    out[0] = FLOOR_WORK->floor;
    out[1] = FLOOR_WORK->ceiling;
}

void floor_hit_heights(int *out)
{
    out[0] = FLOOR_WORK->floor_y;
    out[1] = FLOOR_WORK->ceiling_y;
}

int floor_height_at(SVECTOR *pos, hzd_floor *f)
{
    floor_point(pos, FLOOR_POINT);
    return floor_height(f);
}

int floor_find_one(hzd_floor *f, SVECTOR *pos)
{
    floor_point(pos, FLOOR_POINT);
    floor_clear();
    if (floor_in_box(f)) {
        floor_test(f);
    }
    if (!FLOOR_WORK->ceiling) {
        return FLOOR_WORK->floor != 0;
    }
    return !FLOOR_WORK->floor ? 2 : 3;
}

// The floor's flags' high byte, signed; 0 for no floor.
int floor_hit_flags(void)
{
    if (!FLOOR_WORK->floor) {
        return 0;
    }
    return FLOOR_WORK->floor->box.h0 >> 8;
}
