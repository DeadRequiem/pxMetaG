// The cargo containers of Vulcan Raven's warehouse (s15a, s15c): their walls dent under fire and four doors
// break open, each dropping the item behind it.
#include "sdk.h"
#include "actor.h"
#include "mem.h"
#include "dg.h"
#include "object.h"
#include "target.h"
#include "hzd.h"
#include "control.h"
#include "map.h"
#include "geom.h"
#include "light.h"
#include "sound.h"
#include "gamed.h"
#include "gcl.h"
#include "item.h"
#include "vibrate.h"
#include "util.h"
#include "stageobj.h"

// A wall piece: 72 in a 3 by 3 grid of containers, 8 to a container (2 high, front and back, 2 across).
typedef struct {
    target *target;                     // hit area n's for n < 36 (its piece is (n / 4) * 8 + n % 4)
    gm_object objs[2];                  // its model, in slot dents % 2
    SVECTOR pos;
    SVECTOR rot;
    char unknown_5C[156 - 92];
} dyncon_part;

typedef struct {
    gm_object obj;
    char unknown_24[116 - 36];
} dyncon_piece;

typedef struct {
    gm_object obj;
    char unknown_24[100 - 36];
} dyncon_roof;

// The item behind a door, turning until the door has opened.
typedef struct {
    gm_object obj;
    SVECTOR *pos;                       // the door's flap's
    SVECTOR *rot;
    SVECTOR spin;
    SVECTOR offset;                     // from the flap
    MATRIX light[2];
    int state;                          // 0 shut in, 1 door opening, 2 to drop, 3 dropped
} dyncon_item;

typedef struct {
    short x0, z0, x1, z1;
} dyncon_rect;

typedef struct {
    actor head;
    int map;
    dyncon_part parts[72];
    int obj_on[144];                    // [n * 2 + slot]
    dyncon_piece pieces[8];             // the doors' panels, [n * 2] and [n * 2 + 1]
    int piece_on[8];
    dyncon_roof roofs[4];
    dyncon_item items[4];
    int idx[5][2];
    hzd_rec box_walls[5][2][4];
    hzd_floor box_floors[5][2][2];
    char unknown_3BFC[0x3C0C - 0x3BFC];
    SVECTOR box_size[2][2];
    int counts[36];                     // hits since the last dent
    int hits[36];                       // dents, 0 to 5
    int prev_hits[36];
    int hits_needed;                    // the 'c' option
    int models[6][6];                   // by kind and dents
    int kinds[36];
    int door_hit[4];                    // each door's hit area
    int timer[4];
    int stage[4];
    int can_hit[4];
    SVECTOR flap_move[4];               // door n's flap's speed, from stage 4 where it ends
    SVECTOR flap_turn[4];               // where its turn ends
    dyncon_rect rects[4];
    hzd_rec doors[4][2];
    int door_on[4];
    char unknown_4030[0x4040 - 0x4030];
    int gone[4];
    int mode;                           // the 's' option: 1 the fight; 2 and 3 rebuilt from saved dents
    int procs[3];                       // the 'f', 'g' and 'h' options, given the dents when it ends
    int saved[40];                      // the 'l', 'm' and 'n' options' dents
    char unknown_4100[0x4160 - 0x4100];
    int done[4];
} dyncon_work;

extern int GM_CurrentMap;
extern SVECTOR zero_vector;
extern SVECTOR gamed_player_pos;
extern SVECTOR noise_pos;
extern SVECTOR valcan_pos;
extern int valcan_last_state;
extern int dyncon_can_hit[4];
extern int dyncon_door_stage[4];
extern unsigned char dyncon_vibrate_a[];    // (0, 4), (127, 4)
extern unsigned char dyncon_vibrate_b[];    // (85, 4), (135, 8), (100, 10), (65, 12)
extern unsigned char dyncon_pan1[];         // "pan1"
extern unsigned char dyncon_pan2[];         // "pan2"
extern char dyncon_nikita_name[];           // "NIKITA MISSILE * 4"
extern char dyncon_c4_name[];               // "C4 * 2"
extern char dyncon_ration_name[];           // "RATION"
extern unsigned char dyncon_con_all[];      // "con_all"
extern unsigned char dyncon_con_uf0[];      // "con_uf0"
extern unsigned char dyncon_con_uf1[];      // "con_uf1"
extern unsigned char dyncon_con_uf2[];      // "con_uf2"
extern unsigned char dyncon_con_uf3[];      // "con_uf3"
extern unsigned char dyncon_con_ub0[];      // "con_ub0"
extern unsigned char dyncon_con_ub1[];      // "con_ub1"
extern unsigned char dyncon_con_ub2[];      // "con_ub2"
extern unsigned char dyncon_con_ub3[];      // "con_ub3"
extern unsigned char dyncon_con_ten[];      // "con_ten"
extern unsigned char dyncon_con_tf[];       // "con_tf"
extern unsigned char dyncon_con_tb[];       // "con_tb"
extern unsigned char dyncon_br5[];          // "br5"
extern unsigned char dyncon_br6[];          // "br6"
extern unsigned char dyncon_br7[];          // "br7"
extern unsigned char dyncon_br8[];          // "br8"
extern char dyncon_file[];                  // "dyncon.c"

void dyncon_build_box(hzd_rec *walls, hzd_floor *floors, MATRIX *m, SVECTOR *a, SVECTOR *b);

// A noise unless a louder or longer one is on.
static __inline__ void dyncon_noise(int level, int frames, SVECTOR *pos)
{
    if (level < gamed_noise_level) {
        return;
    }
    if (level == gamed_noise_level && frames < gamed_noise_frames) {
        return;
    }
    gamed_noise_level = level;
    gamed_noise_frames = frames;
    noise_pos = *pos;
}

// A plain object (no motion) of model, in the maps in use.
void dyncon_object(gm_object *obj, int model, int flags)
{
    mem_clear((char *)obj, sizeof(gm_object));
    obj->flags = flags;
    obj->map = GM_CurrentMap;
    obj->objs = stageobj_new(model, map_from_bits(GM_CurrentMap)->lights);
}

// As the comparisons are made: a kept unless b is less (MIN), greater (MAX).
#define MIN(a, b) ((a) > (b) ? (b) : (a))
#define MAX(a, b) ((a) < (b) ? (b) : (a))

// A floor corner copied as two words.
typedef struct {
    short a, b, c, d;
} __attribute__ ((aligned (4))) dyncon_corner;

