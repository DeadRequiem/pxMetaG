// Collision files (hzm, type 'h') and the handlers made from them: hzd.c loads and makes them, route.c the route table.
// floor.c, line.c, radius.c and traparea.c test against them.
// Pointer fields in the file hold offsets in it until HZD_LoadInitHzd makes them pointers.
#ifndef HZD_H
#define HZD_H

// Field order as the collision code keeps points in the scratchpad.
typedef struct {
    short x, z, y;
} xzy_vec;

typedef struct {
    short x, y, z;
} xyz_vec;

// Loaded as one word into a GTE screen register (SXY) for 2D tests.
typedef struct {
    short x, z;
} xz_pair;

// Two ends, each x, z, y and the height above y: a wall, or the box of a floor or a named entry.
// aligned (4): records are copied as four words (lw/sw).
typedef struct hzd_rec {
    short x0, z0, y0, h0;
    short x1, z1, y1, h1;
} __attribute__ ((aligned (4))) hzd_rec;

// A floor's corner.
typedef struct {
    short x, z, y, n;
} hzd_corner;

// 48 bytes. box.h0: bit 1 the box is its shape, bit 2 level (height box.y0); the high byte is floor_hit_flags'.
// v: four corners; v[0..2].n hold the normal's x, z, y.
typedef struct hzd_floor {
    hzd_rec box;
    hzd_corner v[4];
} hzd_floor;

// 0x20 bytes. Up to the first with name[13] == 255: trap areas (traparea.c), the name cut at its first space, code
// its name_code.
// From that one on: camera areas (HZD_CheckBehindTrap), whose name holds six halfwords, the camera's turn and eye.
typedef struct {
    hzd_rec box;
    unsigned char name[14];
    unsigned short code;
} hzd_named;

typedef struct {
    short n_named;
    short n_walls;
    short n_floors;
    short level_from;                   // the last level_from walls keep their first end's height; the rest are
                                        // interpolated
    void *walls;                        // hzd_rec
    void *floors;                       // hzd_floor
    hzd_named *named;
    unsigned char *wall_flags;          // a flag byte per wall, then a crossing-code byte per wall
} hzd_area;

// 24 bytes: a box of its own (centre x, z; height y), its links and what each costs along a route.
typedef struct {
    short x, z, y;
    short wx, wz;                       // half-widths in x and z
    unsigned char links[6];             // the zones next to it, 255 after the last
    unsigned char costs[6];             // per link
    short map_z;                        // the z number of its map (map_find_zone takes 1 << it)
} hzd_zone;

typedef struct {
    unsigned short f00;                 // dog.c's routes: how many points
    short f02;
    int f04;                            // an offset in the file, made an address
} hzd_entry;

typedef struct {
    union {
        short version;                  // in the file: 2 or more
        unsigned char *route;           // once loaded: the route table, or 0
    } head;
    short f04;
    short f06;
    short f08;
    short n_areas;
    short n_zones;
    short n_entries;
    hzd_area *areas;
    hzd_zone *zones;
    hzd_entry *entries;
} hzd_header;

// 0x28 bytes, then its lists: walls and floors added after it is made, tested after the area's.
typedef struct {
    hzd_header *hzm;
    hzd_area *area;
    short maps;                         // the map's bits; trapcmd.c tests traps against them
    short n_walls;                      // walls added
    short n_floors;                     // floors added
    short n_left;                       // camera areas: entries from the first marked 255
    short max_floors;
    short max_walls;
    unsigned char *route;               // the file's route table
    hzd_named *end;                     // the first camera area
    void **floors;                      // max_floors pointers
    void **walls;                       // max_walls pointers
    unsigned char *wall_flags;          // max_walls flag bytes, then max_walls crossing-code bytes
} hzd_handler;

// hzd.c
void HZD_StartDaemon(void);
void hzd_name_codes(hzd_named *p, int n);
void hzd_relocate(hzd_entry *p, int n, int base);
int HZD_LoadInitHzd(void *data, int id);
hzd_handler *HZD_MakeHandler(hzd_header *hzm, int area, int max_walls, int max_floors);
void HZD_FreeHandler(hzd_handler *h);

// route.c
void route_distances(hzd_zone *zones, int n, int from, unsigned char *dist);
void HZD_MakeRoute(hzd_header *hzm, unsigned char *route);

// zone.c: zone numbers, and zone addresses (a zone or a pair of linked zones in two bytes)
unsigned char zone_steps(unsigned char *route, int a, int b, int n);
int zone_contains(hzd_zone *z, SVECTOR *pos);
int zone_pair_contains(hzd_zone *a, hzd_zone *b, SVECTOR *pos);
int zone_link_containing(hzd_handler *h, hzd_zone *z, SVECTOR *pos);
int zone_pair_link_containing(hzd_handler *h, hzd_zone *z, SVECTOR *pos);
int zone_distance(hzd_zone *z, SVECTOR *pos, int limit);
int zone_nearest(hzd_handler *h, SVECTOR *pos);
int zone_linked(hzd_handler *h, int zone, int other);
int zone_steps_between(hzd_handler *h, int a, int b);
int zone_links(hzd_handler *h, int zone, int *out);
int zone_next(hzd_handler *h, int from, int to);
int zone_next_last(hzd_handler *h, int from, int to);
int zone_locate(hzd_handler *h, SVECTOR *pos, int addr);
int zone_relation(hzd_handler *h, int addr1, int addr2);
int zone_step(hzd_handler *h, int from, int to, SVECTOR *pos);
int zone_step_last(hzd_handler *h, int from, int to, SVECTOR *pos);
int zone_route_cost(hzd_handler *h, int from, int to);
int zone_route_reach(hzd_handler *h, int from, int to, int limit);
int zone_route_reach_hidden(hzd_handler *h, int from, int to, int limit);
int zone_contains_point(hzd_handler *h, SVECTOR *pos, int zone);
int zone_get_links(hzd_handler *h, int zone, int *out);
int zone_farthest_link(hzd_handler *h, int from, int to, int *steps);
int zone_link_steps(hzd_handler *h, int from, int to);

// hzdadd.c (ours): walls and floors added while a stage runs
int hzd_add_wall(hzd_handler *h, hzd_rec *rec, int flags);
void hzd_remove_wall(hzd_handler *h, hzd_rec *rec);
void hzd_order_wall(hzd_rec *rec, hzd_rec *out);
int hzd_add_floor(hzd_handler *h, hzd_floor *floor);
void hzd_remove_floor(hzd_handler *h, hzd_floor *floor);

#endif
