// Walls and floors added to a collision handler while a stage runs (0x800722D4-0x800725C4): door.c's walls and
// stage code's.

#include "sdk.h"
#include "hzd.h"
#include "error.h"

// The wall's flags in its low byte, its crossing code in the high one. -1 when the handler holds max_walls.
int hzd_add_wall(hzd_handler *h, hzd_rec *rec, int flags)
{
    int n;

    n = h->n_walls;
    if (n >= h->max_walls) {
        return -1;
    }
    h->walls[n] = rec;
    h->wall_flags[n] = flags;
    h->wall_flags[h->max_walls + n] = flags >> 8;
    h->n_walls = n + 1;
    return 0;
}

// The last wall added takes its place.
void hzd_remove_wall(hzd_handler *h, hzd_rec *rec)
{
    void **walls;
    unsigned char *flags;
    unsigned char *codes;
    int i, n;

    walls = h->walls;
    flags = h->wall_flags;
    codes = flags + h->max_walls;
    n = h->n_walls;
    for (i = n; i > 0; i--) {
        if (*walls == rec) {
            goto found;
        }
        walls++;
        flags++;
        codes++;
    }
    print_error("dequeued invalid segment %x\n", rec);
    return;
found:
    n--;
    *walls = h->walls[n];
    *flags = h->wall_flags[n];
    *codes = h->wall_flags[n + h->max_walls];
    h->n_walls = n;
}

// The wall into out with its ends in order: the lower x first, or with the same x the lower z. Ends in one place
// are reported, and x1 moved by 1.
void hzd_order_wall(hzd_rec *rec, hzd_rec *out)
{
    int a, b;

    a = rec->x0;
    b = rec->x1;
    if (a >= b) {
        if (b < a) {
            goto swap;
        }
        a = rec->z0;
        b = rec->z1;
        if (a >= b) {
            if (b < a) {
                goto swap;
            }
            print_error("found null dynamic-segment\n", 0);
            rec->x1++;
        }
    }
    if (rec != out) {
        *out = *rec;
    }
    return;
swap:
    a = rec->x0;
    b = rec->x1;
    out->x1 = a;
    out->x0 = b;
    a = rec->y0;
    b = rec->y1;
    out->y1 = a;
    out->y0 = b;
    a = rec->z0;
    b = rec->z1;
    out->z1 = a;
    out->z0 = b;
    a = rec->h0;
    b = rec->h1;
    out->h1 = a;
    out->h0 = b;
}

// -1 when the handler holds max_floors.
int hzd_add_floor(hzd_handler *h, hzd_floor *floor)
{
    int n;

    n = h->n_floors;
    if (n >= h->max_floors) {
        return -1;
    }
    h->floors[n] = floor;
    h->n_floors = n + 1;
    floor->v[3].n |= 1;
    return 0;
}

// The last floor added takes its place.
void hzd_remove_floor(hzd_handler *h, hzd_floor *floor)
{
    void **floors;
    int i, n;

    n = h->n_floors;
    floors = h->floors;
    for (i = n; i > 0; i--) {
        if (*floors == floor) {
            goto found;
        }
        floors++;
    }
    print_error("dequeued invalid floor %x\n", floor);
    return;
found:
    n--;
    *floors = h->floors[n];
    h->n_floors = n;
}