// Box (a to b) turned by m as four walls (its sides, from its lowest x round) and two floors (bottom and
// top), each with its normal.
// Not built: kept as assembly until it matches (open-items.md).
void dyncon_build_box(hzd_rec *walls, hzd_floor *floors, MATRIX *m, SVECTOR *a, SVECTOR *b)
{
    VECTOR n;
    SVECTOR p[8];
    SVECTOR q[8];
    short x0, y0, z0, x1, y1, z1;
    int i, k, len;

    x0 = a->vx;
    y0 = a->vy;
    z0 = a->vz;
    z1 = b->vz;
    x1 = b->vx;
    y1 = b->vy;
    p[0].vx = x0;
    p[0].vy = y0;
    p[0].vz = z0;
    p[1].vx = x0;
    p[1].vy = y0;
    p[1].vz = z1;
    p[2].vx = x1;
    p[2].vy = y0;
    p[2].vz = z1;
    p[3].vx = x1;
    p[3].vy = y0;
    p[3].vz = z0;
    p[4].vx = x0;
    p[4].vy = y1;
    p[4].vz = z0;
    p[5].vx = x0;
    p[5].vy = y1;
    p[5].vz = z1;
    p[6].vx = x1;
    p[6].vy = y1;
    p[6].vz = z1;
    p[7].vx = x1;
    p[7].vy = y1;
    p[7].vz = z0;
    geom_set_matrix(m);
    geom_transform(p, p, 8);
    k = 0;
    q[0] = p[0];
    for (i = 0; i < 8; i++) {
        if (p[i].vx < q[0].vx || (p[i].vx == q[0].vx && p[i].vz < q[0].vz)) {
            k = i;
            q[0] = p[i];
        }
    }
    if (k >= 4) {
        k -= 4;
    }
    q[4] = q[0];
    q[0].vy = MIN(p[k].vy, p[k + 4].vy);
    q[4].vy = MAX(p[k].vy, p[k + 4].vy);
    k = 0;
    q[1] = p[0];
    for (i = 0; i < 8; i++) {
        if (p[i].vz > q[1].vz || (p[i].vz == q[1].vz && p[i].vx < q[1].vx)) {
            k = i;
            q[1] = p[i];
        }
    }
    if (k >= 4) {
        k -= 4;
    }
    q[5] = q[1];
    q[1].vy = MIN(p[k].vy, p[k + 4].vy);
    q[5].vy = MAX(p[k].vy, p[k + 4].vy);
    k = 0;
    q[2] = p[0];
    for (i = 0; i < 8; i++) {
        if (p[i].vx > q[2].vx || (p[i].vx == q[2].vx && p[i].vz > q[2].vz)) {
            k = i;
            q[2] = p[i];
        }
    }
    if (k >= 4) {
        k -= 4;
    }
    q[6] = q[2];
    q[2].vy = MIN(p[k].vy, p[k + 4].vy);
    q[6].vy = MAX(p[k].vy, p[k + 4].vy);
    k = 0;
    q[3] = p[0];
    for (i = 0; i < 8; i++) {
        if (p[i].vz < q[3].vz || (p[i].vz == q[3].vz && p[i].vx > q[3].vx)) {
            k = i;
            q[3] = p[i];
        }
    }
    if (k >= 4) {
        k -= 4;
    }
    q[7] = q[3];
    q[3].vy = MIN(p[k].vy, p[k + 4].vy);
    q[7].vy = MAX(p[k].vy, p[k + 4].vy);

    walls[0].x0 = q[0].vx;
    walls[0].z0 = q[0].vz;
    walls[0].y0 = q[0].vy;
    walls[0].h0 = q[4].vy - q[0].vy;
    walls[0].x1 = q[1].vx;
    walls[0].z1 = q[1].vz;
    walls[0].y1 = q[1].vy;
    walls[0].h1 = q[5].vy - q[1].vy;
    walls[1].x0 = q[1].vx;
    walls[1].z0 = q[1].vz;
    walls[1].y0 = q[1].vy;
    walls[1].h0 = q[5].vy - q[1].vy;
    walls[1].x1 = q[2].vx;
    walls[1].z1 = q[2].vz;
    walls[1].y1 = q[2].vy;
    walls[1].h1 = q[6].vy - q[2].vy;
    walls[2].x0 = q[3].vx;
    walls[2].z0 = q[3].vz;
    walls[2].y0 = q[3].vy;
    walls[2].h0 = q[7].vy - q[3].vy;
    walls[2].x1 = q[2].vx;
    walls[2].z1 = q[2].vz;
    walls[2].y1 = q[2].vy;
    walls[2].h1 = q[6].vy - q[2].vy;
    walls[3].x0 = q[0].vx;
    walls[3].z0 = q[0].vz;
    walls[3].y0 = q[0].vy;
    walls[3].h0 = q[4].vy - q[0].vy;
    walls[3].x1 = q[3].vx;
    walls[3].z1 = q[3].vz;
    walls[3].y1 = q[3].vy;
    walls[3].h1 = q[7].vy - q[3].vy;

    floors[0].v[0].x = q[0].vx;
    floors[0].v[0].z = q[0].vz;
    floors[0].v[0].y = q[0].vy;
    floors[0].v[1].x = q[3].vx;
    floors[0].v[1].z = q[3].vz;
    floors[0].v[1].y = q[3].vy;
    floors[0].v[2].x = q[2].vx;
    floors[0].v[2].z = q[2].vz;
    floors[0].v[2].y = q[2].vy;
    floors[0].v[3].x = q[1].vx;
    floors[0].v[3].z = q[1].vz;
    floors[0].v[3].y = q[1].vy;
    floors[0].v[3].n = 0;
    *(dyncon_corner *)&floors[0].box.x0 = *(dyncon_corner *)&floors[0].v[0];
    floors[0].box.h0 = 0;
    floors[0].box.x0 = MIN(floors[0].box.x0, floors[0].v[1].x);
    floors[0].box.x0 = MIN(floors[0].box.x0, floors[0].v[2].x);
    floors[0].box.x0 = MIN(floors[0].box.x0, floors[0].v[3].x);
    floors[0].box.z0 = MIN(floors[0].box.z0, floors[0].v[1].z);
    floors[0].box.z0 = MIN(floors[0].box.z0, floors[0].v[2].z);
    floors[0].box.z0 = MIN(floors[0].box.z0, floors[0].v[3].z);
    floors[0].box.y0 = MIN(floors[0].box.y0, floors[0].v[1].y);
    floors[0].box.y0 = MIN(floors[0].box.y0, floors[0].v[2].y);
    floors[0].box.y0 = MIN(floors[0].box.y0, floors[0].v[3].y);
    *(dyncon_corner *)&floors[0].box.x1 = *(dyncon_corner *)&floors[0].v[0];
    floors[0].box.h1 = 0;
    floors[0].box.x1 = MAX(floors[0].box.x1, floors[0].v[1].x);
    floors[0].box.x1 = MAX(floors[0].box.x1, floors[0].v[2].x);
    floors[0].box.x1 = MAX(floors[0].box.x1, floors[0].v[3].x);
    floors[0].box.z1 = MAX(floors[0].box.z1, floors[0].v[1].z);
    floors[0].box.z1 = MAX(floors[0].box.z1, floors[0].v[2].z);
    floors[0].box.z1 = MAX(floors[0].box.z1, floors[0].v[3].z);
    floors[0].box.y1 = MAX(floors[0].box.y1, floors[0].v[1].y);
    floors[0].box.y1 = MAX(floors[0].box.y1, floors[0].v[2].y);
    floors[0].box.y1 = MAX(floors[0].box.y1, floors[0].v[3].y);
    n.vx = ((floors[0].v[1].y - floors[0].v[0].y) * (floors[0].v[2].z - floors[0].v[1].z) -
            (floors[0].v[1].z - floors[0].v[0].z) * (floors[0].v[2].y - floors[0].v[1].y)) >> 16;
    n.vy = ((floors[0].v[1].z - floors[0].v[0].z) * (floors[0].v[2].x - floors[0].v[1].x) -
            (floors[0].v[1].x - floors[0].v[0].x) * (floors[0].v[2].z - floors[0].v[1].z)) >> 16;
    n.vz = ((floors[0].v[1].x - floors[0].v[0].x) * (floors[0].v[2].y - floors[0].v[1].y) -
            (floors[0].v[1].y - floors[0].v[0].y) * (floors[0].v[2].x - floors[0].v[1].x)) >> 16;
    len = SquareRoot0(n.vx * n.vx + n.vy * n.vy + n.vz * n.vz);
    if (len == 0) {
        len = 1;
    }
    floors[0].v[0].n = n.vx * 255 / len;
    floors[0].v[1].n = n.vz * 255 / len;
    floors[0].v[2].n = n.vy * 255 / len;

    floors[1].v[0].x = q[4].vx;
    floors[1].v[0].z = q[4].vz;
    floors[1].v[0].y = q[4].vy;
    floors[1].v[1].x = q[7].vx;
    floors[1].v[1].z = q[7].vz;
    floors[1].v[1].y = q[7].vy;
    floors[1].v[2].x = q[6].vx;
    floors[1].v[2].z = q[6].vz;
    floors[1].v[2].y = q[6].vy;
    floors[1].v[3].x = q[5].vx;
    floors[1].v[3].z = q[5].vz;
    floors[1].v[3].y = q[5].vy;
    floors[1].v[3].n = 0;
    *(dyncon_corner *)&floors[1].box.x0 = *(dyncon_corner *)&floors[1].v[0];
    floors[1].box.h0 = 0;
    floors[1].box.x0 = MIN(floors[1].box.x0, floors[1].v[1].x);
    floors[1].box.x0 = MIN(floors[1].box.x0, floors[1].v[2].x);
    floors[1].box.x0 = MIN(floors[1].box.x0, floors[1].v[3].x);
    floors[1].box.z0 = MIN(floors[1].box.z0, floors[1].v[1].z);
    floors[1].box.z0 = MIN(floors[1].box.z0, floors[1].v[2].z);
    floors[1].box.z0 = MIN(floors[1].box.z0, floors[1].v[3].z);
    floors[1].box.y0 = MIN(floors[1].box.y0, floors[1].v[1].y);
    floors[1].box.y0 = MIN(floors[1].box.y0, floors[1].v[2].y);
    floors[1].box.y0 = MIN(floors[1].box.y0, floors[1].v[3].y);
    *(dyncon_corner *)&floors[1].box.x1 = *(dyncon_corner *)&floors[1].v[0];
    floors[1].box.h1 = 0;
    floors[1].box.x1 = MAX(floors[1].box.x1, floors[1].v[1].x);
    floors[1].box.x1 = MAX(floors[1].box.x1, floors[1].v[2].x);
    floors[1].box.x1 = MAX(floors[1].box.x1, floors[1].v[3].x);
    floors[1].box.z1 = MAX(floors[1].box.z1, floors[1].v[1].z);
    floors[1].box.z1 = MAX(floors[1].box.z1, floors[1].v[2].z);
    floors[1].box.z1 = MAX(floors[1].box.z1, floors[1].v[3].z);
    floors[1].box.y1 = MAX(floors[1].box.y1, floors[1].v[1].y);
    floors[1].box.y1 = MAX(floors[1].box.y1, floors[1].v[2].y);
    floors[1].box.y1 = MAX(floors[1].box.y1, floors[1].v[3].y);
    n.vx = ((floors[1].v[1].y - floors[1].v[0].y) * (floors[1].v[2].z - floors[1].v[1].z) -
            (floors[1].v[1].z - floors[1].v[0].z) * (floors[1].v[2].y - floors[1].v[1].y)) >> 16;
    n.vy = ((floors[1].v[1].z - floors[1].v[0].z) * (floors[1].v[2].x - floors[1].v[1].x) -
            (floors[1].v[1].x - floors[1].v[0].x) * (floors[1].v[2].z - floors[1].v[1].z)) >> 16;
    n.vz = ((floors[1].v[1].x - floors[1].v[0].x) * (floors[1].v[2].y - floors[1].v[1].y) -
            (floors[1].v[1].y - floors[1].v[0].y) * (floors[1].v[2].x - floors[1].v[1].x)) >> 16;
    len = SquareRoot0(n.vx * n.vx + n.vy * n.vy + n.vz * n.vz);
    if (len == 0) {
        len = 1;
    }
    floors[1].v[0].n = n.vx * 255 / len;
    floors[1].v[1].n = n.vz * 255 / len;
    floors[1].v[2].n = n.vy * 255 / len;
}

