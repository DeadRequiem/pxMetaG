// Zones of a collision file (hzd_zone: a box, up to six links, a cost for each) and routes between them through
// route.c's table of steps (0x8005DF90-0x8005F39C). A zone address holds a zone in its low byte and, between
// two linked zones, the other in its high byte, the lower number first; a high byte of 255 or equal to the low
// byte is one zone, 0xFFFF none.

#include "sdk.h"
#include "hzd.h"
#include "geom.h"

// A zone address's two bytes.
static __inline__ int zone_lo(int addr)
{
    return addr & 0xFF;
}

static __inline__ int zone_hi(int addr)
{
    return (addr >> 8) & 0xFF;
}

// Steps between zones a and b in route.c's table of n zones (0 for the same zone).
unsigned char zone_steps(unsigned char *route, int a, int b, int n)
{
    int t;

    if (b < a) {
        t = b;
        b = a;
        a = t;
    } else if (a == b) {
        return 0;
    }
    return route[(a * (n * 2 - a - 3)) / 2 + b - 1];
}

// Whether the point is in the zone's box, within 2000 of its height.
int zone_contains(hzd_zone *z, SVECTOR *pos)
{
    int p, c, w;

    p = pos->vy - z->y;
    if (p < -2000 || p > 2000) {
        return 0;
    }
    c = z->x;
    w = z->wx;
    p = pos->vx;
    if (p < c - w || p > c + w) {
        return 0;
    }
    c = z->z;
    w = z->wz;
    p = pos->vz;
    if (p < c - w || p > c + w) {
        return 0;
    }
    return 1;
}

// Whether the point is in the box two zones span, from the lower height to 2000 above the higher.
int zone_pair_contains(hzd_zone *a, hzd_zone *b, SVECTOR *pos)
{
    int p, ca, wa, cb, wb;

    p = pos->vy;
    ca = a->y;
    cb = b->y;
    if (p < ca && p < cb) {
        return 0;
    }
    p -= 2000;
    if (p > ca && p > cb) {
        return 0;
    }
    p = pos->vx;
    ca = a->x;
    wa = a->wx;
    cb = b->x;
    wb = b->wx;
    if (p < ca - wa && p < cb - wb) {
        return 0;
    }
    if (p > ca + wa && p > cb + wb) {
        return 0;
    }
    p = pos->vz;
    ca = a->z;
    wa = a->wz;
    cb = b->z;
    wb = b->wz;
    if (p < ca - wa && p < cb - wb) {
        return 0;
    }
    if (p > ca + wa && p > cb + wb) {
        return 0;
    }
    return 1;
}

// The zone linked to z that holds the point, or -1.
int zone_link_containing(hzd_handler *h, hzd_zone *z, SVECTOR *pos)
{
    unsigned char *links;
    int i, n;

    links = z->links;
    for (i = 6; i > 0; i--) {
        n = *links++;
        if (n == 255) {
            break;
        }
        if (zone_contains(&h->hzm->zones[n], pos)) {
            return n;
        }
    }
    return -1;
}

// The zone linked to z whose span with z holds the point, or -1.
int zone_pair_link_containing(hzd_handler *h, hzd_zone *z, SVECTOR *pos)
{
    unsigned char *links;
    int i, n;

    links = z->links;
    for (i = 6; i > 0; i--) {
        n = *links++;
        if (n == 255) {
            break;
        }
        if (zone_pair_contains(z, &h->hzm->zones[n], pos)) {
            return n;
        }
    }
    return -1;
}

// How far the point is outside the zone: x and z beyond its box (limit once past it), then the height in full
// when over 2000.
int zone_distance(hzd_zone *z, SVECTOR *pos, int limit)
{
    int d, sum;

    sum = 0;
    d = pos->vx - z->x;
    if (d < 0) {
        d = -d;
    }
    d -= z->wx;
    if (d > 0) {
        sum = d;
    }
    if (sum > limit) {
        return limit;
    }
    d = pos->vz - z->z;
    if (d < 0) {
        d = -d;
    }
    d -= z->wz;
    if (d > 0) {
        sum += d;
    }
    if (sum > limit) {
        return limit;
    }
    d = z->y - pos->vy;
    if (d < 0) {
        d = -d;
    }
    if (d > 2000) {
        sum += d;
    }
    return sum;
}

