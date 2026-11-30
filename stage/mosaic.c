// Mosaic: a square of the screen about a point drawn again as a grid of cells, each one colour from a jittered
// point of the last frame's picture, over a masked black tile; the first message turns it on, the second ("k") off.
#include "sdk.h"
#include "actor.h"
#include "mem.h"
#include "gcl.h"
#include "display.h"
#include "geom.h"
#include "util.h"
#include "stageutil.h"

typedef struct {
    DR_STP stp[2];                      // by buffer
    TILE tile[2];                       // by buffer
    POLY_FT4 *polys[2];                 // by buffer: the cells, after this block
} mosaic_prims;

typedef struct {
    actor head;
    int name;
    MATRIX *target;                     // the place is its translation
    MATRIX place;                       // the target of one made by a script
    mosaic_prims *prims;
    int size;                           // across, at distance 1 (by the projection distance)
    int cols;
    int rows;
    int cw;                             // a cell's size
    int ch;
    int on;
    int yoff;                           // added to the place's y
    DVECTOR xy;                         // the grid's top left on the screen
} mosaic_work;

// The scratchpad's words while the grid is made.
typedef struct {
    int t;
    int rx;                             // the samples' jitter
    int ry;
    short x0, y0;                       // the grid's top left
    short x, x2;                        // a column's left and right
    short y, y2;                        // a row's top and bottom
    unsigned char *vp;                  // the next row's v
    unsigned char u, v;
    unsigned char vs[1];                // each row's v
} mosaic_scratch;

extern int gv_buffer;
extern unsigned long *D_800B416C[2];        // chanl_channels[1].ot
extern MATRIX D_800B417C;                   // chanl_channels[1].view
extern short D_800B41BC;                    // chanl_channels[1].screen_dist
extern unsigned long *D_800B4358[2];        // chanl_channels[2].ot
// In each stage's data:
extern unsigned short mosaic_messages[2];   // 0xD182 (word not found), 0x006B "k"
extern unsigned char mosaic_name[];         // "Mosaic"
extern char mosaic_file[];                  // "mosaic.c"

void mosaic_init_polys(POLY_FT4 *poly, int n)
{
    for (; n > 0; n--) {
        SetPolyFT4(poly);
        setRGB0(poly, 128, 128, 128);
        poly++;
    }
}

// The cells, column by column: each takes its colour from one point (u, v) jittered by up to a cell; v is the
// same along a row. tpage and u_off are for the grid's left; the page moves on when u passes 255.
void mosaic_grid(mosaic_work *work, POLY_FT4 *poly, unsigned short tpage, int u_off)
{
    mosaic_scratch *s;
    unsigned long *ot;
    int j, k;

    ot = D_800B4358[gv_buffer];
    s = (mosaic_scratch *)getScratchAddr(0);
    s->x0 = work->xy.vx;
    s->y0 = work->xy.vy;
    s->rx = rand() * work->cw >> 15;
    s->ry = rand() * work->ch >> 15;
    s->vp = s->vs;
    s->y = s->y0;
    for (k = work->rows; k > 0; k--) {
        s->t = s->y + s->ry;
        if (s->t < 0) {
            *s->vp = 0;
        } else if (s->t >= 224) {
            *s->vp = 223;
        } else {
            *s->vp = s->t;
        }
        s->vp++;
        s->y += work->ch;
    }
    s->x2 = s->x0;
    for (j = work->cols; j > 0; j--) {
        s->x = s->x2;
        s->x2 += work->cw;
        if (s->x2 < 0 || s->x > 320) {
            continue;
        }
        s->t = s->x + s->rx;
        if (s->t < 0) {
            s->t = 0;
        } else if (s->t >= 320) {
            s->t = 319;
        }
        s->t += u_off - s->x0;
        if (!(s->t & ~0xFF)) {
            s->u = s->t;
        } else {
            s->u = s->t - 64;
            u_off -= 64;
            tpage++;
        }
        s->vp = s->vs;
        s->y2 = s->y0;
        for (k = work->rows; k > 0; k--) {
            s->y = s->y2;
            s->y2 += work->ch;
            poly->x0 = s->x;
            poly->x2 = s->x;
            poly->x1 = s->x2;
            poly->x3 = s->x2;
            poly->y0 = s->y;
            poly->y1 = s->y;
            poly->y2 = s->y2;
            poly->y3 = s->y2;
            s->v = *s->vp;
            s->vp++;
            *(unsigned short *)&poly->u0 = *(unsigned short *)&s->u;
            *(unsigned short *)&poly->u1 = *(unsigned short *)&s->u;
            *(unsigned short *)&poly->u2 = *(unsigned short *)&s->u;
            *(unsigned short *)&poly->u3 = *(unsigned short *)&s->u;
            poly->tpage = tpage;
            addPrim(ot, poly);
            poly++;
        }
    }
}