void dyncon_add_door(dyncon_work *work, int n)
{
    hzd_handler *hzd;

    hzd = map_from_bits(work->map)->hzd;
    hzd_add_wall(hzd, &work->doors[n][0], 128);
    hzd_add_wall(hzd, &work->doors[n][1], 128);
    work->door_on[n] = 1;
}

void dyncon_remove_door(dyncon_work *work, int n)
{
    hzd_handler *hzd;

    hzd = map_from_bits(work->map)->hzd;
    hzd_remove_wall(hzd, &work->doors[n][0]);
    hzd_remove_wall(hzd, &work->doors[n][1]);
    work->door_on[n] = 0;
}

void dyncon_add_box(dyncon_work *work, int a, int b)
{
    hzd_handler *hzd;

    hzd = map_from_bits(work->map)->hzd;
    hzd_add_wall(hzd, &work->box_walls[a][b][0], 384);
    hzd_add_wall(hzd, &work->box_walls[a][b][1], 384);
    hzd_add_wall(hzd, &work->box_walls[a][b][2], 384);
    hzd_add_wall(hzd, &work->box_walls[a][b][3], 384);
    hzd_add_floor(hzd, &work->box_floors[a][b][0]);
    hzd_add_floor(hzd, &work->box_floors[a][b][1]);
}

void dyncon_add_box_low(dyncon_work *work, int a, int b)
{
    hzd_handler *hzd;

    hzd = map_from_bits(work->map)->hzd;
    hzd_add_wall(hzd, &work->box_walls[a][b][0], 256);
    hzd_add_wall(hzd, &work->box_walls[a][b][1], 256);
    hzd_add_wall(hzd, &work->box_walls[a][b][2], 256);
    hzd_add_wall(hzd, &work->box_walls[a][b][3], 256);
    hzd_add_floor(hzd, &work->box_floors[a][b][0]);
    hzd_add_floor(hzd, &work->box_floors[a][b][1]);
}

void dyncon_remove_box(dyncon_work *work, int a, int b)
{
    hzd_handler *hzd;

    hzd = map_from_bits(work->map)->hzd;
    hzd_remove_wall(hzd, &work->box_walls[a][b][0]);
    hzd_remove_wall(hzd, &work->box_walls[a][b][1]);
    hzd_remove_wall(hzd, &work->box_walls[a][b][2]);
    hzd_remove_wall(hzd, &work->box_walls[a][b][3]);
    hzd_remove_floor(hzd, &work->box_floors[a][b][0]);
    hzd_remove_floor(hzd, &work->box_floors[a][b][1]);
}

// Door n's two walls (3500 high), apart by open (0..128): 1500 across in z, or for doors 1 and 2 2000 in x.
void dyncon_door_walls(dyncon_work *work, int n, int open)
{
    SVECTOR c;
    SVECTOR unused;
    int across;
    int d;

    c = zero_vector;
    unused = zero_vector;
    across = 0;
    switch (n) {
    case 0:
        c.vx = -3500;
        c.vz = -4250;
        break;
    case 1:
        across = 1;
        c.vx = 7000;
        c.vz = -1500;
        break;
    case 2:
        across = 1;
        c.vx = -7000;
        c.vz = 4500;
        break;
    case 3:
        c.vx = 3500;
        c.vz = 7500;
        break;
    }
    work->doors[n][0].y0 = 0;
    work->doors[n][0].h0 = 3500;
    work->doors[n][0].y1 = 0;
    work->doors[n][0].h1 = 3500;
    work->doors[n][1].y0 = 0;
    work->doors[n][1].h0 = 3500;
    work->doors[n][1].y1 = 0;
    work->doors[n][1].h1 = 3500;
    if (!across) {
        d = open * 1500 / 128;
        work->doors[n][0].x0 = c.vx - 2500;
        work->doors[n][0].z0 = c.vz - d;
        work->doors[n][0].x1 = c.vx + 2500;
        work->doors[n][0].z1 = c.vz - d;
        work->doors[n][1].x0 = c.vx - 2500;
        work->doors[n][1].z0 = c.vz + d;
        work->doors[n][1].x1 = c.vx + 2500;
        work->doors[n][1].z1 = c.vz + d;
    } else {
        d = open * 2000 / 128;
        work->doors[n][0].x0 = c.vx - d;
        work->doors[n][0].z0 = c.vz - 2500;
        work->doors[n][0].x1 = c.vx - d;
        work->doors[n][0].z1 = c.vz + 2500;
        work->doors[n][1].x0 = c.vx + d;
        work->doors[n][1].z0 = c.vz - 2500;
        work->doors[n][1].x1 = c.vx + d;
        work->doors[n][1].z1 = c.vz + 2500;
    }
}

// Box (a, b)'s walls and floors from its part's place and turn, by side 1-3.
void dyncon_place_box(dyncon_work *work, int a, int b, int side)
{
    MATRIX m;
    SVECTOR pos;
    SVECTOR rot;
    SVECTOR size[2];

    pos = work->parts[work->idx[a][b]].pos;
    rot = zero_vector;
    switch (side) {
    case 1:
        size[0] = work->box_size[0][0];
        size[1] = work->box_size[0][1];
        rot.vy = work->parts[work->idx[a][b]].rot.vy;
        break;
    case 2:
        size[0] = work->box_size[1][0];
        size[1] = work->box_size[1][1];
        rot.vy = work->parts[work->idx[a][b]].rot.vz + 2048;
        break;
    case 3:
        size[0] = work->box_size[1][0];
        size[1] = work->box_size[1][1];
        rot.vy = work->parts[work->idx[a][b]].rot.vz - 1024;
        break;
    }
    geom_place(&pos, &rot);
    ReadRotMatrix(&m);
    dyncon_build_box(work->box_walls[a][b], work->box_floors[a][b], &m, &size[0], &size[1]);
}

