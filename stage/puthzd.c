// Put hzd: the walls and floors of a collision file ('h', its first area) in the map's collision while it lives,
// moved by 'p' if given (as copies); the second of its two messages ("k") ends it and the C4s and mines on them.
#include "sdk.h"
#include "actor.h"
#include "cache.h"
#include "mem.h"
#include "map.h"
#include "hzd.h"
#include "gcl.h"
#include "stageutil.h"

typedef struct {
    actor head;
    int map;
    int name;
    int moved;
    SVECTOR pos;
    hzd_header *hzm;
    hzd_area *area;
    hzd_handler *hzd;
    int n_floors;
    int n_walls;
    hzd_rec *walls;                     // the area's, or with 'p' moved copies, the floors after them
    hzd_floor *floors;
} puthzd_work;

extern int GM_CurrentMap;
// In each stage's data:
extern unsigned short puthzd_messages[2];       // 0xD182 (word not found), 0x006B "k"
extern char puthzd_file[];                      // "puthzd.c"


void puthzd_add(puthzd_work *work, hzd_area *area);
void puthzd_remove(puthzd_work *work, hzd_area *area);
void puthzd_move(puthzd_work *work, hzd_area *area);

void puthzd_act(puthzd_work *work)
{
    GM_CurrentMap = work->map;
    if (message_which(work->name, 2, puthzd_messages) == 1) {
        hzd_clear_placed(work->n_walls, work->walls, work->n_floors, work->floors);
        GV_DestroyActor(&work->head);
    }
}

void puthzd_die(puthzd_work *work)
{
    puthzd_remove(work, work->area);
    if (work->moved) {
        mem_free_area2((char *)work->walls);
    }
}

int puthzd_init(puthzd_work *work, int name, int map)
{
    work->map = map;
    GM_CurrentMap = map;
    work->name = name;
    work->hzd = map_from_bits(work->map)->hzd;
    if (GCL_GetOption('p')) {
        work->moved = 1;
        parse_vector(parse_next(), (short *)&work->pos);
    }
    if (!GCL_GetOption('h')) {
        return 0;
    }
    work->hzm = GV_GetCache(cache_id(parse_int(parse_next()), 'h'));
    work->area = work->hzm->areas;
    work->n_walls = work->area->n_walls;
    work->n_floors = work->area->n_floors;
    if (work->moved) {
        work->walls = mem_alloc_area2((work->n_floors * 3 + work->n_walls) * 16);
        work->floors = (hzd_floor *)&work->walls[work->n_walls];
        puthzd_move(work, work->area);
    } else {
        work->walls = work->area->walls;
        work->floors = work->area->floors;
    }
    puthzd_add(work, work->area);
    return 0;
}

void *puthzd_new(int name, int map)
{
    puthzd_work *work;

    work = actor_new(5, sizeof(puthzd_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)puthzd_act, (actor_routine)puthzd_die, puthzd_file);
        if (puthzd_init(work, name, map) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}

// Each wall with its flag byte and its crossing-code byte from the area.
void puthzd_add(puthzd_work *work, hzd_area *area)
{
    hzd_rec *wall;
    hzd_floor *floor;
    unsigned char *flags;
    unsigned char *codes;
    int n;

    wall = work->walls;
    flags = area->wall_flags;
    codes = flags + area->n_walls;
    for (n = work->n_walls; n > 0; n--) {
        hzd_add_wall(work->hzd, wall, *flags | (*codes << 8));
        wall++;
        flags++;
        codes++;
    }
    floor = work->floors;
    for (n = work->n_floors; n > 0; n--) {
        hzd_add_floor(work->hzd, floor);
        floor++;
    }
}

void puthzd_remove(puthzd_work *work, hzd_area *area)
{
    hzd_rec *wall;
    hzd_floor *floor;
    int n;

    wall = work->walls;
    for (n = work->n_walls; n > 0; n--) {
        hzd_remove_wall(work->hzd, wall);
        wall++;
    }
    floor = work->floors;
    for (n = work->n_floors; n > 0; n--) {
        hzd_remove_floor(work->hzd, floor);
        floor++;
    }
}

void puthzd_move(puthzd_work *work, hzd_area *area)
{
    hzd_rec *src;
    hzd_rec *wall;
    hzd_floor *fsrc;
    hzd_floor *floor;
    int x;
    int y;
    int z;
    int n;

    src = area->walls;
    wall = work->walls;
    x = work->pos.vx;
    y = work->pos.vy;
    z = work->pos.vz;
    for (n = work->n_walls; n > 0; n--) {
        *wall = *src++;
        wall->x0 += x;
        wall->y0 += y;
        wall->z0 += z;
        wall->x1 += x;
        wall->y1 += y;
        wall->z1 += z;
        wall++;
    }
    fsrc = area->floors;
    floor = work->floors;
    for (n = work->n_floors; n > 0; n--) {
        *floor = *fsrc++;
        floor->box.x0 += x;
        floor->box.y0 += y;
        floor->box.z0 += z;
        floor->box.x1 += x;
        floor->box.y1 += y;
        floor->box.z1 += z;
        floor->v[0].x += x;
        floor->v[0].y += y;
        floor->v[0].z += z;
        floor->v[1].x += x;
        floor->v[1].y += y;
        floor->v[1].z += z;
        floor->v[2].x += x;
        floor->v[2].y += y;
        floor->v[2].z += z;
        floor->v[3].x += x;
        floor->v[3].y += y;
        floor->v[3].z += z;
        floor++;
    }
}
