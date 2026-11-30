// Blur of the whole picture: each frame the last frame's, from the other buffer, drawn back see-through in four
// quarters with jittered, wobbling or shifted corners; channel 1's bottom a see-through black tile under the mask bit.
#include "sdk.h"
#include "actor.h"
#include "message.h"
#include "mem.h"
#include "control.h"
#include "gcl.h"
#include "util.h"

typedef struct {
    actor head;
    int name;                           // -1: no message ends it
    POLY_FT4 *polys[2][4];              // by buffer: only [0] is set, the four quarters
    char unknown_44[0x54 - 0x44];
    int mode;                           // 0 the wobble, half and half; 1 moved 8 right and down; 2 moved 8 left and
                                        // up; 3 the wobble, a quarter of it added
    int wobble;                         // the centre wobbles (mode 0 and 3)
    int time;                           // from a random start
    int delay;                          // frames before the first
    int left;                           // the picture's edges: 0, 0, 0, or 0, 24, 40 (inside cinema.c's bars, likely)
    int top;
    int bottom;
    int wx;                             // the middle's wobble
    int wy;
    char unknown_78[0x80 - 0x78];
} blur_work;

extern int gv_buffer;
extern unsigned long *D_800B416C[2];        // chanl_channels[1].ot
extern unsigned long *D_800B4358[2];        // chanl_channels[2].ot
// In each stage's data:
extern TILE blur_tiles[2];                  // by buffer
extern DR_STP blur_stp[2];                  // channel 1's
extern DR_STP blur_stp2[2];                 // channel 2's
extern char blur_file[];                    // "blur.c"

// Channel 1's bottom: a see-through black tile and the mask bit; channel 2's top: the mask bit.
void blur_tile(void)
{
    TILE *tile;
    unsigned long *ot;
    DR_STP *stp;
    DR_STP *stp2;
    int unused[2];                      // not used; the original's frame has room for it

    tile = &blur_tiles[gv_buffer];
    ot = D_800B416C[gv_buffer];
    SetTile(tile);
    tile->x0 = -160;
    tile->y0 = -112;
    tile->w = 320;
    tile->h = 224;
    setRGB0(tile, 0, 0, 0);
    setSemiTrans(tile, 1);
    addPrim(&ot[255], tile);
    stp = &blur_stp[gv_buffer];
    SetDrawStp(stp, 1);
    addPrim(&ot[255], stp);
    ot = D_800B4358[gv_buffer];
    stp2 = &blur_stp2[gv_buffer];
    SetDrawStp(stp2, 1);
    addPrim(ot, stp2);
}

// The four quarters (top left, top right, bottom left, bottom right) from buffer 1 - buf. shift: 1 the wobble (when
// the work has it), 2 moved 8 right and down, 3 moved 8 left and up. abr: the see-through mode.
// Not built: kept as assembly until it matches (open-items.md).
void blur_polys(POLY_FT4 *polys, blur_work *work, int unused, int buf, int abr, int shift)
{
    int unused_a[6];                    // not used; rx and ry sit where the original's frame has them
    int rx[3];
    int unused_b[6];
    int ry[3];
    int dx, dy;
    POLY_FT4 *p0, *p1, *p2, *p3;
    POLY_FT4 *start;
    int i, j, k, x;
    int l, t, r, b;

    start = polys;
    p0 = polys++;
    p1 = polys++;
    dx = 0;
    dy = 0;
    rx[0] = rand_around(2);
    rx[1] = rand_around(2);
    rx[2] = rand_around(2);
    ry[0] = rand_around(2);
    ry[1] = rand_around(2);
    ry[2] = rand_around(2);
    p2 = polys;
    p3 = p2 + 1;
    switch (shift) {
    case 1:
        if (work->wobble) {
            work->wx = (rsin(work->time * 41) + rsin(work->time * 30)) / 2048;
            work->wy = (rsin(work->time * 53) + rsin(work->time * 81)) / 2048;
        } else {
            work->wx = 0;
            work->wy = 0;
        }
        dx = 0;
        dy = 0;
        break;
    case 2:
        dx = 8;
        dy = 8;
        work->wx = 0;
        work->wy = 0;
        break;
    case 3:
        dx = -8;
        dy = -8;
        work->wx = 0;
        work->wy = 0;
        break;
    }
    p0->x0 = dx + work->left;
    p0->y0 = dy + work->top;
    p0->x1 = rx[0] + (short)(work->wx + 160);
    p0->y1 = dy + work->top;
    p0->x2 = dx + work->left;
    p0->y2 = ry[0] + (short)(work->wy + 112);
    p0->x3 = rx[1] + (short)(work->wx + 160);
    p0->y3 = ry[1] + (short)(work->wy + 112);
    p1->x0 = p0->x1;
    p1->y0 = p0->y1;
    p1->x1 = -dx - (short)(work->left - 320);
    p1->y1 = dy + work->top;
    p1->x2 = p0->x3;
    p1->y2 = p0->y3;
    p1->x3 = -dx - (short)(work->left - 320);
    p1->y3 = ry[2] + (short)(work->wy + 112);
    p2->x0 = p0->x2;
    p2->y0 = p0->y2;
    p2->x1 = p0->x3;
    p2->y1 = p0->y3;
    p2->x2 = dx + work->left;
    p2->y2 = -dy - (short)(work->bottom - 224);
    p2->x3 = rx[2] + (short)(work->wx + 160);
    p2->y3 = -dy - (short)(work->bottom - 224);
    p3->x0 = p0->x3;
    p3->y0 = p0->y3;
    p3->x1 = p1->x3;
    p3->y1 = p1->y3;
    p3->x2 = p2->x3;
    p3->y2 = p2->y3;
    p3->x3 = -dx - (short)(work->left - 320);
    p3->y3 = -dy - (short)(work->bottom - 224);
    l = work->left + 2;
    p0->u0 = p0->u2 = l;
    t = work->top + 2;
    p0->v0 = p0->v1 = t;
    r = 159 - work->wx;
    p0->u1 = p0->u3 = r;
    b = 111 - work->wy;
    p0->v2 = p0->v3 = b;
    l = 32 - work->wx;
    p1->u0 = p1->u2 = l;
    t = work->top + 2;
    p1->v0 = p1->v1 = t;
    r = 189 - work->left;
    p1->u1 = p1->u3 = r;
    b = 111 - work->wy;
    p1->v2 = p1->v3 = b;
    l = work->left + 2;
    p2->u0 = p2->u2 = l;
    t = 112 - work->wy;
    p2->v0 = p2->v1 = t;
    r = 159 - work->wx;
    p2->u1 = p2->u3 = r;
    b = 221 - work->bottom;
    p2->v2 = p2->v3 = b;
    l = 32 - work->wx;
    p3->u0 = p3->u2 = l;
    t = 112 - work->wy;
    p3->v0 = p3->v1 = t;
    r = 189 - work->left;
    p3->u1 = p3->u3 = r;
    b = 221 - work->bottom;
    p3->v2 = p3->v3 = b;
    polys = start;
    for (i = 0; i < 2; i++) {
        for (j = 0, x = 0; j < 2; j++, x += 160) {
            for (k = 0; k < 1; k++) {
                setPolyFT4(polys);
                polys->tpage = GetTPage(2, abr, (1 - buf) * 320 + (x & ~63), 0);
                setRGB0(polys, 128, 128, 128);
                setSemiTrans(polys, 1);
                polys++;
            }
        }
    }
}