// The four dent counts of container (i, j) kept to 5 at most; side is not used.
void dyncon_cap_hits(dyncon_work *work, int i, int j, int side)
{
    i += j * 3;
    if (work->hits[i * 4 + 0] > 5) {
        work->hits[i * 4 + 0] = 5;
    }
    if (work->hits[i * 4 + 1] > 5) {
        work->hits[i * 4 + 1] = 5;
    }
    if (work->hits[i * 4 + 2] > 5) {
        work->hits[i * 4 + 2] = 5;
    }
    if (work->hits[i * 4 + 3] > 5) {
        work->hits[i * 4 + 3] = 5;
    }
}

// v turned to door n's side: 0 both x and z negated, 1 x, 3 z.
void dyncon_mirror(SVECTOR *v, int n)
{
    switch (n) {
    case 0:
        v->vx *= -1;
        v->vz *= -1;
        break;
    case 1:
        v->vx *= -1;
        break;
    case 3:
        v->vz *= -1;
        break;
    }
}

// Part k + 4 turned (z by dz, x by dx) and moved (px, py, pz) on door n's side; flap_move[n] its speed (vx, vy, vz),
// with kind 5 losing the speed along the door.
void dyncon_move_part(dyncon_work *work, int n, int k, int kind, int dz, int dx, int vx, int vy, int vz, int px,
                      int py, int pz)
{
    SVECTOR v;

    if (!(n & 1)) {
        work->parts[k + 4].rot.vz += dz;
    } else {
        work->parts[k + 4].rot.vz -= dz;
    }
    work->parts[k + 4].rot.vx += dx;
    v.vx = vx;
    v.vy = vy;
    v.vz = vz;
    dyncon_mirror(&v, n);
    if (kind == 5) {
        switch (n) {
        case 0:
            v.vz = 0;
            break;
        case 1:
            v.vx = 0;
            break;
        case 2:
            v.vx = 0;
            break;
        case 3:
            v.vz = 0;
            break;
        }
    }
    work->flap_move[n] = v;
    v.vx = px;
    v.vy = py;
    v.vz = pz;
    dyncon_mirror(&v, n);
    work->parts[k + 4].pos.vx += v.vx;
    work->parts[k + 4].pos.vy += v.vy;
    work->parts[k + 4].pos.vz += v.vz;
}

// Door n's two panels ("pan1", "pan2" turned half round for odd n) at part k.
void dyncon_panels(dyncon_work *work, int n, int k)
{
    SVECTOR rot;
    gm_object *obj;

    rot = work->parts[k].rot;
    obj = &work->pieces[n * 2].obj;
    geom_place(&work->parts[k].pos, &rot);
    dyncon_object(obj, name_code(dyncon_pan1), 71);
    obj->objs->parts[0].ot_offset = -250;
    work->piece_on[n * 2] = 1;
    object_act(obj);
    if (n % 2 == 1) {
        rot.vy += 2048;
    }
    obj = &work->pieces[n * 2 + 1].obj;
    geom_place(&work->parts[k].pos, &rot);
    dyncon_object(obj, name_code(dyncon_pan2), 71);
    obj->objs->parts[0].ot_offset = -250;
    work->piece_on[n * 2 + 1] = 1;
    object_act(obj);
}

// a moved one nth of the way to b.
void dyncon_ease(SVECTOR *a, SVECTOR *b, int n)
{
    a->vx = (a->vx * (n - 1) + b->vx) / n;
    a->vy = (a->vy * (n - 1) + b->vy) / n;
    a->vz = (a->vz * (n - 1) + b->vz) / n;
}

void dyncon_flap_goal(dyncon_work *work, int n, int rx, int ry, int rz, int px, int py, int pz)
{
    work->flap_turn[n].vx = rx;
    work->flap_turn[n].vy = ry;
    work->flap_turn[n].vz = rz;
    work->flap_move[n].vx = px;
    work->flap_move[n].vy = py;
    work->flap_move[n].vz = pz;
}

// Door n's upper box moved to its flap (n 4 has none); 384 high in mode 3, else 256.
void dyncon_flap_box(dyncon_work *work, int n, int side)
{
    if (n != 4) {
        dyncon_remove_box(work, n, 1);
        dyncon_place_box(work, n, 1, side);
        if (work->mode == 3) {
            dyncon_add_box(work, n, 1);
        } else {
            dyncon_add_box_low(work, n, 1);
        }
    }
}

void dyncon_turn_flap(dyncon_work *work, int k, int n, int rx, int ry, int rz, int px, int py, int pz, int side)
{
    work->parts[k].rot.vx += rx;
    work->parts[k].rot.vy += ry;
    work->parts[k].rot.vz += rz;
    work->parts[k].pos.vx += px;
    work->parts[k].pos.vy += py;
    work->parts[k].pos.vz += pz;
    dyncon_flap_box(work, n, side);
}

// Door n's next stage at the end of its count, counting 32 again.
void dyncon_tick(dyncon_work *work, int n)
{
    if (--work->timer[n] == 0) {
        work->timer[n] = 32;
        work->stage[n]++;
    }
}

// Door n's next stage at the end of its count, which then waits.
void dyncon_tick_once(dyncon_work *work, int n)
{
    if (--work->timer[n] == 0) {
        work->stage[n]++;
    }
}

void dyncon_flap_move(dyncon_work *work, int k, int n)
{
    work->parts[k].pos.vx += work->flap_move[n].vx * work->timer[n] / 128;
    work->parts[k].pos.vy += work->flap_move[n].vy * work->timer[n] / 128;
    work->parts[k].pos.vz += work->flap_move[n].vz * work->timer[n] / 128;
}

// No hits on an open door with pos within r of its front, or on one swinging.
void dyncon_near_doors(dyncon_work *work, SVECTOR *pos, int r)
{
    int i;

    for (i = 0; i < 4; i++) {
        if (work->stage[i] > 0) {
            if (work->rects[i].x0 - r < pos->vx && pos->vx < work->rects[i].x1 + r &&
                work->rects[i].z0 - r < pos->vz && pos->vz < work->rects[i].z1 + r) {
                work->can_hit[i] = 0;
            }
        } else if (work->timer[i] != 0) {
            work->can_hit[i] = 0;
        }
        dyncon_can_hit[i] = work->can_hit[i];
    }
}

void dyncon_items_init(dyncon_work *work)
{
    gm_object *obj;
    int i;
    int n;

    obj = &work->items[0].obj;
    work->items[0].spin = zero_vector;
    work->items[0].offset.vx = -250;
    work->items[0].offset.vy = 1800;
    work->items[0].offset.vz = -250;
    object_init(obj, 19810, 877, 0);
    GM_ConfigObjectLight(obj, work->items[0].light);
    work->items[0].obj.objs->parts[0].ot_offset = 250;
    obj = &work->items[1].obj;
    work->items[1].spin = zero_vector;
    work->items[1].offset.vx = 250;
    work->items[1].offset.vy = 1800;
    work->items[1].offset.vz = -250;
    object_init(obj, 19807, 877, 0);
    GM_ConfigObjectLight(obj, work->items[1].light);
    work->items[1].obj.objs->parts[0].ot_offset = 250;
    obj = &work->items[2].obj;
    work->items[2].spin = zero_vector;
    work->items[2].offset.vx = -250;
    work->items[2].offset.vy = 1800;
    work->items[2].offset.vz = -250;
    object_init(obj, 19807, 877, 0);
    GM_ConfigObjectLight(obj, work->items[2].light);
    work->items[2].obj.objs->parts[0].ot_offset = 0;
    obj = &work->items[3].obj;
    work->items[3].spin = zero_vector;
    work->items[3].offset.vx = 250;
    work->items[3].offset.vy = 1800;
    work->items[3].offset.vz = -250;
    object_init(obj, 19811, 877, 0);
    GM_ConfigObjectLight(obj, work->items[3].light);
    work->items[3].obj.objs->parts[0].ot_offset = 250;
    for (i = 0; i < 4; i++) {
        n = (work->door_hit[i] / 4) * 8 + work->door_hit[i] % 4 + 4;
        work->items[i].pos = &work->parts[n].pos;
        work->items[i].rot = &work->parts[n].rot;
        work->items[i].state = 0;
    }
}

