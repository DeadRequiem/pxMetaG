// Gas cloud: a see-through ring of 16 shaded quads on an ellipse, its colours scaled by a wobbling level; the first
// message fades it in, the second ("k") out, at the speed the message gives. Hidden while GM_GameStatus bit 3 is set.
#include "sdk.h"
#include "actor.h"
#include "message.h"
#include "mem.h"
#include "gcl.h"
#include "gte.h"
#include "prim.h"
#include "approach.h"
#include "stageutil.h"

typedef struct {
    DR_TPAGE tpage[2];                  // by buffer: the see-through mode
    POLY_G4 polys[2][16];               // by buffer: the ring
} gas_efct_prims;

typedef struct {
    actor head;
    int map;
    int name;
    gas_efct_prims *prims;
    SVECTOR color0;                     // points 0 and 1, at the size
    SVECTOR color1;                     // points 2 and 3, at 230
    int state;                          // 0 off, 1 fading in, 2 on, 3 fading out
    int made;
    int time;
    int speed;                          // the fade's step
    int level;                          // 0 to 4096
    int wobble;                         // the wobble's size, by 4096 of the level
    int freq;                           // the wobble's speed
    int blend;                          // the see-through mode
    int size;                           // across, at points 0 and 1
    int unknown_60;
    int scale;                          // down by 4096 of across
    char unknown_68[0x88 - 0x68];
} gas_efct_work;

extern int gv_buffer;
extern int GM_GameStatus;                   // gamed.c's
extern int GM_CurrentMap;
extern SVECTOR zero_vector;
extern unsigned long *D_800B416C[2];        // chanl_channels[1].ot
// In each stage's data:
extern unsigned short gas_efct_messages[2]; // 0xD182 (word not found), 0x006B "k"
extern char gas_efct_file[];                // "gas_efct.c"


void gas_efct_make(gas_efct_work *work);
void gas_efct_draw(gas_efct_work *work, int level);

// One buffer's ring: piece i from angle i * 256 to (i + 1) * 256.
void gas_efct_ring(gas_efct_work *work, POLY_G4 *poly)
{
    int inner;
    int size, outer;
    int r;                              // across at points 2 and 3
    int s, c, s2, c2;
    int i, a;

    r = 230;
    inner = work->scale * r / 4096;
    size = work->size;
    outer = size * work->scale / 4096;
    s = rsin(0);
    c = rcos(0);
    for (i = 0; i < 16; i++) {
        a = (i + 1) * 256;
        setPolyG4(poly);
        setSemiTrans(poly, 1);
        s2 = rsin(a);
        c2 = rcos(a);
        poly->x0 = c * size / 4096;
        poly->y0 = s * outer / 4096;
        poly->x1 = c2 * size / 4096;
        poly->y1 = s2 * outer / 4096;
        poly->x2 = c * r / 4096;
        poly->y2 = s * inner / 4096;
        poly->x3 = c2 * r / 4096;
        poly->y3 = s2 * inner / 4096;
        s = s2;
        c = c2;
        setRGB0(poly, 30, 30, 0);
        setRGB1(poly, 30, 30, 0);
        setRGB2(poly, 100, 100, 60);
        setRGB3(poly, 100, 100, 60);
        poly++;
    }
}

void gas_efct_act(gas_efct_work *work)
{
    int n;
    int state;
    int speed;

    if (!actor_pause_mask) {
        n = message_which(work->name, 2, gas_efct_messages);
        speed = message_found_arg();
        switch (n) {
        case 0:
            state = 1;
            work->speed = speed;
            break;
        case 1:
            state = 3;
            work->speed = speed;
            break;
        default:
            state = work->state;
            break;
        }
        if (!actor_pause_mask) {
            switch (state) {
            case 0:
                work->made = 0;
                break;
            case 1:
                if (!work->state) {
                    if (!work->made) {
                        work->made = state;
                        gas_efct_make(work);
                    }
                    work->level = 0;
                }
                if (!actor_pause_mask) {
                    work->level = approach_step(work->level, 4096, work->speed);
                }
                if (work->level == 4096) {
                    state = 2;
                }
                break;
            case 2:
                break;
            case 3:
                work->level = approach_step(work->level, 0, work->speed);
                if (!work->level) {
                    state = 0;
                    if (work->made) {
                        mem_void_area2((char *)work->prims);
                        work->made = 0;
                    }
                }
                break;
            }
            work->state = state;
        }
    }
    if (work->made) {
        gas_efct_draw(work, work->level);
    }
    work->time++;
}

