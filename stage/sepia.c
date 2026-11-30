// Colour-table changes through clutfx.c: every colour a dark grey under an added tile of one colour (sepia), or
// every colour the grey of its parts' mean.
#include "sdk.h"
#include "actor.h"
#include "mem.h"
#include "error.h"
#include "clutfx.h"

typedef struct {
    DR_TPAGE tpage[2];                  // by buffer: adding
    TILE tile[2];
} sepia_prims;

typedef struct {
    actor head;
    sepia_prims *prims;                 // none for the grey
} sepia_work;

extern int gv_buffer;
extern unsigned long *D_800B416C[2];        // chanl_channels[1].ot
extern unsigned short clut_buffer[512];     // goggle.c's buffer
// In each stage's data: where the colour tables (rows of 256 from y 196) are copied to and read from; y moves on.
extern RECT sepia_dim_to;                   // 768, 226, 256, 2
extern RECT sepia_dim_from;                 // 768, 196, 256, 2
extern RECT sepia_grey_to;                  // 768, 226, 256, 2
extern RECT sepia_grey_from;                // 768, 196, 256, 2
extern char sepia_file[];                   // "sepia.c"

// A colour's grey at half its parts' mean (85/512 of their sum), its top bit kept; black (0 or 0x8000) left as it
// is, and a colour made black still drawn (0x8000).
// Not built: kept as assembly until it matches (open-items.md).
unsigned short sepia_dim(unsigned short c)
{
    unsigned int m, n, d, t;

    d = c;
    if (c & 0x7FFF) {
        m = (c & 0x1F) + ((c & 0x3E0) >> 5) + ((c & 0x7C00) >> 10);
        t = c & 0x8000;
        n = m * 85;
        n >>= 9;
        d = n | n << 5 | n << 10 | t;
        if (!d) {
            d = 0x8000;
        }
    }
    return d;
}

// Dimmed copies of the colour tables: 15 pairs of rows through clut_buffer.
void sepia_dim_cluts(void)
{
    unsigned short *p;
    int i, n;

    sepia_dim_to.y = 226;
    sepia_dim_from.y = 196;
    for (i = 15; i > 0; i--) {
        DrawSync(0);
        StoreImage2(&sepia_dim_from, (unsigned long *)clut_buffer);
        DrawSync(0);
        p = clut_buffer;
        for (n = 512; n > 0; n--) {
            *p = sepia_dim(*p);
            p++;
        }
        LoadImage2(&sepia_dim_to, (unsigned long *)clut_buffer);
        sepia_dim_from.y += 2;
        sepia_dim_to.y += 2;
    }
}

// The tile, adding its colour, at the top of channel 1.
void sepia_act(sepia_work *work)
{
    unsigned long *ot;

    ot = D_800B416C[gv_buffer];
    addPrim(ot, &work->prims->tile[gv_buffer]);
    addPrim(ot, &work->prims->tpage[gv_buffer]);
}

// Both changes': the colour tables as they were.
void sepia_die(sepia_work *work)
{
    clutfx_stop();
    if (work->prims) {
        mem_void_area2((char *)work->prims);
    }
}

int sepia_init(sepia_work *work, short r, short g, short b)
{
    sepia_prims *prims;

    clutfx_start(sepia_dim_cluts, sepia_dim);
    work->prims = prims = mem_alloc_area2(sizeof(sepia_prims));
    if (!prims) {
        assertion_failed(sepia_file, 161);
    }
    setlen(&prims->tpage[0], 1);
    prims->tpage[0].code[0] = 0xE1000220;
    setlen(&prims->tpage[1], 1);
    prims->tpage[1].code[0] = 0xE1000220;
    setlen(&prims->tile[0], 3);
    setcode(&prims->tile[0], 0x62);
    prims->tile[0].x0 = -128;
    prims->tile[0].y0 = -15;
    prims->tile[0].w = 256;
    prims->tile[0].h = 30;
    prims->tile[1] = prims->tile[0];
    setRGB0(&prims->tile[0], r, g, b);
    setRGB0(&prims->tile[1], r, g, b);
    return 0;
}

void *sepia_new_tint(int r, int g, int b)
{
    sepia_work *work;

    work = actor_new(7, sizeof(sepia_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)sepia_act, (actor_routine)sepia_die, sepia_file);
        if (sepia_init(work, r, g, b) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}

// Nothing calls it.
void *sepia_new(void)
{
    return sepia_new_tint(64, 32, 0);
}

// A colour's grey: its parts' mean in all three, its top bit kept; 0 left as it is, and a colour made black still
// drawn (0x8000).
unsigned short sepia_grey(unsigned short c)
{
    int r, g, b, t;
    unsigned short d;

    if (!c) {
        return 0;
    }
    r = c & 0x1F;
    g = (c & 0x3E0) >> 5;
    b = (c & 0x7C00) >> 10;
    t = c & 0x8000;
    r = (r + g + b) / 3;
    d = r | r << 5 | r << 10 | t;
    if (!d) {
        d = 0x8000;
    }
    return d;
}

// Greyed copies of the colour tables, as sepia_dim_cluts.
void sepia_grey_cluts(void)
{
    unsigned short *p;
    int i, n;

    sepia_grey_to.y = 226;
    sepia_grey_from.y = 196;
    for (i = 15; i > 0; i--) {
        DrawSync(0);
        StoreImage2(&sepia_grey_from, (unsigned long *)clut_buffer);
        DrawSync(0);
        p = clut_buffer;
        for (n = 512; n > 0; n--) {
            *p = sepia_grey(*p);
            p++;
        }
        LoadImage2(&sepia_grey_to, (unsigned long *)clut_buffer);
        sepia_grey_from.y += 2;
        sepia_grey_to.y += 2;
    }
}

void sepia_grey_act(sepia_work *work)
{
}

int sepia_grey_init(sepia_work *work)
{
    clutfx_start(sepia_grey_cluts, sepia_grey);
    return 0;
}

// Lasts until the stage ends.
void *sepia_new_grey(void)
{
    sepia_work *work;

    work = actor_new(7, sizeof(sepia_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)sepia_grey_act, (actor_routine)sepia_die, sepia_file);
        if (sepia_grey_init(work) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}
