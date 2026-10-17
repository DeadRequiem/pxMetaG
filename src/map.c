// The stage's maps: each a record with its bit, its collision handler, its fixed lights and the models shown
// while it is in use. The script's mapdef and map commands make them and choose those in use, which give the
// groups shown, the lights and the collision areas tested.

#include "sdk.h"
#include "cache.h"
#include "chanl.h"
#include "control.h"
#include "dg.h"
#include "dgobj.h"
#include "error.h"
#include "gcl.h"
#include "geom.h"
#include "hzd.h"
#include "light.h"
#include "map.h"
#include "prim.h"
#include "pshade.h"
#include "trapcmd.h"

extern int map_shown;
extern int dg_shown_groups;

map_record *map_iter;                   // map_next_hzd's place
int map_obj_count;
int map_count;
int map_changed;                        // 0, or 1 + how the maps shown are to be set up again

dg_obj *map_objs[32];
map_record map_records[16];

// The maps in use set up: their groups shown, their areas tested, the fixed lights of each model shown (and,
// if shade, each model's shading).
void map_update_shown(int shade)
{
    map_record *m;
    dg_obj **o;
    int *lights;
    int i, k, shown, areas;

    m = map_records;
    light_clear_fixed();
    shown = 0;
    areas = 0;
    for (i = map_count; i > 0; m++, i--) {
        if (!m->added) {
            continue;
        }
        shown |= m->bits;
        for (k = map_obj_count, o = map_objs; k > 0; k--, o++) {
            if (!(m->bits & (*o)->groups)) {
                continue;
            }
            lights = m->lights;
            if (lights) {
                light_add_fixed((dg_light *)(lights + 1), lights[0]);
                if (shade) {
                    pshade_obj(*o, (dg_light *)(lights + 1), lights[0]);
                }
            } else {
                light_add_fixed(0, 0);
                if (shade) {
                    pshade_obj(*o, 0, 0);
                }
            }
        }
        areas |= 1 << (m->hzd->area - m->hzd->hzm->areas);
    }
    if (!shown) {
        assertion_failed("map.c", 126);
    }
    map_shown = shown;
    dg_shown_groups = shown;
    map_hzd_areas = areas;
    trap_clear(shown);
}

// A new map of the given number.
map_record *map_new(int id)
{
    map_record *m;
    int i;

    if (map_count >= 16) {
        assertion_failed("map.c", 145);
    }
    for (i = map_count, m = map_records; i > 0; i--, m++) {
        if (id == m->id) {
            assertion_failed("map.c", 148);
        }
    }
    m->id = id;
    m->added = 0;
    m->bits = 1 << map_count;
    map_count++;
    return m;
}

// A map's model ('k' file) made an object and shown in its group.
void map_add_obj(int code, map_record *m)
{
    void *model;
    dg_obj *obj;
    int *lights;

    model = GV_GetCache(cache_id(code, 'k'));
    if (!model) {
        assertion_failed("map.c", 174);
    }
    obj = dgobj_make(model, 0x57, 0);
    if (!obj) {
        assertion_failed("map.c", 177);
    }
    geom_set_matrix(&prim_identity);
    geom_read_matrix((MATRIX *)obj);
    lights = m->lights;
    if (lights) {
        pshade_obj(obj, (dg_light *)(lights + 1), lights[0]);
    } else {
        pshade_obj(obj, 0, 0);
    }
    chanl_queue_obj(obj);
    obj->groups = m->bits;
    if (map_obj_count >= 32) {
        assertion_failed("map.c", 192);
    }
    map_objs[map_obj_count] = obj;
    map_obj_count++;
}

// A map's collision handler from its 'h' file. Its maps are set before the handler is asserted (a write to 0x08
// first if there is none).
hzd_handler *map_make_handler(int code, int area, int bits, int max_walls, int max_floors)
{
    hzd_header *hzm;
    hzd_handler *h;

    hzm = GV_GetCache(cache_id(code, 'h'));
    if (!hzm) {
        assertion_failed("map.c", 208);
    }
    h = HZD_MakeHandler(hzm, area, max_walls, max_floors);
    h->maps = bits;
    if (!h) {
        assertion_failed("map.c", 211);
    }
    return h;
}

// Each frame: the maps shown set up again if they changed.
void map_update(void)
{
    if (map_changed) {
        map_update_shown(map_changed - 1);
        map_changed = 0;
    }
}

void GM_DieMap(void)
{
    map_record *m;
    int i;

    for (i = map_count, m = map_records; i > 0; i--, m++) {
        if (m->hzd) {
            HZD_FreeHandler(m->hzd);
        }
    }
}

// The maps' models taken off the screen and freed.
void map_free_objs(void)
{
    dg_obj **o;
    int k;

    for (k = map_obj_count, o = map_objs; k > 0; k--, o++) {
        if (*o) {
            chanl_dequeue_obj(*o);
            pshade_free(*o);
            dgobj_free(*o);
        }
        *o = 0;
    }
    map_obj_count = 0;
}