// Door n's item dropped at pos.
void dyncon_drop(dyncon_work *work, SVECTOR *pos, SVECTOR *step, int n)
{
    item_drop_info info;

    switch (n) {
    case 0:
        info.name = dyncon_nikita_name;
        info.kind = 3;
        info.id = 3;
        info.amount = 4;
        break;
    case 1:
        info.name = dyncon_c4_name;
        info.kind = 0;
        info.id = 6;
        info.amount = 2;
        break;
    case 2:
        info.name = dyncon_c4_name;
        info.kind = 0;
        info.id = 6;
        info.amount = 2;
        break;
    case 3:
        info.name = dyncon_ration_name;
        info.kind = 4;
        info.id = 13;
        info.amount = 1;
        break;
    }
    info.timer = -1;
    item_drop(pos, step, &info);
}

// The items turning behind the doors; hits on the walls; the doors opening by stages.
// Not built: kept as assembly until it matches (open-items.md).
void dyncon_act(dyncon_work *work)
{
    SVECTOR v;
    SVECTOR at;
    MATRIX m1;
    MATRIX m2;
    gm_object *obj;
    dyncon_item *item;
    int i, j, a, b;
    int k, d, n, s, t;
    int hit;

    GM_CurrentMap = work->map;
    if (work->mode == 1) {
        item = work->items;
        for (d = 0; d < 4; d++, item++) {
            switch (item->state) {
            case 0:
                item->spin.vx = 0;
                item->spin.vz = 0;
                item->spin.vy -= 90;
                geom_place(item->pos, item->rot);
                geom_transform(&item->offset, &v, 1);
                geom_place(&v, &item->spin);
                object_act(&item->obj);
                DG_GetLightMatrix2(&v, item->light);
                break;
            case 1:
                item->spin.vx = 0;
                item->spin.vz = 0;
                item->spin.vy -= 90;
                geom_place(&zero_vector, item->rot);
                ReadRotMatrix(&m1);
                geom_place(item->pos, item->rot);
                geom_transform(&item->offset, &v, 1);
                geom_place(&v, &item->spin);
                ReadRotMatrix(&m2);
                CompMatrix(&m1, &m2, &m1);
                SetRotMatrix(&m1);
                object_act(&item->obj);
                DG_GetLightMatrix2(&v, item->light);
                break;
            case 2:
                geom_place(&zero_vector, item->rot);
                ReadRotMatrix(&m1);
                geom_place(item->pos, item->rot);
                item->offset.vy += 300;
                geom_transform(&item->offset, &v, 1);
                item->obj.objs->flags |= 0x80;
                dyncon_drop(work, &v, &zero_vector, d);
                item->state = 3;
                break;
            }
        }
    }
    if (valcan_last_state == 1) {
        GV_DestroyActor(&work->head);
    }
    if (work->mode == 1) {
        for (d = 0; d < 4; d++) {
            work->can_hit[d] = 1;
        }
        dyncon_near_doors(work, &valcan_pos, 10000);
        dyncon_near_doors(work, &gamed_player_pos, 5000);
    }
    k = 0;
    for (j = 0; j < 3; j++) {
        for (i = 0; i < 3; i++) {
            hit = 255;
            for (a = 0; a < 2; a++) {
                for (b = 0; b < 2; b++, k++) {
                    if (k == 3 && work->can_hit[0] == 0) {
                        continue;
                    }
                    if (k == 21 && work->can_hit[1] == 0) {
                        continue;
                    }
                    if (k == 24 && work->can_hit[2] == 0) {
                        continue;
                    }
                    if (k == 34 && work->can_hit[3] == 0) {
                        continue;
                    }
                    if (work->mode == 1 && (work->parts[k].target->damaged & 4)) {
                        work->parts[k].target->damaged &= ~4;
                        vec_sub(&work->parts[k].pos, &gamed_player_pos, &v);
                        at.vx = gamed_player_pos.vx + v.vx / 8;
                        at.vy = work->parts[k].pos.vy;
                        at.vz = gamed_player_pos.vz + v.vz / 8;
                        if (work->mode == 1) {
                            sound_play_at(&at, 189);
                        }
                        work->counts[k]++;
                        if (work->counts[k] >= work->hits_needed) {
                            work->counts[k] = 0;
                            work->hits[k]++;
                            hit = a * 2 + b;
                        }
                    }
                    if (work->mode == 2 || work->mode == 3) {
                        if (work->hits[k] < work->saved[k]) {
                            work->counts[k]++;
                            if (work->counts[k] >= work->hits_needed) {
                                work->counts[k] = 0;
                                work->hits[k]++;
                                hit = a * 2 + b;
                            }
                        }
                    }
                }
            }
            if (hit != 255) {
                dyncon_cap_hits(work, i, j, hit);
            }
        }
    }
    for (k = 0; k < 36; k++) {
        if (work->hits[k] != work->prev_hits[k]) {
            n = (k / 4) * 8 + k % 4;
            vec_sub(&work->parts[n].pos, &gamed_player_pos, &v);
            at.vx = gamed_player_pos.vx + v.vx / 8;
            at.vy = work->parts[n].pos.vy;
            at.vz = gamed_player_pos.vz + v.vz / 8;
            work->prev_hits[k] = work->hits[k];
            if (work->mode == 1) {
                sound_play_at(&at, 180);
            }
            s = 1 - work->hits[k] % 2;
            GM_FreeObject(&work->parts[n].objs[s]);
            work->obj_on[n * 2 + s] = 0;
            s = work->hits[k] % 2;
            obj = &work->parts[n].objs[s];
            work->obj_on[n * 2 + s] = 1;
            if ((k == 21 || k == 34) && (work->hits[k] == 4 || work->hits[k] == 5)) {
                work->parts[n].rot.vy += 2048;
                geom_place(&work->parts[n].pos, &work->parts[n].rot);
                work->parts[n].rot.vy -= 2048;
            } else {
                geom_place(&work->parts[n].pos, &work->parts[n].rot);
            }
            dyncon_object(obj, work->models[work->kinds[k]][work->hits[k]], 71);
            object_act(obj);
            for (d = 0; d < 4; d++) {
                if (k == work->door_hit[d]) {
                    if (work->hits[k] == 4) {
                        work->timer[d] = 32;
                        dyncon_move_part(work, d, n, work->hits[k], -80, 112, -48, -24, -48, -48, -212, -48);
                        dyncon_panels(work, d, n);
                        GM_FreeObject(&work->parts[n + 4].objs[0]);
                        work->obj_on[(n + 4) * 2] = 0;
                        geom_place(&work->parts[n + 4].pos, &work->parts[n + 4].rot);
                        dyncon_object(&work->parts[n + 4].objs[1], name_code(dyncon_con_all), 71);
                        work->obj_on[(n + 4) * 2 + 1] = 1;
                    }
                    if (work->hits[k] == 5) {
                        work->timer[d] = 32;
                        dyncon_move_part(work, d, n, work->hits[k], -112, 32, -80, -52, -80, -80, -240, -80);
                        if (d == 2) {
                            work->flap_move[2].vx *= -1;
                        }
                    }
                }
            }
        }
    }
    for (d = 0; d < 4; d++) {
        if (work->timer[d] == 0 || work->done[d] != 0) {
            continue;
        }
        n = (work->door_hit[d] / 4) * 8 + work->door_hit[d] % 4;
        vec_sub(&work->parts[n].pos, &gamed_player_pos, &v);
        at.vx = gamed_player_pos.vx + v.vx / 8;
        at.vy = work->parts[n].pos.vy;
        at.vz = gamed_player_pos.vz + v.vz / 8;
        switch (work->stage[d]) {
        case 0:
            if (work->mode == 2) {
                switch (d) {
                case 0:
                    work->parts[7].pos.vx = -4000;
                    work->parts[7].pos.vy = 749;
                    work->parts[7].pos.vz = -3500;
                    work->parts[7].rot.vx = 1023;
                    work->parts[7].rot.vy = 1023;
                    work->parts[7].rot.vz = -511;
                    dyncon_flap_box(work, 0, 2);
                    dyncon_remove_box(work, 0, 0);
                    work->gone[0] = 1;
                    break;
                case 1:
                    work->parts[45].pos.vx = 8000;
                    work->parts[45].pos.vy = 749;
                    work->parts[45].pos.vz = -750;
                    work->parts[45].rot.vx = 1023;
                    work->parts[45].rot.vy = 2048;
                    work->parts[45].rot.vz = -511;
                    dyncon_flap_box(work, 1, 3);
                    dyncon_remove_box(work, 1, 0);
                    work->gone[1] = 1;
                    break;
                case 2:
                    work->parts[52].pos.vx = -7999;
                    work->parts[52].pos.vy = 749;
                    work->parts[52].pos.vz = 4999;
                    work->parts[52].rot.vx = 1023;
                    work->parts[52].rot.vy = 1024;
                    work->parts[52].rot.vz = -511;
                    dyncon_flap_box(work, 2, 2);
                    dyncon_remove_box(work, 2, 0);
                    work->gone[2] = 1;
                    break;
                case 3:
                    work->parts[70].pos.vx = 4000;
                    work->parts[70].pos.vy = 749;
                    work->parts[70].pos.vz = 8000;
                    work->parts[70].rot.vx = 1023;
                    work->parts[70].rot.vy = -1023;
                    work->parts[70].rot.vz = 511;
                    dyncon_flap_box(work, 3, 2);
                    dyncon_remove_box(work, 3, 0);
                    work->gone[3] = 1;
                    break;
                }
                work->done[d] = 1;
            } else if (work->mode == 3) {
                switch (d) {
                case 0:
                    work->parts[7].pos.vx = -10000;
                    work->parts[7].pos.vy = -10000;
                    work->parts[7].pos.vz = -10000;
                    work->parts[7].rot.vx = 0;
                    work->parts[7].rot.vy = 0;
                    work->parts[7].rot.vz = 0;
                    dyncon_flap_box(work, 0, 2);
                    work->parts[n + 4].objs[0].objs->flags |= 0x80;
                    dyncon_remove_box(work, 0, 0);
                    work->gone[0] = 1;
                    break;
                case 1:
                    work->parts[45].pos.vx = 10000;
                    work->parts[45].pos.vy = -10000;
                    work->parts[45].pos.vz = -10000;
                    work->parts[45].rot.vx = 0;
                    work->parts[45].rot.vy = 0;
                    work->parts[45].rot.vz = 0;
                    dyncon_flap_box(work, 1, 3);
                    work->parts[n + 4].objs[0].objs->flags |= 0x80;
                    dyncon_remove_box(work, 1, 0);
                    work->gone[1] = 1;
                    break;
                case 2:
                    work->parts[52].pos.vx = -10000;
                    work->parts[52].pos.vy = -10000;
                    work->parts[52].pos.vz = 10000;
                    work->parts[52].rot.vx = 0;
                    work->parts[52].rot.vy = 0;
                    work->parts[52].rot.vz = 0;
                    dyncon_flap_box(work, 2, 2);
                    work->parts[n + 4].objs[0].objs->flags |= 0x80;
                    dyncon_remove_box(work, 2, 0);
                    work->gone[2] = 1;
                    break;
                case 3:
                    work->parts[70].pos.vx = 10000;
                    work->parts[70].pos.vy = -10000;
                    work->parts[70].pos.vz = 10000;
                    work->parts[70].rot.vx = 0;
                    work->parts[70].rot.vy = 0;
                    work->parts[70].rot.vz = 0;
                    dyncon_flap_box(work, 3, 2);
                    work->parts[n + 4].objs[0].objs->flags |= 0x80;
                    dyncon_remove_box(work, 3, 0);
                    work->gone[3] = 1;
                    break;
                }
                work->done[d] = 1;
            } else {
                if (work->mode == 1) {
                    work->items[d].state = 1;
                }
                if (work->mode == 1 && rand_below(2) == 0) {
                    sound_play_at(&at, 178);
                }
                dyncon_flap_move(work, n + 4, d);
                dyncon_tick_once(work, d);
            }
            break;
        case 1:
            if (work->mode == 1 && rand_below(2) == 0) {
                sound_play_at(&at, 178);
            }
            if (work->timer[d] == 32) {
                dyncon_door_walls(work, d, 0);
            } else {
                dyncon_remove_door(work, d);
                dyncon_door_walls(work, d, (32 - work->timer[d]) * 4);
            }
            dyncon_add_door(work, d);
            if (d == 0 || d == 1) {
                work->parts[n + 4].rot.vy += 16;
            } else {
                work->parts[n + 4].rot.vy -= 16;
            }
            dyncon_flap_move(work, n + 4, d);
        case 2:
            dyncon_tick(work, d);
            dyncon_flap_box(work, d, 1);
            break;
        case 3:
            t = 32 - work->timer[d];
            if (work->mode == 1 && rand_below(2) == 0) {
                sound_play_at(&at, 178);
            }
            switch (d) {
            case 0:
                dyncon_turn_flap(work, n + 4, 0, t, t, -(t / 2), t, -(t / 2), -(t / 2), 2);
                break;
            case 1:
                dyncon_turn_flap(work, n + 4, 1, t, t, t / 2, -(t / 2), -(t / 2), -(t * 2), 3);
                break;
            case 2:
                dyncon_turn_flap(work, n + 4, 2, t * 2, -(t / 2), -(t / 2), t, -(t / 2), -(t * 2), 3);
                break;
            case 3:
                dyncon_turn_flap(work, n + 4, 3, t, -t, t / 2, -t, -(t / 2), t / 2, 2);
                break;
            }
            dyncon_flap_move(work, n + 4, d);
            if (--work->timer[d] == 0) {
                work->timer[d] = 8;
                work->stage[d]++;
                switch (d) {
                case 0:
                    dyncon_flap_goal(work, 0, 896, 1024, -512, -4000, 750, -3500);
                    break;
                case 1:
                    dyncon_flap_goal(work, 1, 896, 2048, -512, 8000, 750, -750);
                    break;
                case 2:
                    dyncon_flap_goal(work, 2, 896, 1024, -512, -8000, 750, 5000);
                    break;
                case 3:
                    dyncon_flap_goal(work, 3, 896, -1024, 512, 4000, 750, 8000);
                    break;
                }
                if (work->mode == 1) {
                    sound_play_at(&work->parts[n + 4].pos, 41);
                }
            }
            break;
        case 4:
            if (work->mode == 1 && rand_below(2) == 0) {
                sound_play_at(&at, 178);
            }
            work->timer[d]--;
            dyncon_ease(&work->parts[n + 4].pos, &work->flap_move[d], 2);
            dyncon_ease(&work->parts[n + 4].rot, &work->flap_turn[d], 2);
            switch (d) {
            case 0:
                dyncon_flap_box(work, 0, 2);
                break;
            case 1:
                dyncon_flap_box(work, 1, 3);
                break;
            case 2:
                dyncon_flap_box(work, 2, 2);
                break;
            case 3:
                dyncon_flap_box(work, 3, 2);
                break;
            }
            if (work->timer[d] == 0) {
                work->timer[d] = 8;
                work->stage[d]++;
                work->flap_turn[d].vx = 1024;
                if (work->mode == 1) {
                    sound_play_at(&at, 177);
                }
                dyncon_noise(255, 32, &work->parts[n + 4].pos);
                vibrate_new_pattern(dyncon_vibrate_a, 1);
                vibrate_new_pattern(dyncon_vibrate_b, 2);
            }
            break;
        case 5:
            work->timer[d]--;
            dyncon_ease(&work->parts[n + 4].pos, &work->flap_move[d], 2);
            dyncon_ease(&work->parts[n + 4].rot, &work->flap_turn[d], 2);
            if (work->timer[d] == 0) {
                dyncon_remove_box(work, d, 0);
                work->gone[d] = 1;
                dyncon_remove_door(work, d);
                if (work->mode == 1) {
                    sound_play_at(&at, 177);
                }
                dyncon_noise(255, 32, &work->parts[n + 4].pos);
                work->timer[d] = 32;
                work->stage[d]++;
                if (work->mode == 1) {
                    work->items[d].state = 2;
                }
            }
            break;
        }
        geom_place(&work->parts[n + 4].pos, &work->parts[n + 4].rot);
        object_act(&work->parts[n + 4].objs[1]);
        dyncon_door_stage[d] = work->stage[d];
    }
}