// On: about the target's place on the screen, a square of size by the projection distance over the depth (a
// quarter of it), split into cols by rows cells; behind it a black tile with the mask bit.
void mosaic_act(mosaic_work *work)
{
    SVECTOR pos;
    DVECTOR sxy;
    MATRIX m;
    long p;
    long flag;
    int dist;
    int z;
    int size;
    int w;
    int x, tx, u;
    POLY_FT4 *polys;
    unsigned long *ot;
    unsigned long **ots;
    TILE *tile;
    DR_STP *stp;
    int half;

    if (!actor_pause_mask) {
        switch (message_which(work->name, 2, mosaic_messages)) {
        case 0:
            work->on = 1;
            break;
        case 1:
            work->on = 0;
            break;
        }
    }
    if (work->on) {
        ots = D_800B416C;
        m = D_800B417C;
        display_squash(&m);
        dist = D_800B41BC;
        geom_set_matrix(&m);
        pos.vx = work->target->t[0];
        pos.vy = work->target->t[1] + work->yoff;
        pos.vz = work->target->t[2];
        z = RotTransPers(&pos, (long *)&work->xy, &p, &flag);
        if (flag >= 0) {
            size = work->size * dist / z;
            w = size >> 2;
            p = w;                      // stored, never read
            work->cw = w / work->cols;
            work->ch = w / work->rows;
            sxy = work->xy;
            work->xy.vx = (short)(work->xy.vx + 160) - work->cw * work->cols / 2;
            work->xy.vy = (short)(work->xy.vy + 112) - work->ch * work->rows / 2;
            x = work->xy.vx + gv_buffer * 320;
            tx = x & ~63;
            if (tx < 0) {
                tx = 0;
            }
            u = x - tx;
            polys = work->prims->polys[gv_buffer];
            mosaic_grid(work, polys, GetTPage(2, 0, tx, 0), u);
            ot = ots[gv_buffer];
            tile = &work->prims->tile[gv_buffer];
            setlen(tile, 3);
            setcode(tile, 0x60);
            setRGB0(tile, 0, 0, 0);
            half = w / 2;
            tile->x0 = sxy.vx - half;
            tile->y0 = sxy.vy - half;
            tile->w = w;
            tile->h = w;
            addPrim(&ot[255], tile);
            stp = &work->prims->stp[gv_buffer];
            SetDrawStp(stp, 1);
            addPrim(&ot[255], stp);
        }
    }
}

void mosaic_die(mosaic_work *work)
{
    if (work->prims) {
        mem_void_area2((char *)work->prims);
    }
}

// n by n cells of 16 at first; yoff added to the place's y.
int mosaic_init(mosaic_work *work, MATRIX *target, int size, int n, int yoff)
{
    mosaic_prims *prims;

    work->cols = n;
    work->rows = n;
    n *= n;
    work->target = target;
    work->size = size;
    work->cw = 16;
    work->ch = 16;
    prims = mem_alloc_area2(n * sizeof(POLY_FT4) * 2 + sizeof(mosaic_prims));    // not checked (open-items.md)
    work->prims = prims;
    prims->polys[0] = (POLY_FT4 *)(prims + 1);
    work->prims->polys[1] = work->prims->polys[0] + n;
    work->yoff = yoff;
    mosaic_init_polys(work->prims->polys[0], n);
    mosaic_init_polys(work->prims->polys[1], n);
    return 0;
}

// On at once.
void *mosaic_new(MATRIX *target, int size, int n, int yoff)
{
    mosaic_work *work;

    work = actor_new(3, sizeof(mosaic_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)mosaic_act, (actor_routine)mosaic_die, mosaic_file);
        if (mosaic_init(work, target, size, n, yoff) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        work->on = 1;
        work->name = name_code(mosaic_name);
    }
    return work;
}

void *mosaic_new_script(int name, int where)
{
    mosaic_work *work;
    SVECTOR pos;
    int size, n;

    work = actor_new(3, sizeof(mosaic_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)mosaic_act, (actor_routine)mosaic_die, mosaic_file);
        size = option_int('s', 500);
        n = option_int('d', 4);
        work->on = option_int0('f');
        option_vector0('p', &pos);
        work->place.t[0] = pos.vx;
        work->place.t[1] = pos.vy;
        work->place.t[2] = pos.vz;
        if (mosaic_init(work, &work->place, size, n, 0) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        work->name = name;
    }
    return work;
}
