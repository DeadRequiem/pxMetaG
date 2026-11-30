// Cinema bars: bands across the top (24 lines) and bottom (40) subtracted from the screen, darkening over 60
// frames and lightening when the time runs out or the first message comes; the second ends them at once.
#include "sdk.h"
#include "actor.h"
#include "mem.h"
#include "error.h"
#include "stageutil.h"

typedef struct {
    DR_TPAGE tpage[2];                  // subtractive draw mode
    POLY_G4 shade[2][2];                // by buffer: top bar, bottom bar
    TILE fill[2][2];                    // the same, black, once both are full
} cinema_prims;

typedef struct {
    int frames;                         // to darken fully
    int frame;
    int bias;                           // added to the level
    int scale;                          // the level at the last frame, before the bias
} cinema_bar;

typedef struct {
    actor head;
    int name;
    int state;                          // 0 darkening, 1 lightening, 2 done
    int time;                           // frames before lightening; 30000 or more for ever
    int end;                            // when time runs out: lighten (0) or end at once; not set in this file
    cinema_prims *prims;
    cinema_bar bars[2];                 // screen edges, inner edges
} cinema_work;

extern int gv_buffer;
extern unsigned long *D_800B4358[2];        // chanl_channels[2].ot
// In each stage's data:
extern unsigned short cinema_messages[2];   // 0xD420 lightens, 0x745D ends (words not found)
extern char cinema_file[];                  // "cinema.c"


void cinema_act(cinema_work *work)
{
    unsigned long color[2];
    unsigned long *ot;
    cinema_bar *bar;
    TILE *fill;
    POLY_G4 *shade;
    unsigned long rgb;
    int i;
    int v;

    if (actor_pause_mask == 0) {
        switch (message_which(work->name, 2, cinema_messages)) {
        case 0:
            work->state = 1;
            work->time = 0;
            break;
        case 1:
            work->state = 2;
            work->time = 0;
            break;
        }
    }
    if (work->state == 2) {
        GV_DestroyActor(&work->head);
        return;
    }
    ot = D_800B4358[gv_buffer];
    for (i = 0; i < 2; i++) {
        bar = &work->bars[i];
        if (work->state == 0) {
            if (bar->frames > bar->frame) {
                bar->frame++;
            }
        } else if (work->state == 1) {
            bar->frame--;
        } else {
            bar->frame = 0;
            bar->bias = 0;
        }
        v = bar->scale * bar->frame / bar->frames;
        v += bar->bias;
        if (v > 255) {
            v = 255;
        } else if (v < 0) {
            v = 0;
        }
        color[i] = v | v << 8 | v << 16;
    }
    if (color[0] == 0xFFFFFF && color[1] == 0xFFFFFF) {
        fill = work->prims->fill[gv_buffer];
        addPrim(ot, &fill[0]);
        addPrim(ot, &fill[1]);
    } else {
        shade = work->prims->shade[gv_buffer];
        // each colour as a word; the first's keeps the code
        rgb = color[0];
        rgb |= *(unsigned long *)&shade[0].r0 & 0xFF000000;
        *(unsigned long *)&shade[0].r0 = rgb;
        *(unsigned long *)&shade[0].r1 = rgb;
        *(unsigned long *)&shade[1].r0 = rgb;
        *(unsigned long *)&shade[1].r1 = rgb;
        rgb = color[1];
        *(unsigned long *)&shade[0].r2 = rgb;
        *(unsigned long *)&shade[0].r3 = rgb;
        *(unsigned long *)&shade[1].r2 = rgb;
        *(unsigned long *)&shade[1].r3 = rgb;
        addPrim(ot, &shade[0]);
        addPrim(ot, &shade[1]);
    }
    addPrim(ot, &work->prims->tpage[gv_buffer]);
    if (work->state == 0) {
        if (work->time < 30000) {
            work->time--;
        }
        if (work->time < 0) {
            if (work->end) {
                work->state = 2;
            } else {
                work->state = 1;
            }
        }
    } else if (work->state == 1 && color[0] == 0 && color[1] == 0) {
        work->state = 2;
    }
}

void cinema_die(cinema_work *work)
{
    if (work->prims) {
        mem_void_area2((char *)work->prims);
    }
}

// dark: start fully dark.
int cinema_init(cinema_work *work, int time, int dark)
{
    cinema_prims *prims;
    POLY_G4 *shade;
    TILE *fill;
    unsigned long rgb;
    int top;
    int bottom;

    prims = mem_alloc_area2(sizeof(cinema_prims));
    top = 24;
    bottom = 40;
    work->prims = prims;
    if (!prims) {
        assertion_failed(cinema_file, 195);
    }
    setlen(&prims->tpage[0], 1);
    prims->tpage[0].code[0] = 0xE1000240;
    prims->tpage[1] = prims->tpage[0];
    shade = &prims->shade[0][0];
    setcode(shade, 0x3A);
    setlen(shade, 8);
    shade->x0 = 0;
    shade->y0 = 0;
    shade->x1 = 320;
    shade->y1 = 0;
    shade->x2 = 0;
    shade->y2 = top;
    shade->x3 = 320;
    shade->y3 = top;
    rgb = *(unsigned long *)&shade->r0;
    rgb &= 0xFF000000;
    *(unsigned long *)&shade->r0 = rgb;
    *(unsigned long *)&shade->r1 = rgb;
    *(unsigned long *)&shade->r2 = rgb;
    *(unsigned long *)&shade->r3 = rgb;
    shade[1] = shade[0];
    shade++;
    shade->y0 = 224;
    shade->y1 = 224;
    shade->y3 = shade->y2 = 224 - bottom;
    prims->shade[1][0] = prims->shade[0][0];
    prims->shade[1][1] = prims->shade[0][1];
    fill = &prims->fill[0][0];
    setlen(fill, 3);
    setcode(fill, 0x60);
    fill->x0 = 0;
    fill->y0 = 0;
    fill->w = 320;
    fill->h = top;
    fill->r0 = 0;
    fill->g0 = 0;
    fill->b0 = 0;
    prims->fill[0][1] = prims->fill[0][0];
    fill = &prims->fill[0][1];
    fill->y0 = 224 - bottom;
    fill->h = bottom;
    prims->fill[1][0] = prims->fill[0][0];
    prims->fill[1][1] = prims->fill[0][1];
    work->bars[0].frames = 60;
    work->bars[1].frames = 60;
    work->bars[0].frame = 0;
    work->bars[0].bias = 0;
    work->bars[0].scale = 384;
    work->bars[1].frame = 0;
    work->bars[1].bias = -128;
    work->bars[1].scale = 384;
    if (dark) {
        work->bars[0].frame = work->bars[0].frames;
        work->bars[1].frame = work->bars[1].frames;
    }
    work->time = time;
    return 0;
}

void *cinema_new(int time, int dark)
{
    cinema_work *work;

    work = actor_new(3, sizeof(cinema_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)cinema_act, (actor_routine)cinema_die, cinema_file);
        if (cinema_init(work, time, dark) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        work->name = 0x7A05;
    }
    return work;
}

// The bars start lightening next frame.
int cinema_stop(cinema_work *work)
{
    work->time = 0;
    return 0;
}

void *cinema_new_script(int name)
{
    cinema_work *work;
    int time;

    work = actor_new(3, sizeof(cinema_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)cinema_act, (actor_routine)cinema_die, cinema_file);
        time = option_int0('t');
        if (cinema_init(work, time, option_int0('e')) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        work->name = name;
    }
    return work;
}