// The zone the point is nearest (zone_distance; the first of equals).
int zone_nearest(hzd_handler *h, SVECTOR *pos)
{
    hzd_header *hzm;
    hzd_zone *z;
    int n, d, best, found;

    found = -1;
    hzm = h->hzm;
    n = hzm->n_zones;
    z = hzm->zones;
    for (best = 0x1000000; n > 0; n--, z++) {
        d = zone_distance(z, pos, best);
        if (d < best) {
            best = d;
            found = n;
        }
    }
    if (found < 0) {
        return 0;
    }
    return hzm->n_zones - found;
}

// Whether other is among the zone's links.
int zone_linked(hzd_handler *h, int zone, int other)
{
    unsigned char *links;
    int i, n;

    links = h->hzm->zones[zone].links;
    for (i = 6; i > 0; i--) {
        n = *links++;
        if (n == 255) {
            break;
        }
        if (n == other) {
            return 1;
        }
    }
    return 0;
}

// zone_steps from the handler's table; 255 when either zone is none.
int zone_steps_between(hzd_handler *h, int a, int b)
{
    if (a == 255 || b == 255) {
        return 255;
    }
    return zone_steps(h->route, a, b, h->hzm->n_zones);
}

// Copies the zone's links into out, the ending 255 too; returns how many.
int zone_links(hzd_handler *h, int zone, int *out)
{
    unsigned char *links;
    int i, n;

    links = h->hzm->zones[zone].links;
    for (i = 0; i < 6; i++) {
        n = *links++;
        out[i] = n;
        if (n == 255) {
            break;
        }
    }
    return i;
}

// The link of from with the fewest steps to to (the first of equals); from if none is fewer than 255.
int zone_next(hzd_handler *h, int from, int to)
{
    unsigned char *links;
    int i, n, d, best, next, count;

    if (from == to) {
        return to;
    }
    best = 255;
    next = from;
    count = h->hzm->n_zones;
    links = h->hzm->zones[from].links;
    for (i = 6; i > 0; i--) {
        n = *links++;
        if (n == 255) {
            break;
        }
        d = zone_steps(h->route, n, to, count);
        if (d < best) {
            best = d;
            next = n;
        }
    }
    return next;
}

// As zone_next, the last of equals.
int zone_next_last(hzd_handler *h, int from, int to)
{
    unsigned char *links;
    int i, n, d, best, next, count;

    if (from == to) {
        return to;
    }
    best = 255;
    next = from;
    count = h->hzm->n_zones;
    links = h->hzm->zones[from].links;
    for (i = 6; i > 0; i--) {
        n = *links++;
        if (n == 255) {
            break;
        }
        d = zone_steps(h->route, n, to, count);
        if (d <= best) {
            best = d;
            next = n;
        }
    }
    return next;
}

// The address of the point, from the address it had: its zones, the zones linked to them, the span
// of the two, else the nearest zone.
int zone_locate(hzd_handler *h, SVECTOR *pos, int addr)
{
    hzd_zone *za, *zb;
    int a, b, r, lo, hi;

    a = addr & 0xFF;
    b = (addr >> 8) & 0xFF;
    if (b == 255) {
        b = a;
    }
    if (a == b) {
        if (a != 255) {
            za = &h->hzm->zones[a];
            if (zone_contains(za, pos)) {
                goto done;
            }
            r = zone_pair_link_containing(h, za, pos);
            if (r >= 0) {
                b = r;
                goto done;
            }
        }
    } else {
        za = &h->hzm->zones[a];
        if (zone_contains(za, pos)) {
            b = a;
            goto done;
        }
        zb = &h->hzm->zones[b];
        if (zone_contains(zb, pos)) {
            a = b;
            goto done;
        }
        r = zone_link_containing(h, za, pos);
        if (r >= 0 || (r = zone_link_containing(h, zb, pos)) >= 0) {
            a = r;
            b = a;
            goto done;
        }
        if (zone_pair_contains(za, zb, pos)) {
            return addr;
        }
        r = zone_pair_link_containing(h, za, pos);
        if (r >= 0) {
            b = r;
            goto done;
        }
        r = zone_pair_link_containing(h, zb, pos);
        if (r >= 0) {
            a = r;
            goto done;
        }
    }
    a = zone_nearest(h, pos);
    b = 255;
done:
    lo = a;
    hi = b;
    if (hi < lo) {
        lo = b;
        hi = a;
    }
    return (lo & 0xFF) | ((hi & 0xFF) << 8);
}

