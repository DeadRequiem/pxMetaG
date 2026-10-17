// Route table of a collision file's zones: for each pair, the steps between them through the zones' links.
#include "sdk.h"
#include "mem.h"
#include "hzd.h"

typedef struct {
    int n;
    unsigned char zones[60];            // at most 60 zones a step; not checked
} route_list;

void route_distances(hzd_zone *zones, int n, int from, unsigned char *dist)
{
    route_list lists[2];
    route_list *cur, *next;
    unsigned char *links;
    int i, j, k, z, step, count;

    for (i = 0; i < n; i++) {
        dist[i] = 255;
    }
    cur = &lists[0];
    next = &lists[1];
    dist[from] = 0;
    cur->n = 1;
    cur->zones[0] = from;
    step = 1;
    count = 1;
    do {
        k = 0;
        for (i = 0; i < count; i++) {
            links = zones[cur->zones[i]].links;
            for (j = 0; j < 6; j++) {
                z = *links++;
                if (z == 255) {
                    break;
                }
                if (dist[z] > step) {
                    dist[z] = step;
                    next->zones[k++] = z;
                }
            }
        }
        next->n = k;
        cur = &lists[step & 1];
        next = &lists[1 - (step & 1)];
        count = cur->n;
        step++;
    } while (count > 0);
}

// Layout: for each zone i in turn, a byte for each later zone j, its distance from i.
void HZD_MakeRoute(hzd_header *hzm, unsigned char *route)
{
    hzd_zone *zones;
    unsigned char *dist, *out;
    int n, i, j;

    n = hzm->n_zones;
    zones = hzm->zones;
    if (n <= 0) {
        return;
    }
    dist = mem_alloc_area2(n);
    if (!dist) {
        return;
    }
    out = route;
    for (i = 0; i < n; i++) {
        route_distances(zones, n, i, dist);
        for (j = i + 1; j < n; j++) {
            *out++ = dist[j];
        }
    }
    mem_free_area2((char *)dist);
}