// The 36 hit areas' targets (the fight only) and dent counts; the doors' hit areas.
int dyncon_targets_init(dyncon_work *work)
{
    SVECTOR size;
    SVECTOR pos;
    target *t;
    int i, j, a, b, c;
    int n, k;

    n = 0;
    k = 0;
    size.vx = 1010;
    size.vy = 885;
    size.vz = 760;
    for (j = 0; j < 3; j++) {
        for (i = 0; i < 3; i++) {
            for (a = 0; a < 2; a++) {
                for (b = 0; b < 2; b++) {
                    for (c = 0; c < 2; c++) {
                        if (a == 0) {
                            if (work->mode == 1) {
                                t = target_alloc();
                                work->parts[k].target = t;
                                if (t) {
                                    target_set(t, 20, 1, &size);
                                }
                                pos = work->parts[n].pos;
                                pos.vy += 437;
                                GM_MoveTarget(t, &pos);
                            }
                            work->counts[k] = 0;
                            work->hits[k] = 0;
                            work->prev_hits[k] = 0;
                            if (c == b) {
                                work->kinds[k] = 2;
                            } else {
                                work->kinds[k] = 3;
                            }
                            k++;
                        }
                        n++;
                    }
                }
            }
        }
    }
    work->door_hit[0] = 3;
    work->door_hit[1] = 21;
    work->door_hit[2] = 24;
    work->door_hit[3] = 34;
    for (c = 0; c < 4; c++) {
        work->timer[c] = 0;
        work->stage[c] = 0;
        work->can_hit[c] = 1;
    }
    work->kinds[work->door_hit[0]] = 0;
    work->kinds[work->door_hit[1]] = 1;
    work->kinds[work->door_hit[2]] = 0;
    work->kinds[work->door_hit[3]] = 1;
    work->kinds[28] = 4;
    work->kinds[29] = 5;
    work->kinds[30] = 5;
    work->kinds[31] = 4;
    return 1;
}