// 0 the same place, 1 a zone that is one end of the other's pair, 2 next to each other (linked or sharing
// a zone), 3 apart.
int zone_relation(hzd_handler *h, int addr1, int addr2)
{
    int a1, b1, a2, b2;

    b1 = (addr1 >> 8) & 0xFF;
    b2 = (addr2 >> 8) & 0xFF;
    a1 = addr1 & 0xFF;
    a2 = addr2 & 0xFF;
    if (b1 == 255) {
        b1 = a1;
    }
    if (b2 == 255) {
        b2 = a2;
    }
    if (a1 == b1) {
        if (a2 == b2) {
            if (b1 == b2) {
                return 0;
            }
            if (zone_linked(h, b1, b2)) {
                return 2;
            }
        } else if (b1 == a2 || b1 == b2) {
            return 1;
        }
    } else if (a2 == b2) {
        if (a1 == b2 || b1 == b2) {
            return 1;
        }
    } else {
        if (a1 == a2 && b1 == b2) {
            return 0;
        }
        if (a1 == a2 || a1 == b2 || b1 == a2 || b1 == b2) {
            return 2;
        }
    }
    return 3;
}

// The zone to go to from one address toward another: the next zone (zone_next), or the end of a pair
// nearer the target, by steps and then by distance from pos. From with a high byte of 255 gives its low byte.
int zone_step(hzd_handler *h, int from, int to, SVECTOR *pos)
{
    int fa, fb, ta, tb, da, db, ea, eb;

    fa = zone_lo(from);
    ta = zone_lo(to);
    fb = zone_hi(from);
    tb = zone_hi(to);
    if (fb == 255) {
        return fa;
    }
    if (fa == fb) {
        if (fa == ta || fa == tb) {
            return fa;
        }
        if (tb != ta && ta != 255) {
            ea = zone_steps_between(h, fa, ta);
            eb = zone_steps_between(h, fa, tb);
            if (eb < ea) {
                ta = tb;
            }
        }
        return zone_next(h, fa, ta);
    }
    da = zone_steps_between(h, fa, ta);
    db = zone_steps_between(h, fb, ta);
    if (ta != tb && tb != 255) {
        ea = zone_steps_between(h, fa, tb);
        eb = zone_steps_between(h, fb, tb);
        if (ea < da) {
            da = ea;
        }
        if (eb < db) {
            db = eb;
        }
    }
    if (da == db) {
        da = zone_distance(&h->hzm->zones[fa], pos, 0x7F000000);
        db = zone_distance(&h->hzm->zones[fb], pos, 0x7F000000);
    }
    if (db < da) {
        fa = fb;
    }
    return fa;
}

// As zone_step, with zone_next_last.
int zone_step_last(hzd_handler *h, int from, int to, SVECTOR *pos)
{
    int fa, fb, ta, tb, da, db, ea, eb;

    fa = zone_lo(from);
    ta = zone_lo(to);
    fb = zone_hi(from);
    tb = zone_hi(to);
    if (fb == 255) {
        return fa;
    }
    if (fa == fb) {
        if (fa == ta || fa == tb) {
            return fa;
        }
        if (tb != ta && ta != 255) {
            ea = zone_steps_between(h, fa, ta);
            eb = zone_steps_between(h, fa, tb);
            if (eb < ea) {
                ta = tb;
            }
        }
        return zone_next_last(h, fa, ta);
    }
    da = zone_steps_between(h, fa, ta);
    db = zone_steps_between(h, fb, ta);
    if (ta != tb && tb != 255) {
        ea = zone_steps_between(h, fa, tb);
        eb = zone_steps_between(h, fb, tb);
        if (ea < da) {
            da = ea;
        }
        if (eb < db) {
            db = eb;
        }
    }
    if (da == db) {
        da = zone_distance(&h->hzm->zones[fa], pos, 0x7F000000);
        db = zone_distance(&h->hzm->zones[fb], pos, 0x7F000000);
    }
    if (db < da) {
        fa = fb;
    }
    return fa;
}