void gas_efct_die(gas_efct_work *work)
{
    if (work->made) {
        mem_void_area2((char *)work->prims);
    }
}

int gas_efct_init(gas_efct_work *work, int name, int where)
{
    if (GCL_GetOption('c')) {
        parse_vector(parse_next(), (short *)&work->color0);
        parse_vector(parse_next(), (short *)&work->color1);
    }
    work->speed = option_int('s', 4096);
    work->wobble = option_int('w', 410);
    work->freq = option_int('f', 128);
    work->blend = option_int('b', 1);
    work->size = option_int0('r');
    work->scale = option_int('a', 3205);
    work->made = 0;
    work->time = 0;
    work->state = 0;
    return 0;
}

void *gas_efct_new_script(int name, int where)
{
    gas_efct_work *work;

    work = actor_new(3, sizeof(gas_efct_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)gas_efct_act, (actor_routine)gas_efct_die, gas_efct_file);
        if (gas_efct_init(work, name, where) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        work->map = where;
        work->name = name;
    }
    return work;
}

// The wobble is set to 410 and then to 0.
void *gas_efct_new(SVECTOR *color, int size, int blend)
{
    gas_efct_work *work;

    work = actor_new(3, sizeof(gas_efct_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)gas_efct_act, (actor_routine)gas_efct_die, gas_efct_file);
        work->speed = 4096;
        work->wobble = 410;
        work->color0 = zero_vector;
        work->color1 = *color;
        work->scale = 3205;
        work->wobble = 0;
        work->blend = blend;
        work->size = size;
        work->made = 0;
        work->time = 0;
        work->state = 0;
        work->name = 15246;
        work->map = GM_CurrentMap;
    }
    return work;
}

void gas_efct_make(gas_efct_work *work)
{
    gas_efct_prims *prims;

    work->prims = prims = mem_alloc_area2(sizeof(gas_efct_prims));
    if (!prims) {
        work->made = 0;
        return;
    }
    setlen(&prims->tpage[0], 1);
    prims->tpage[0].code[0] = 0xE1000200 | ((work->blend << 5) & 0x9FF);
    setlen(&prims->tpage[1], 1);
    prims->tpage[1].code[0] = 0xE1000200 | ((work->blend << 5) & 0x9FF);
    gas_efct_ring(work, prims->polys[0]);
    gas_efct_ring(work, prims->polys[1]);
}

// The colours by the level (the light matrix's diagonal), wobbling by its own size of it.
void gas_efct_draw(gas_efct_work *work, int level)
{
    MATRIX m;
    SVECTOR c;
    gas_efct_prims *prims;
    unsigned long *ot;
    POLY_G4 *poly;
    unsigned long rgb0, rgb1;
    int size;
    int buf;
    int i;

    buf = gv_buffer;
    prims = work->prims;
    ot = D_800B416C[buf];
    m = prim_identity;
    size = level * work->wobble >> 12;
    poly = prims->polys[buf];
    level += rsin(work->time * work->freq) * size >> 12;
    m.m[0][0] = m.m[1][1] = m.m[2][2] = level;
    SetLightMatrix(&m);
    gte_ldv0(&work->color0);
    gte_llv0_lm();
    gte_stsv(&c);
    gte_ldv0(&work->color1);
    gte_llv0_lm();
    poly->r0 = c.vx;
    poly->g0 = c.vy;
    poly->b0 = c.vz;
    gte_stsv(&c);
    rgb0 = *(unsigned long *)&poly->r0;
    poly->r1 = c.vx;
    poly->g1 = c.vy;
    poly->b1 = c.vz;
    rgb1 = *(unsigned long *)&poly->r1;
    if (!(GM_GameStatus & 8)) {
        for (i = 0; i < 16; i++) {
            *(unsigned long *)&poly->r0 = rgb0;
            *(unsigned long *)&poly->r1 = rgb0;
            *(unsigned long *)&poly->r2 = rgb1;
            *(unsigned long *)&poly->r3 = rgb1;
            addPrim(ot, poly);
            poly++;
        }
        addPrim(ot, &work->prims->tpage[gv_buffer]);
    }
}
