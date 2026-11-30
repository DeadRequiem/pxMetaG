// Snow: layers of 32 blue-tinted dots falling through a box ahead of the camera; a layer more than 1000 outside the
// box is set again on one of its sides. "on" and "off" show and hide them.
#include "sdk.h"
#include "actor.h"
#include "message.h"
#include "dg.h"
#include "prim.h"
#include "chanl.h"
#include "geom.h"
#include "camera.h"
#include "control.h"
#include "gcl.h"
#include "gvd.h"
#include "util.h"
#include "error.h"

typedef struct {
    SVECTOR pos;
    SVECTOR step;                       // added to pos each frame
    SVECTOR rot;
    SVECTOR spin;                       // added to rot each frame
    dg_prim *prim;
    SVECTOR flakes[32];                 // about pos
} snow_layer;

typedef struct {
    actor head;
    SVECTOR low;                        // 'l' and 'h': the box's corners
    SVECTOR high;
    SVECTOR speed;                      // 's'
    SVECTOR spread;                     // 'w'
    int n;                              // layers: 'n' dots in 32s
    int side;                           // the side a layer is set on again (snow_place)
    snow_layer layers[32];
    unsigned int colours[32];           // TILE colour words, the code included
    int wind;                           // 1 while gamed_wind is set
    int recolour;                       // 'f': the colours written again each frame
    int dist;                           // 'c': the box this far ahead of the camera; also any other message's word
    int on;
    message *msgs;
} snow_work;

extern int GM_CurrentMap;
extern SVECTOR zero_vector;
extern SVECTOR *gamed_wind;             // gamed.c's: a wind to use instead, if set; nothing sets it
// In each stage's data:
extern unsigned char snow_name[];       // "yuki" (snow) in kanji, EUC-JP
extern char snow_file[];                // "snow.c"
extern SVECTOR snow_low;                // -5000, 0, -10000
extern SVECTOR snow_high;               // 5000, 8000, 10000
extern SVECTOR snow_speed;              // 0, -50, 0
extern RECT snow_rect;                  // 0, 0, 2, 2

static __inline__ dg_prim *snow_get_prim(int flags, int n, int chanl, SVECTOR *v, void *extra)
{
    dg_prim *prim;

    prim = prim_make(flags, n, chanl, v, extra);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    return prim;
}

void snow_copy_colours(TILE *pack, int n, unsigned int *colours)
{
    while (--n >= 0) {
        *(unsigned int *)&pack->r0 = *colours++;
        pack++;
    }
}

// Blues from (64, 64, 128) to (127, 127, 255), each with a TILE's code byte.
void snow_make_colours(unsigned int *out, int n)
{
    TILE tile;
    unsigned int code;
    int r;

    setlen(&tile, 3);
    setcode(&tile, 0x60);
    code = *(unsigned int *)&tile.r0 & 0xFF000000;
    while (--n >= 0) {
        r = rand_below(128) + 128;
        *out++ = code | (r / 2) | ((r / 2) << 8) | (r << 16);
    }
}

// Both buffers' tiles, one or two pixels square.
void snow_init_tiles(TILE *pack0, TILE *pack1, int n, unsigned int *colours)
{
    int size;

    while (--n >= 0) {
        size = rand_below(2) + 1;
        setlen(pack0, 3);
        setcode(pack0, 0x60);
        *(unsigned int *)&pack0->r0 = *colours;
        pack0->w = size;
        pack0->h = size;
        pack0++;
        setlen(pack1, 3);
        setcode(pack1, 0x60);
        *(unsigned int *)&pack1->r0 = *colours;
        pack1->w = size;
        pack1->h = size;
        pack1++;
        colours++;
    }
}

void snow_rand_in_box(SVECTOR *out, int x0, int x1, int y0, int y1, int z0, int z1)
{
    out->vx = (rand() & 0xFF) * (x1 - x0) / 256 + x0;
    out->vy = (rand() & 0xFF) * (y1 - y0) / 256 + y0;
    out->vz = (rand() & 0xFF) * (z1 - z0) / 256 + z0;
}

void snow_rand_step(SVECTOR *out, SVECTOR *base, SVECTOR *range)
{
    out->vx = base->vx + (rand() & 0xFF) * range->vx / 256;
    out->vy = base->vy + (rand() & 0xFF) * range->vy / 256;
    out->vz = base->vz + (rand() & 0xFF) * range->vz / 256;
}

