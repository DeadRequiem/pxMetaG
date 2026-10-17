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

// 48 bytes. box.h0: bit 1 the box is its shape, bit 2 level (height box.y0); the high byte is floor_hit_flags'.
// v: four corners; v[0..2].n hold the normal's x, z, y.
typedef struct hzd_floor {
    hzd_rec box;
    struct {
        short x, z, y, n;
    } v[4];
} hzd_floor;

// 0x20 bytes. Up to the first with name[13] == 255: trap areas (traparea.c), the name cut at its first space, code its name_code.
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
    short level_from;                   // the last level_from walls keep their first end's height; the rest are interpolated
    void *walls;                        // hzd_rec
    void *floors;                       // hzd_floor
    hzd_named *named;
    unsigned char *wall_flags;          // a flag byte per wall, then a crossing-code byte per wall
} hzd_area;

typedef struct {
    char f00[10];
    unsigned char links[6];             // the zones next to it, 255 after the last
    char f10[8];
} hzd_zone;

typedef struct {
    int f00;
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

#endif
