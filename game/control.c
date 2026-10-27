// Controls: GM_ActControl moves an actor each frame by its messages, step, walls, turn, floor and ceiling.
// Controls with a name are kept in control_list (up to 96, the player's first).
#include "sdk.h"
#include "approach.h"
#include "control.h"
#include "error.h"
#include "floor.h"
#include "gcl.h"
#include "geom.h"
#include "line.h"
#include "map.h"
#include "matrix.h"
#include "mem.h"
#include "radius.h"
#include "traparea.h"
#include "util.h"
#include "wall.h"

extern SVECTOR zero_vector;             // its file is not known (docs/open-items.md)

int GM_CurrentMap;                      // the bits of the maps in use
int control_count;
control control_none;                   // stands in the player's place
control *control_list[96];

int control_list_add(control *c)
{
    int n;

    if (!c) {
        assertion_failed("control.c", 166);
    }
    if (c->name == 0x21CA) {            // the player's
        control_list[0] = c;
    } else {
        n = control_count;
        if (n >= 96) {
            return -1;
        }
        control_list[n] = c;
        control_count = n + 1;
    }
    return 0;
}

void control_list_remove(control *c)
{
    int n, i;
    control **p;

    if (!c) {
        assertion_failed("control.c", 187);
    }
    n = control_count;
    p = control_list;
    for (i = n; i > 0; i--, p++) {
        if (*p == c) {
            goto found;
        }
    }
    print_error("dequeued invalid where %x\n", c);
    return;
found:
    if (p != control_list) {
        n--;
        *p = control_list[n];
        control_count = n;
    } else {
        *p = &control_none;
    }
}

void control_list_init(void)
{
    control_list[0] = &control_none;
    control_count = 1;
}

static __inline__ void control_messages(control *c)
{
    message *m;
    map_record *map;
    int n, to_map, to_pos;

    to_map = 0xF9AD;
    to_pos = 0x89CB;
    n = message_receive(c->name, &c->messages);
    c->n_messages = n;
    m = c->messages;
    for (n--; n >= 0; m++, n--) {
        if (m->data[0] == to_map) {
            map = map_find(m->data[1]);
            if (!map) {
                print_error("map %d not found\n", m->data[1]);
            } else {
                c->map = map;
            }
        } else if (m->data[0] == to_pos) {
            c->pos.vx = m->data[1];
            c->pos.vy = m->data[2];
            c->pos.vz = m->data[3];
            c->floor = -32000;
            c->ceiling = 32000;
        }
    }
}

int InitControl(control *c, int name, int map)
{
    if (!map) {
        map = GM_CurrentMap;
    }
    GM_CurrentMap = map;
    mem_clear((char *)c, sizeof(control));
    c->map = map_from_bits(map);
    if (!c->map) {
        printf("InitControl : no map %X\n", map);
        return -1;
    }
    c->name = name;
    if (name) {
        trap_event_init(&c->event, name);
        if (control_list_add(c) < 0) {
            return -1;
        }
    }
    c->height = 850;
    c->fixed_y = -32767;
    c->radius = c->f38 = 450;
    c->wall_mask = 2;
    c->skip = 2;
    c->floor = -32000;
    c->ceiling = 32000;
    return 0;
}

// A step that meets a wall is cut to end r short of it.
static __inline__ void control_test_step(control *c, hzd_handler *hzd, int r)
{
    SVECTOR to;
    int len, k;

    vec_add(&c->pos, &c->step, &to);
    if (line_test(hzd, &c->pos, &to, 15, c->wall_mask)) {
        c->touch = 1;
        c->segs[0] = line_hit_rec();
        c->wall_codes[0] = line_hit_code();
        line_hit_offset(c->walls);
        len = vec_length(c->walls);
        k = len - r;
        if (k < 0) {
            vec_scale(c->walls, &to, len, -k);
            vec_sub(&zero_vector, &to, &to);
        } else {
            vec_scale(c->walls, &to, len, k);
        }
        c->step = to;
    }
}

static __inline__ void control_turn(control *c)
{
    int n;

    n = c->interp;
    if (!n) {
        approach_angle_quarter_v((short *)&c->rot, (short *)&c->turn, 3);
    } else {
        approach_angle_frames_v((short *)&c->rot, (short *)&c->turn, n, 3);
        c->interp = n - 1;
    }
}

static __inline__ void control_levels(control *c, hzd_handler *hzd)
{
    int levels[2];
    int y, h, f, low;

    y = c->pos.vy + c->step.vy;
    h = c->height;
    c->level_hit = 0;
    f = floor_find(hzd, &c->pos, 3);
    floor_hit_heights(levels);
    c->walls[0].pad = floor_hit_flags();
    // A ceiling within 199 of the last floor counts as the floor.
    if ((f & 2) && (unsigned int)(levels[1] - c->floor + 199) < 399) {
        levels[0] = levels[1];
        f &= ~2;
    }
    if (!(f & 1)) {
        levels[0] = 0;
    }
    if (!(f & 2)) {
        levels[1] = 32000;
    }
    low = h;
    if (f & 1) {
        low += levels[0];
    }
    if (y < low) {
        y = low;
        c->level_hit = 1;
    } else if ((f & 2) && levels[1] - h < y) {
        y = levels[1] - h;
        c->level_hit = 2;
    }
    c->floor = levels[0];
    c->ceiling = levels[1];
    c->pos.vy = y;
}