// A layer somewhere in the box about the point given, or (edge) on the side work->side names: even the high side
// of axis side / 2, odd the low. Its step is speed + spread (the step drawn at random is written over).
void snow_place(snow_work *work, snow_layer *layer, int edge, SVECTOR *about)
{
    SVECTOR wind;
    SVECTOR *v;
    int axis;
    int side;
    int i;

    snow_rand_in_box(&layer->pos, work->low.vx, work->high.vx, work->low.vy, work->high.vy, work->low.vz,
                     work->high.vz);
    if (edge) {
        switch (work->side) {
        case 0:
            layer->pos.vx = work->high.vx;
            break;
        case 1:
            layer->pos.vx = work->low.vx;
            break;
        case 2:
            layer->pos.vy = work->high.vy;
            break;
        case 3:
            layer->pos.vy = work->low.vy;
            break;
        case 4:
            layer->pos.vz = work->high.vz;
            break;
        case 5:
            layer->pos.vz = work->low.vz;
            break;
        }
    }
    vec_add(about, &layer->pos, &layer->pos);
    snow_rand_in_box(&layer->spin, -8, 8, -8, 8, -8, 8);
    layer->rot = zero_vector;
    if (gamed_wind) {
        // Once the act has seen it: placed again in a half-size box, not about the point, then on the high side
        // of the wind's longest axis (the low when the wind is 0).
        if (work->wind == 1) {
            wind = *gamed_wind;
            if (wind.vx < 0) {
                wind.vx = -wind.vx;
            }
            if (wind.vy < 0) {
                wind.vy = -wind.vy;
            }
            if (wind.vz < 0) {
                wind.vz = -wind.vz;
            }
            axis = 2;
            if (wind.vx >= wind.vy) {
                if (wind.vx >= wind.vz) {
                    axis = 0;
                    wind.vz = wind.vx;
                }
            } else if (wind.vy >= wind.vz) {
                axis = 1;
                wind.vz = wind.vy;
            }
            snow_rand_in_box(&layer->pos, work->low.vx / 2, work->high.vx / 2, work->low.vy / 2, work->high.vy / 2,
                             work->low.vz / 2, work->high.vz / 2);
            side = axis * 2;
            if (wind.vz > 0) {
                side++;
            }
            switch (side) {
            case 0:
                layer->pos.vx = work->low.vx;
                break;
            case 1:
                layer->pos.vx = work->high.vx;
                break;
            case 2:
                layer->pos.vy = work->low.vy;
                break;
            case 3:
                layer->pos.vy = work->high.vy;
                break;
            case 4:
                layer->pos.vz = work->low.vz;
                break;
            case 5:
                layer->pos.vz = work->high.vz;
                break;
            }
        }
        snow_rand_step(&layer->step, gamed_wind, &work->spread);
        vec_add(gamed_wind, &work->spread, &layer->step);
    } else {
        snow_rand_step(&layer->step, &work->speed, &work->spread);
        vec_add(&work->speed, &work->spread, &layer->step);
    }
    v = layer->flakes;
    for (i = 32; i > 0; i--) {
        snow_rand_in_box(v, -3000, 3000, -3000, 3000, -3000, 3000);
        v++;
    }
}

void snow_messages(snow_work *work)
{
    message *msg;
    int n;

    n = message_receive(name_code(snow_name), &work->msgs);
    if (n <= 0) {
        return;
    }
    msg = work->msgs;
    for (n--; n >= 0; n--) {
        if (msg->n == 0) {
            assertion_failed(snow_file, 276);
        }
        switch (msg->data[0]) {
        case 0x0E4E:                    // "on"
            work->on = 1;
            break;
        case 0xC927:                    // "off"
            work->on = 0;
            break;
        default:
            work->dist = msg->data[0];
            break;
        }
        msg++;
    }
}

// A layer more than 1000 outside the box (the box about the point work->dist ahead of the camera) is placed again
// on its side; 1 then.
int snow_check(snow_work *work, snow_layer *layer)
{
    SVECTOR centre;
    SVECTOR ahead;
    SVECTOR look;
    SVECTOR *c;
    int d;

    vec_sub(&camera_final.v.target, &camera_final.v.eye, &look);
    vec_scale(&look, &ahead, vec_length(&look), work->dist);
    vec_add(&camera_final.v.eye, &ahead, &centre);
    c = &centre;
    d = layer->pos.vx - c->vx;
    if (d >= work->low.vx - 1000 && d <= work->high.vx + 1000) {
        d = layer->pos.vy - c->vy;
        if (d >= work->low.vy - 1000 && d <= work->high.vy + 1000) {
            d = layer->pos.vz - c->vz;
            if (d >= work->low.vz - 1000 && d <= work->high.vz + 1000) {
                return 0;
            }
        }
    }
    snow_place(work, layer, 1, c);
    return 1;
}