// The boxes' parts, and boxes 0 to 3 added to the map.
int dyncon_boxes_init(dyncon_work *work)
{
    int a, b;

    work->idx[0][0] = 3;
    work->idx[0][1] = 7;
    work->idx[1][0] = 41;
    work->idx[1][1] = 45;
    work->idx[2][0] = 48;
    work->idx[2][1] = 52;
    work->idx[3][0] = 66;
    work->idx[3][1] = 70;
    work->idx[4][0] = 37;
    work->idx[4][1] = 39;
    GM_CurrentMap = work->map;
    for (a = 0; a < 5; a++) {
        for (b = 0; b < 2; b++) {
            if (a != 4) {
                dyncon_place_box(work, a, b, 1);
                dyncon_add_box(work, a, b);
            }
        }
    }
    return 1;
}

// Roof m over part n.
void dyncon_roof_model(dyncon_work *work, int m, int n, int model)
{
    SVECTOR pos;
    gm_object *obj;

    obj = &work->roofs[m].obj;
    pos = work->parts[n].pos;
    pos.vy += 1749;
    geom_place(&pos, &work->parts[n].rot);
    dyncon_object(obj, model, 71);
    obj->objs->parts[0].ot_offset = -250;
    object_act(obj);
}

void dyncon_part_model(dyncon_work *work, int n, int model)
{
    gm_object *obj;

    obj = &work->parts[n].objs[0];
    geom_place(&work->parts[n].pos, &work->parts[n].rot);
    dyncon_object(obj, model, 71);
    work->obj_on[n * 2] = 1;
    object_act(obj);
}

// The parts' places and first models; container (1, 2) has roofs and no upper parts.
void dyncon_parts_init(dyncon_work *work)
{
    int j, i, a, b, c;
    int n, m;

    n = 0;
    for (j = 0; j < 3; j++) {
        for (i = 0; i < 3; i++) {
            for (a = 0; a < 2; a++) {
                for (b = 0; b < 2; b++) {
                    for (c = 0; c < 2; c++) {
                        work->parts[n].pos.vx = i * 7000 - 8000 + c * 2000;
                        work->parts[n].pos.vy = a * 1750;
                        work->parts[n].pos.vz = j * 6000 - 5250 + b * 1500;
                        work->parts[n].rot.vx = 0;
                        work->parts[n].rot.vy = (1 - b) * 2048;
                        work->parts[n].rot.vz = 0;
                        n++;
                    }
                }
            }
        }
    }
    n = 0;
    m = 0;
    for (j = 0; j < 3; j++) {
        for (i = 0; i < 3; i++) {
            if (i == 1 && j == 2) {
                dyncon_part_model(work, n, name_code(dyncon_con_uf0));
                dyncon_roof_model(work, m, n, name_code(dyncon_con_ten));
                m++;
                n++;
                dyncon_part_model(work, n, name_code(dyncon_con_ub0));
                dyncon_roof_model(work, m, n, name_code(dyncon_con_ten));
                m++;
                n++;
                dyncon_part_model(work, n, name_code(dyncon_con_ub0));
                dyncon_roof_model(work, m, n, name_code(dyncon_con_ten));
                m++;
                n++;
                dyncon_part_model(work, n, name_code(dyncon_con_uf0));
                dyncon_roof_model(work, m, n, name_code(dyncon_con_ten));
                m++;
                n += 5;
            } else {
                dyncon_part_model(work, n, name_code(dyncon_con_uf0));
                n++;
                dyncon_part_model(work, n, name_code(dyncon_con_ub0));
                n++;
                dyncon_part_model(work, n, name_code(dyncon_con_ub0));
                n++;
                dyncon_part_model(work, n, name_code(dyncon_con_uf0));
                n++;
                dyncon_part_model(work, n, name_code(dyncon_con_tf));
                n++;
                dyncon_part_model(work, n, name_code(dyncon_con_tb));
                n++;
                dyncon_part_model(work, n, name_code(dyncon_con_tb));
                n++;
                dyncon_part_model(work, n, name_code(dyncon_con_tf));
                n++;
            }
        }
    }
}

void dyncon_free(dyncon_work *work)
{
    int i, j;

    for (i = 0; i < 72; i++) {
        if (work->obj_on[i * 2] == 1) {
            GM_FreeObject(&work->parts[i].objs[0]);
            work->obj_on[i * 2] = 0;
        }
        if (work->obj_on[i * 2 + 1] == 1) {
            GM_FreeObject(&work->parts[i].objs[1]);
            work->obj_on[i * 2 + 1] = 0;
        }
    }
    for (i = 0; i < 8; i++) {
        if (work->piece_on[i] == 1) {
            GM_FreeObject(&work->pieces[i].obj);
            work->piece_on[i] = 0;
        }
    }
    for (i = 0; i < 4; i++) {
        GM_FreeObject(&work->roofs[i].obj);
    }
    if (work->mode) {
        for (i = 0; i < 5; i++) {
            for (j = 0; j < 2; j++) {
                if (i != 4 && j == 0 && work->gone[i] == 0) {
                    dyncon_remove_box(work, i, j);
                }
            }
        }
        for (i = 0; i < 4; i++) {
            if (work->door_on[i] == 1) {
                dyncon_remove_door(work, i);
            }
        }
    }
    if (work->mode == 1) {
        for (i = 0; i < 36; i++) {
            GM_FreeTarget(work->parts[i].target);
        }
        GM_FreeObject(&work->items[0].obj);
        GM_FreeObject(&work->items[1].obj);
        GM_FreeObject(&work->items[2].obj);
        GM_FreeObject(&work->items[3].obj);
    }
}