// Pushed out of the walls; if they would hold it, moved back half the radius along the step, once.
static __inline__ void control_push(control *c, hzd_handler *hzd)
{
    SVECTOR adj, back;
    int n, pushed;

    pushed = 0;
    c->pos.vx += c->step.vx;
    c->pos.vz += c->step.vz;
    if (!(c->skip & 4)) {
    again:
        n = radius_test(hzd, &c->pos, 500, 12, c->wall_mask);
        if (n > 0) {
            c->touch = n;
            radius_hit_recs(c->segs);
            radius_hit_codes(c->wall_codes);
            radius_hit_vectors(c->walls);
            if (!wall_push(c->walls, n, c->radius, &adj) && !pushed) {
                vec_scale(&c->step, &back, vec_length(&c->step), c->radius / 2);
                pushed = 1;
                back.vy = 0;
                vec_sub(&c->pos, &back, &c->pos);
                goto again;
            }
            c->pos.vx += adj.vx;
            c->pos.vz += adj.vz;
        }
    }
}

// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
void GM_ActControl(control *c)
{
    hzd_handler *hzd;
    int r, y, d;

    hzd = c->map->hzd;
    if (c->name && !(c->skip & 1)) {
        control_messages(c);
    }
    GM_CurrentMap = c->map->bits;
    if (c->radius > 0) {
        c->touch = 0;
        if (c->fixed_y != -32767) {
            y = c->pos.vy;
            c->pos.vy = c->fixed_y;
        }
        r = c->radius / 2;
        d = c->step.vx;
        if (d < 0) {
            d = -d;
        }
        if (c->step.vz > 0) {
            d += c->step.vz;
        } else {
            d -= c->step.vz;
        }
        if (r < d || (c->skip & 0xC)) {
            control_test_step(c, hzd, r);
        }
        control_push(c, hzd);
        if (c->fixed_y != -32767) {
            c->pos.vy = y;
        }
        control_turn(c);
        control_levels(c, hzd);
    } else if (c->radius < 0) {
        c->touch = 0;
        c->pos.vx += c->step.vx;
        c->pos.vz += c->step.vz;
        control_turn(c);
        if (c->radius >= -1) {
            control_levels(c, hzd);
        }
    }
    if (!(c->skip & 2)) {
        c->event.pos = c->pos;
        c->event.pos.pad = c->rot.vy;
        trap_area_check(hzd, &c->event);
    }
    geom_place(&c->pos, &c->rot);
}

void control_free(control *c)
{
    if (c->name) {
        control_list_remove(c);
    }
}

void GM_ConfigControlVector(control *c, SVECTOR *pos, SVECTOR *rot)
{
    if (pos) {
        c->pos = *pos;
    }
    if (rot) {
        c->rot = *rot;
    }
}

void GM_ConfigControlMatrix(control *c, MATRIX *m)
{
    c->pos.vx = m->t[0];
    c->pos.vy = m->t[1];
    c->pos.vz = m->t[2];
    matrix_angles_yxz(m, &c->rot);
    c->turn = c->rot;
}

void GM_ConfigControlString(control *c, unsigned char *pos, unsigned char *rot)
{
    if (pos) {
        parse_vector(pos, (short *)&c->pos);
    }
    if (rot) {
        parse_vector(rot, (short *)&c->rot);
    }
    c->turn = c->rot;
}

void GM_ConfigControlHazard(control *c, int height, int radius, int f38)
{
    c->height = height;
    c->radius = radius;
    c->f38 = f38;
}

void GM_ConfigControlAttribute(control *c, int attribute)
{
    c->attribute = attribute;
}

void GM_ConfigControlInterp(control *c, int interp)
{
    c->interp = interp;
}

// 2 if the second wall touched is within dist, else 1 for the first; a record with h0 < 0 always counts.
int control_touching(control *c, int dist)
{
    int n;

    n = c->touch;
    if (!n) {
        return 0;
    }
    if (n == 2) {
        if (c->segs[1]->h0 < 0 || vec_length(&c->walls[1]) <= dist) {
            return 2;
        }
    }
    if (c->segs[0]->h0 < 0 || vec_length(&c->walls[0]) <= dist) {
        return 1;
    }
    return 0;
}

void GM_ConfigControlRadarparam(control *c, unsigned short r0, unsigned short r1, unsigned short r2,
                                unsigned short r3)
{
    c->radar[0] = r0;
    c->radar[1] = r1;
    c->radar[2] = r2;
    c->radar[3] = r3;
}

void GM_ConfigControlTrapCheck(control *c)
{
    c->skip &= ~2;
}

message *GM_CheckMessage(void *unused, int address, int code)
{
    message *m;
    int n;

    n = message_receive(address, &m);
    for (n--; n >= 0; n--) {
        if (m->data[0] == code) {
            return m;
        }
        m++;
    }
    return 0;
}
