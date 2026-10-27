// Loader of collision files ('h'), and the handlers for one area each.
#include "sdk.h"
#include "cache.h"
#include "mem.h"
#include "util.h"
#include "hzd.h"

void HZD_StartDaemon(void)
{
    cache_set_loader('h', HZD_LoadInitHzd);
}

void hzd_name_codes(hzd_named *p, int n)
{
    unsigned char *q;
    int i;

    while (--n >= 0) {
        if (p->name[13] == 255) {
            break;
        }
        q = p->name;
        for (i = 13; i > 0; i--) {
            if (*q == ' ') {
                break;
            }
            q++;
        }
        *q = 0;
        p->code = name_code(p->name);
        p++;
    }
}

void hzd_relocate(hzd_entry *p, int n, int base)
{
    while (--n >= 0) {
        p->f04 = base + p->f04;
        p++;
    }
}

int HZD_LoadInitHzd(void *data, int id)
{
    hzd_header *hzm;
    hzd_area *area;
    int i;

    hzm = data;
    if (hzm->head.version < 2) {
        printf("Warning:old version hzm\n");
    }
    hzm->head.route = 0;
    hzm->areas = (hzd_area *)((char *)hzm + (int)hzm->areas);
    hzm->zones = (hzd_zone *)((char *)hzm + (int)hzm->zones);
    hzm->entries = (hzd_entry *)((char *)hzm + (int)hzm->entries);
    hzd_relocate(hzm->entries, hzm->n_entries, (int)hzm);
    area = hzm->areas;
    for (i = hzm->n_areas; i > 0; i--, area++) {
        area->named = (hzd_named *)((char *)hzm + (int)area->named);
        area->walls = (char *)hzm + (int)area->walls;
        area->floors = (char *)hzm + (int)area->floors;
        area->wall_flags = (unsigned char *)hzm + (int)area->wall_flags;
        hzd_name_codes(area->named, area->n_named);
    }
    return 1;
}

hzd_handler *HZD_MakeHandler(hzd_header *hzm, int area, int max_walls, int max_floors)
{
    hzd_handler *h;
    hzd_area *a;
    hzd_named *p;
    unsigned char *route;
    int n, size, i;

    if (!hzm->head.route) {
        n = hzm->n_zones;
        if (n > 1) {
            size = (n - 1) * (n - 2) / 2 - 1; // with the + n below, n(n-1)/2: a byte per pair of zones
            route = mem_alloc_area2(size + n); // not checked for 0
            HZD_MakeRoute(hzm, route);
            hzm->head.route = route;
        }
    }
    h = mem_alloc_area2(sizeof(hzd_handler) + max_floors * 4 + max_walls * 4 + max_walls * 2);
    if (h) {
        h->floors = (void **)(h + 1);
        h->walls = h->floors + max_floors;
        h->wall_flags = (unsigned char *)(h->walls + max_walls);
        h->max_walls = max_walls;
        h->max_floors = max_floors;
        h->hzm = hzm;
        a = &hzm->areas[area];
        h->area = a;
        h->n_walls = 0;
        h->n_floors = 0;
        h->route = hzm->head.route;
        p = a->named;
        for (i = a->n_named; i > 0; i--, p++) {
            if (p->name[13] == 255) {
                break;
            }
        }
        h->n_left = i;
        h->end = p;
    }
    return h;
}

void HZD_FreeHandler(hzd_handler *h)
{
    if (h) {
        mem_free_area2((char *)h);
    }
}