// The links' costs summed along the route from one zone to another; 100000 when it stops short.
int zone_route_cost(hzd_handler *h, int from, int to)
{
    hzd_header *hzm;
    hzd_zone *z;
    int count, total, best, next, cost, i, n, d;

    hzm = h->hzm;
    count = hzm->n_zones;
    total = 0;
    while (from != to) {
        best = 255;
        next = from;
        cost = 0;
        z = &hzm->zones[from];
        for (i = 0; i < 6; i++) {
            n = z->links[i];
            if (n == 255) {
                break;
            }
            d = zone_steps(h->route, n, to, count);
            if (d < best) {
                best = d;
                next = n;
                cost = z->costs[i];
            }
        }
        total += cost;
        if (next == from) {
            printf(" no reach zone from %d to %d \n", from, to);
            total = 100000;
            break;
        }
        from = next;
    }
    return total;
}

// Where the route to to gets before its costs pass limit.
int zone_route_reach(hzd_handler *h, int from, int to, int limit)
{
    hzd_header *hzm;
    hzd_zone *z;
    int count, total, best, next, cost, i, n, d;

    hzm = h->hzm;
    count = hzm->n_zones;
    total = 0;
    while (from != to) {
        best = 255;
        next = from;
        cost = 0;
        z = &hzm->zones[from];
        for (i = 0; i < 6; i++) {
            n = z->links[i];
            if (n == 255) {
                break;
            }
            d = zone_steps(h->route, n, to, count);
            if (d < best) {
                best = d;
                next = n;
                cost = z->costs[i];
            }
        }
        total += cost;
        if (total > limit) {
            return from;
        }
        if (next == from) {
            printf("over no reach zone from %d to %d \n", from, to);
            return from;
        }
        from = next;
    }
    return from;
}

// As zone_route_reach, but past limit it goes on while the zone's centre is on screen.
int zone_route_reach_hidden(hzd_handler *h, int from, int to, int limit)
{
    hzd_header *hzm;
    hzd_zone *z;
    SVECTOR v;
    int total, count, best, next, cost, i, n, d;

    hzm = h->hzm;
    total = 0;
    count = hzm->n_zones;
    while (from != to) {
        best = 255;
        next = from;
        cost = 0;
        z = &hzm->zones[from];
        for (i = 0; i < 6; i++) {
            n = z->links[i];
            if (n == 255) {
                break;
            }
            d = zone_steps(h->route, n, to, count);
            if (d < best) {
                best = d;
                next = n;
                cost = z->costs[i];
            }
        }
        total += cost;
        if (total > limit) {
            v.vx = z->x;
            v.vy = z->y;
            v.vz = z->z;
            geom_mark_visible(&v, 1);
            if (!v.pad) {
                return from;
            }
        }
        if (next == from) {
            printf("bound no reach zone from %d to %d \n", from, to);
            return from;
        }
        from = next;
    }
    return from;
}

// zone_contains for zone number zone.
int zone_contains_point(hzd_handler *h, SVECTOR *pos, int zone)
{
    return zone_contains(&h->hzm->zones[zone], pos);
}

// zone_links.
int zone_get_links(hzd_handler *h, int zone, int *out)
{
    return zone_links(h, zone, out);
}

// The link of from with the most steps to to; *steps gets those steps less 1.
int zone_farthest_link(hzd_handler *h, int from, int to, int *steps)
{
    unsigned char *links;
    int i, n, d, best, next, count;

    if (from == to) {
        return to;
    }
    best = 0;
    next = from;
    count = h->hzm->n_zones;
    links = h->hzm->zones[from].links;
    for (i = 6; i > 0; i--) {
        n = *links++;
        if (n == 255) {
            break;
        }
        d = zone_steps(h->route, n, to, count);
        if (d > best) {
            best = d;
            next = n;
        }
    }
    *steps = best - 1;
    return next;
}

// The fewest steps to to from a link of from.
int zone_link_steps(hzd_handler *h, int from, int to)
{
    unsigned char *links;
    int i, n, d, best, count;

    if (from == to) {
        return to;
    }
    best = 255;
    count = h->hzm->n_zones;
    links = h->hzm->zones[from].links;
    for (i = 6; i > 0; i--) {
        n = *links++;
        if (n == 255) {
            break;
        }
        d = zone_steps(h->route, n, to, count);
        if (d < best) {
            best = d;
        }
    }
    return best;
}