void blur_act(blur_work *work)
{
    POLY_FT4 *p;
    unsigned long *ot;
    int abr, shift;
    int i;

    if (work->name != -1 && GM_CheckMessage(work, work->name, 0x3223)) {     // "kill"
        GV_DestroyActor(&work->head);
        return;
    }
    work->time++;
    blur_tile();
    if (work->delay > 0) {
        work->delay--;
        return;
    }
    shift = 1;
    abr = 0;
    p = work->polys[gv_buffer][0];
    ot = D_800B4358[gv_buffer];
    switch (work->mode) {
    case 0:
        break;
    case 1:
        shift = 2;
        break;
    case 2:
        shift = 3;
        break;
    case 3:
        abr = 3;
        break;
    }
    blur_polys(p, work, 0, gv_buffer, abr, shift);
    for (i = 0; i < 4; i++) {
        addPrim(ot, p);
        p++;
    }
}

void blur_die(blur_work *work)
{
    if (work->polys[0][0]) {
        mem_void_area2((char *)work->polys[0][0]);
    }
}

// full: the whole screen, otherwise inside the bars. The quarters are made before the edges and wobble are set, so
// with zeros; the act makes them again before each draw.
int blur_init(blur_work *work, int wobble, int full, int mode)
{
    POLY_FT4 *polys;

    polys = mem_alloc_area2(sizeof(POLY_FT4) * 8);
    if (!polys) {
        return -1;
    }
    work->polys[0][0] = polys;
    work->polys[1][0] = polys + 4;
    work->mode = mode;
    switch (mode) {
    case 0:
        break;
    case 1:
        mode = 0;
        break;
    case 2:
        mode = 0;
        break;
    }
    blur_polys(work->polys[0][0], work, 1, 0, mode, 1);
    blur_polys(work->polys[1][0], work, 1, 1, mode, 1);
    work->time = rand_below(4096);
    work->delay = 4;
    work->wobble = wobble;
    if (full) {
        work->left = 0;
        work->top = 0;
        work->bottom = 0;
    } else {
        work->left = 0;
        work->top = 24;
        work->bottom = 40;
    }
    return 0;
}

// Lasts until the stage ends.
void *blur_new(int wobble, int full, int mode)
{
    blur_work *work;

    work = actor_new(7, sizeof(blur_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)blur_act, (actor_routine)blur_die, blur_file);
        if (blur_init(work, wobble, full, mode) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        work->name = -1;
    }
    return work;
}

// Ended by "kill" to its name. 'd' is read three times from its first value, so wobble, full and mode are all
// that value (open-items.md).
void *blur_new_script(int name, int where)
{
    blur_work *work;
    unsigned char *p;
    int wobble, full, mode;

    wobble = 0;
    full = 0;
    mode = 0;
    work = actor_new(7, sizeof(blur_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)blur_act, (actor_routine)blur_die, blur_file);
        if ((p = GCL_GetOption('d'))) {
            wobble = parse_int(p);
            full = parse_int(p);
            mode = parse_int(p);
        }
        if (blur_init(work, wobble, full, mode) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        work->name = name;
    }
    return work;
}