// The models by kind and dents, the boxes' sizes, the doors' fronts; the parts, then (unless mode 0) boxes
// and targets.
int dyncon_load(dyncon_work *work)
{
    int i;

    for (i = 0; i < 144; i++) {
        work->obj_on[i] = 0;
    }
    for (i = 0; i < 8; i++) {
        work->piece_on[i] = 0;
    }
    for (i = 0; i < 4; i++) {
        work->door_on[i] = 0;
        dyncon_door_stage[i] = 0;
        work->stage[i] = 0;
    }
    work->box_size[0][0].vx = -1000;
    work->box_size[0][0].vy = 0;
    work->box_size[0][0].vz = -750;
    work->box_size[0][1].vx = 1000;
    work->box_size[0][1].vy = 1750;
    work->box_size[0][1].vz = 750;
    work->box_size[1][0].vx = -1000;
    work->box_size[1][0].vy = -750;
    work->box_size[1][0].vz = 0;
    work->box_size[1][1].vx = 1000;
    work->box_size[1][1].vy = 750;
    work->box_size[1][1].vz = 1750;
    work->rects[0].x0 = -5000;
    work->rects[0].z0 = -5500;
    work->rects[0].x1 = -2000;
    work->rects[0].z1 = -3000;
    work->rects[1].x0 = 5000;
    work->rects[1].z0 = -3000;
    work->rects[1].x1 = 9000;
    work->rects[1].z1 = 500;
    work->rects[2].x0 = -9000;
    work->rects[2].z0 = 3000;
    work->rects[2].x1 = -5000;
    work->rects[2].z1 = 6000;
    work->rects[3].x0 = 2000;
    work->rects[3].z0 = 6000;
    work->rects[3].x1 = 5000;
    work->rects[3].z1 = 9000;
    work->models[0][0] = name_code(dyncon_con_uf0);
    work->models[0][1] = name_code(dyncon_con_uf1);
    work->models[0][2] = name_code(dyncon_con_uf2);
    work->models[0][3] = name_code(dyncon_con_uf3);
    work->models[0][4] = name_code(dyncon_br5);
    work->models[0][5] = name_code(dyncon_br6);
    work->models[1][0] = name_code(dyncon_con_ub0);
    work->models[1][1] = name_code(dyncon_con_ub1);
    work->models[1][2] = name_code(dyncon_con_ub2);
    work->models[1][3] = name_code(dyncon_con_ub3);
    work->models[1][4] = name_code(dyncon_br7);
    work->models[1][5] = name_code(dyncon_br8);
    work->models[2][0] = name_code(dyncon_con_uf0);
    work->models[2][1] = name_code(dyncon_con_uf1);
    work->models[2][2] = name_code(dyncon_con_uf2);
    work->models[2][3] = name_code(dyncon_con_uf3);
    work->models[2][4] = name_code(dyncon_con_uf3);
    work->models[2][5] = name_code(dyncon_con_uf3);
    work->models[3][0] = name_code(dyncon_con_ub0);
    work->models[3][1] = name_code(dyncon_con_ub1);
    work->models[3][2] = name_code(dyncon_con_ub2);
    work->models[3][3] = name_code(dyncon_con_ub3);
    work->models[3][4] = name_code(dyncon_con_ub3);
    work->models[3][5] = name_code(dyncon_con_ub3);
    work->models[4][0] = name_code(dyncon_con_uf0);
    work->models[4][1] = name_code(dyncon_con_uf1);
    work->models[4][2] = name_code(dyncon_con_uf2);
    work->models[4][3] = name_code(dyncon_con_uf3);
    work->models[4][4] = name_code(dyncon_con_uf3);
    work->models[4][5] = name_code(dyncon_con_uf3);
    work->models[5][0] = name_code(dyncon_con_ub0);
    work->models[5][1] = name_code(dyncon_con_ub1);
    work->models[5][2] = name_code(dyncon_con_ub2);
    work->models[5][3] = name_code(dyncon_con_ub3);
    work->models[5][4] = name_code(dyncon_con_ub3);
    work->models[5][5] = name_code(dyncon_con_ub3);
    dyncon_parts_init(work);
    if (work->mode) {
        if (dyncon_boxes_init(work) < 0) {
            return -1;
        }
        if (dyncon_targets_init(work) < 0) {
            return -1;
        }
    }
    return 1;
}

// The dents, two to a value (high byte first), given to the 'f', 'g' and 'h' procs (8, 8 and 4 values).
void dyncon_save(dyncon_work *work)
{
    script_args args;
    int vals[20];
    int *p;
    int i;

    p = vals;
    for (i = 0; i < 20; i++) {
        *p++ = (unsigned char)work->hits[i * 2] << 8 | (unsigned char)work->hits[i * 2 + 1];
    }
    *p = (unsigned char)dyncon_door_stage[i] << 8 | (unsigned char)dyncon_door_stage[i + 1];
    *p = (unsigned char)dyncon_door_stage[i + 2] << 8 | (unsigned char)dyncon_door_stage[i + 3];
    if (work->procs[0] >= 0) {
        args.argc = 8;
        args.argv = vals;
        GCL_ForceExecProc(work->procs[0], &args);
    }
    if (work->procs[1] >= 0) {
        args.argc = 8;
        args.argv = vals + 8;
        GCL_ForceExecProc(work->procs[1], &args);
    }
    if (work->procs[2] >= 0) {
        args.argc = 4;
        args.argv = vals + 16;
        GCL_ForceExecProc(work->procs[2], &args);
    }
}

void dyncon_die(dyncon_work *work)
{
    dyncon_free(work);
    if (work->mode == 1) {
        dyncon_save(work);
    }
}

// Up to n of the script's next numbers into out.
void dyncon_parse_shorts(unsigned char *opt, short *out, int n)
{
    unsigned char *p;
    int i;

    for (i = 0; i < n; i++) {
        p = parse_next();
        if (!p) {
            break;
        }
        *out++ = parse_int(p);
    }
}

int dyncon_init(dyncon_work *work, int where)
{
    unsigned short vals[20];
    unsigned char *opt;
    int i;

    opt = GCL_GetOption('s');
    if (opt) {
        work->mode = parse_int(opt);
    } else {
        work->mode = 1;
    }
    opt = GCL_GetOption('c');
    if (!opt || (work->hits_needed = parse_int(opt)) <= 0) {
        work->hits_needed = 1;
    }
    work->map = where;
    GM_CurrentMap = where;
    if (dyncon_load(work) < 0) {
        return -1;
    }
    if (work->mode == 1) {
        opt = GCL_GetOption('f');
        if (opt) {
            work->procs[0] = parse_int(opt);
        } else {
            work->procs[0] = -1;
        }
        opt = GCL_GetOption('g');
        if (opt) {
            work->procs[1] = parse_int(opt);
        } else {
            work->procs[1] = -1;
        }
        opt = GCL_GetOption('h');
        if (opt) {
            work->procs[2] = parse_int(opt);
        } else {
            work->procs[2] = -1;
        }
        dyncon_items_init(work);
    }
    if (work->mode == 2 || work->mode == 3) {
        opt = GCL_GetOption('l');
        if (opt) {
            dyncon_parse_shorts(opt, (short *)vals, 8);
        }
        opt = GCL_GetOption('m');
        if (opt) {
            dyncon_parse_shorts(opt, (short *)vals + 8, 8);
        }
        opt = GCL_GetOption('n');
        if (opt) {
            dyncon_parse_shorts(opt, (short *)vals + 16, 4);
        }
        for (i = 0; i < 20; i++) {
            work->saved[i * 2] = vals[i] >> 8;
            work->saved[i * 2 + 1] = vals[i] & 0xFF;
        }
    }
    work->done[0] = 0;
    work->done[1] = 0;
    work->done[2] = 0;
    work->done[3] = 0;
    work->gone[0] = 0;
    work->gone[1] = 0;
    work->gone[2] = 0;
    work->gone[3] = 0;
    return 0;
}

// The containers (from the script).
void *dyncon_new(int name, int where)
{
    dyncon_work *work;

    work = actor_new(5, sizeof(dyncon_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)dyncon_act, (actor_routine)dyncon_die, dyncon_file);
        if (dyncon_init(work, where) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}