void snow_act(snow_work *work)
{
    snow_layer *layer;
    int i;

    if (!gamed_wind) {
        work->wind = 0;
    } else if (work->wind != 1) {
        work->wind = 1;
    }
    snow_messages(work);
    layer = work->layers;
    for (i = work->n; i > 0; i--) {
        if (!work->on) {
            layer->prim->flags |= 0x100;
            layer++;
        } else {
            layer->prim->flags &= ~0x100;
            if (!snow_check(work, layer)) {
                vec_add(&layer->pos, &layer->step, &layer->pos);
                vec_add(&layer->rot, &layer->spin, &layer->rot);
            }
            geom_place(&layer->pos, &layer->rot);
            if (work->recolour) {
                snow_copy_colours((TILE *)layer->prim->packs[gv_buffer], 32, work->colours);
            }
            geom_read_matrix_2(&layer->prim->world);
            layer++;
        }
    }
}

void snow_die(snow_work *work)
{
    snow_layer *layer;
    dg_prim *prim;
    int i;

    layer = work->layers;
    for (i = work->n; i > 0; i--) {
        prim = layer->prim;
        if (prim) {
            chanl_dequeue_prim(prim);
            prim_free(prim);
        }
        layer++;
    }
}

// 'n' is kept to 1..1024 dots.
void snow_options(snow_work *work)
{
    unsigned char *p;
    int n;
    int x;
    int y;
    int z;
    int axis;

    work->low = snow_low;
    work->high = snow_high;
    work->speed = snow_speed;
    work->spread = zero_vector;
    work->n = 32;
    if ((p = GCL_GetOption('l'))) {
        parse_vector(p, (short *)&work->low);
    }
    if ((p = GCL_GetOption('h'))) {
        parse_vector(p, (short *)&work->high);
    }
    if ((p = GCL_GetOption('s'))) {
        parse_vector(p, (short *)&work->speed);
    }
    if ((p = GCL_GetOption('w'))) {
        parse_vector(p, (short *)&work->spread);
    }
    if ((p = GCL_GetOption('n'))) {
        n = parse_int(p);
        if (n <= 0) {
            n = 1;
        }
        if (n > 1024) {
            n = 1024;
        }
        work->n = (n + 31) / 32;
    }
    work->dist = 6000;
    if (GCL_GetOption('c')) {
        work->dist = parse_int(parse_next());
    }
    if (GCL_GetOption('f')) {
        work->recolour = parse_int(parse_next());
    }
    // The side: the speed's longest axis, odd when that length is not 0 (the sign is not looked at).
    x = work->speed.vx;
    y = work->speed.vy;
    z = work->speed.vz;
    if (x < 0) {
        x = -x;
    }
    if (y < 0) {
        y = -y;
    }
    if (z < 0) {
        z = -z;
    }
    axis = 2;
    if (x >= y) {
        if (x >= z) {
            axis = 0;
            z = x;
        }
    } else if (y >= z) {
        axis = 1;
        z = y;
    }
    work->side = axis * 2 + (z > 0);
}

int snow_init(snow_work *work, int map)
{
    snow_layer *layer;
    dg_prim *prim;
    int i;

    GM_CurrentMap = map;
    snow_make_colours(work->colours, 32);
    layer = work->layers;
    for (i = work->n; i > 0; i--) {
        prim = snow_get_prim(1033, 32, 0, layer->flakes, &snow_rect);
        layer->prim = prim;
        if (!prim) {
            return -1;
        }
        snow_init_tiles((TILE *)prim->packs[0], (TILE *)prim->packs[1], 32, work->colours);
        snow_place(work, layer, 0, &control_list[0]->pos);
        layer++;
    }
    work->on = 1;
    return 0;
}

void *snow_new(int name, int map)
{
    snow_work *work;

    work = actor_new(5, sizeof(snow_work));
    if (work) {
        snow_options(work);
        actor_set_routines(&work->head, (actor_routine)snow_act, (actor_routine)snow_die, snow_file);
        if (snow_init(work, map) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}