// No maps.
void map_init(void)
{
    dg_obj **o;
    int i;

    for (o = map_objs, i = 32; i > 0; i--, o++) {
        *o = 0;
    }
    map_obj_count = 0;
    map_count = 0;
    map_changed = 0;
}

// The script's mapdef command: the map's number, then d (its handler's walls and floors), h (the collision
// file and area), l (the lights' file), k (models), z (bits).
map_record *map_def(void)
{
    map_record *m;
    int walls, floors, code;

    m = map_new(parse_next_int());
    if (GCL_GetOption('d')) {
        walls = parse_next_int();
        floors = parse_next_int();
    } else {
        walls = 48;
        floors = 24;
    }
    if (!GCL_GetOption('h')) {
        printf("no hzd\n");
        return 0;
    }
    code = parse_next_int();
    m->hzd = map_make_handler(code, parse_next_int(), m->bits, walls, floors);
    if (GCL_GetOption('l')) {
        m->lights = GV_GetCache(cache_id(parse_next_int(), 'l'));
    } else {
        m->lights = 0;
    }
    if (GCL_GetOption('k')) {
        while (parse_next()) {
            map_add_obj(parse_next_int(), m);
        }
    }
    m->zones = 0;
    if (GCL_GetOption('z')) {
        while (parse_next()) {
            m->zones |= 1 << parse_next_int();
        }
    }
    return m;
}

// A map from one file code: its collision, lights and model.
void map_load(int id, int code)
{
    map_record *m;

    printf("set map %d\n", id);
    m = map_new(id);
    m->hzd = map_make_handler(code, 0, m->bits, 48, 24);
    m->lights = GV_GetCache(cache_id(code, 'l'));
    map_add_obj(code, m);
}

// The script's maps, each a number and a file code.
map_record *map_load_list(void)
{
    int id;

    while (parse_next()) {
        id = parse_next_int();
        map_load(id, parse_next_int());
    }
    return map_records;
}

// A map put in use; whether there is one of that number.
int map_add(int id)
{
    map_record *m;
    int i;

    for (i = map_count, m = map_records; i > 0; i--, m++) {
        if (m->id == id) {
            printf("add map %d\n", m->bits);
            m->added = 1;
            map_changed = 1;
            return 1;
        }
    }
    printf("addmap : not found map %d\n", id);
    return 0;
}

// A map taken out of use.
int map_del(int id)
{
    map_record *m;
    int i;

    for (i = map_count, m = map_records; i > 0; i--, m++) {
        if (m->id == id) {
            printf("del map %d\n", m->bits);
            m->added = 0;
            map_changed = 1;
            return 1;
        }
    }
    printf("delmap: not found map %d\n", id);
    return 0;
}

// The maps in use: only those the script gives.
int map_set_list(int shade)
{
    map_record *m;
    int i;

    for (i = map_count, m = map_records; i > 0; i--, m++) {
        m->added = 0;
    }
    while (parse_next()) {
        map_add((unsigned short)parse_next_int());
    }
    map_changed = shade + 1;
    return 0;
}

// The last map whose bit is in the bits (map i's bit is 1 << i).
map_record *map_from_bits(int bits)
{
    map_record *m, *r;
    int i;

    m = map_records;
    r = 0;
    for (i = map_count; i > 0; i--, m++) {
        if (!bits) {
            break;
        }
        if (bits & 1) {
            r = m;
        }
        bits >>= 1;
    }
    return r;
}

// The map of a number.
map_record *map_find(int id)
{
    map_record *m;
    int i;

    for (i = map_count, m = map_records; i > 0; i--, m++) {
        if (m->id == id) {
            return m;
        }
    }
    return 0;
}

// Whether a map is in use.
int map_in_use(map_record *map)
{
    map_record *m;
    int i;

    for (i = map_count, m = map_records; i > 0; i--, m++) {
        if (m == map && m->added) {
            return 1;
        }
    }
    return 0;
}

// The handlers of the maps in use, one by one: 0 starts, 0 ends.
hzd_handler *map_next_hzd(hzd_handler *prev)
{
    int n;

    if (!prev) {
        map_iter = map_records;
    } else {
        map_iter++;
    }
    for (n = map_count - (map_iter - map_records); n > 0; n--) {
        if (map_iter->added) {
            return map_iter->hzd;
        }
        map_iter++;
    }
    return 0;
}

// The first map with one of the zones (mapdef's z) in the bits.
map_record *map_find_zone(int bits)
{
    map_record *m;
    int i;

    for (i = map_count, m = map_records; i > 0; i--, m++) {
        if (m->zones & bits) {
            return m;
        }
    }
    return 0;
}

// A model's shading again from its map's lights.
void map_reshade_obj(dg_obj *obj)
{
    map_record *m;
    int *lights;

    m = map_from_bits(obj->groups);
    if (!m) {
        printf("Reshade NULL map\n");
    }
    lights = m->lights;
    if (lights) {
        pshade_obj(obj, (dg_light *)(lights + 1), lights[0]);
    }
}

// Every map model's shading again.
void map_reshade_all(void)
{
    dg_obj **o;
    int k;

    for (k = map_obj_count, o = map_objs; k > 0; k--) {
        map_reshade_obj(*o++);
    }
}
