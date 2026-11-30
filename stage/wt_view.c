// Under-water view: while the camera is inside the 'b' box, the picture redrawn from itself in sprites two rows high,
// shifted by a wave moving up the screen, tinted 'c', with black bands at the top and bottom.
#include "sdk.h"
#include "actor.h"
#include "chanl.h"
#include "gcl.h"
#include "mem.h"

typedef struct {
    DR_TPAGE tpage[4];                  // texture pages at x 0, 320 (each buffer's own picture), 128 and 448
    DR_PRIO prio[2];
    SPRT sprts[4][122];                 // left halves per buffer, then right halves
    TILE bands[4];                      // per buffer (at buffer * 2): top, bottom
    TILE screen[2];
} wt_view_buffer;

typedef struct {
    actor head;
    int map;
    int name;
    SVECTOR box[2];                     // the 'b' option
    wt_view_buffer *buffer;
    CVECTOR colour;                     // the 'c' option
    int on;                             // the camera inside the box
    int unknown_44;
    int time;                           // frames, not counted while anything is paused
} wt_view_work;

extern int gv_buffer;
extern int actor_pause_mask;
// In each stage's data:
extern short wt_view_wave[32];          // set by wt_view_wave_init: rsin(i * 128) / 1024
extern char wt_view_over[];             // "(wt_view.c) Over prims !!!\n"
extern char wt_view_file[];             // "wt_view.c"

int wt_view_alloc(wt_view_work *work);
void wt_view_draw(wt_view_work *work);
void wt_view_wave_init(void);

// Left halves: 160 wide, 2 high, from x -160.
void wt_view_left(SPRT *a, SPRT *b, CVECTOR *colour)
{
    SPRT s;
    int i;

    SetSprt(&s);
    s.x0 = -160;
    s.y0 = -112;
    s.w = 160;
    s.h = 2;
    s.u0 = 0;
    s.v0 = 0;
    s.r0 = colour->r;
    s.g0 = colour->g;
    s.b0 = colour->b;
    for (i = 122; i >= 0; i--) {
        *a = s;
        *b = *a;
        a++;
        b++;
    }
}

// Right halves: from x 0, the texture from u 32.
void wt_view_right(SPRT *a, SPRT *b, CVECTOR *colour)
{
    SPRT s;
    int i;

    SetSprt(&s);
    s.y0 = -112;
    s.w = 160;
    s.h = 2;
    s.x0 = 0;
    s.u0 = 32;
    s.v0 = 0;
    s.r0 = colour->r;
    s.g0 = colour->g;
    s.b0 = colour->b;
    for (i = 122; i >= 0; i--) {
        *a = s;
        *b = *a;
        a++;
        b++;
    }
}

void wt_view_act(wt_view_work *work)
{
    SVECTOR eye;
    unsigned long *ot;
    TILE *tile;
    DR_PRIO *prio;
    int in;

    ot = chanl_channels[1].ot[gv_buffer];
    eye.vx = chanl_channels[1].eye.t[0];
    eye.vy = chanl_channels[1].eye.t[1];
    eye.vz = chanl_channels[1].eye.t[2];
    in = 0;
    if (work->box[0].vx < eye.vx && eye.vx < work->box[1].vx && work->box[0].vy < eye.vy &&
        eye.vy < work->box[1].vy && work->box[0].vz < eye.vz) {
        in = eye.vz < work->box[1].vz;
    }
    if (in != work->on) {
        if (work->on) {
            mem_void_area2((char *)work->buffer);
            work->on = 0;
        } else if (wt_view_alloc(work) == 0) {
            work->on = 1;
        }
    }
    if (!work->on) {
        return;
    }
    wt_view_draw(work);
    tile = &work->buffer->screen[gv_buffer];
    addPrim(&ot[255], tile);
    prio = &work->buffer->prio[gv_buffer];
    SetPriority(prio, 0, 1);
    addPrim(&ot[255], prio);
    if (!actor_pause_mask) {
        work->time++;
    }
}

void wt_view_die(wt_view_work *work)
{
    if (work->buffer) {
        mem_void_area2((char *)work->buffer);
    }
}

int wt_view_init(wt_view_work *work, int name, int map)
{
    work->colour.r = 100;
    work->colour.g = 128;
    work->colour.b = 120;
    if (GCL_GetOption('b')) {
        parse_vector(parse_next(), &work->box[0].vx);
        parse_vector(parse_next(), &work->box[1].vx);
    }
    if (GCL_GetOption('c')) {
        work->colour.r = parse_int(parse_next());
        work->colour.g = parse_int(parse_next());
        work->colour.b = parse_int(parse_next());
    }
    wt_view_wave_init();
    work->on = 0;
    return 0;
}

int wt_view_init_box(wt_view_work *work, SVECTOR *box, CVECTOR *colour)
{
    work->box[0] = box[0];
    work->box[1] = box[1];
    work->colour = *colour;
    wt_view_wave_init();
    work->on = 0;
    return 0;
}

void *wt_view_new(int name, int map)
{
    wt_view_work *work;

    work = actor_new(3, sizeof(wt_view_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)wt_view_act, (actor_routine)wt_view_die, wt_view_file);
        if (wt_view_init(work, name, map) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        work->map = map;
        work->name = name;
    }
    return work;
}

void *wt_view_new_box(int name, int map, SVECTOR *box, CVECTOR *colour)
{
    wt_view_work *work;

    work = actor_new(3, sizeof(wt_view_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)wt_view_act, (actor_routine)wt_view_die, wt_view_file);
        if (wt_view_init_box(work, box, colour) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        work->map = map;
        work->name = name;
    }
    return work;
}

int wt_view_alloc(wt_view_work *work)
{
    wt_view_buffer *buf;
    wt_view_buffer *b;
    wt_view_buffer *c;

    buf = mem_alloc_area2(sizeof(wt_view_buffer));
    work->buffer = buf;
    if (!buf) {
        return -1;
    }
    wt_view_left(buf->sprts[0], buf->sprts[1], &work->colour);
    wt_view_right(buf->sprts[2], buf->sprts[3], &work->colour);
    SetDrawTPage(&buf->tpage[0], 0, 1, GetTPage(2, 0, 0, 0));
    SetDrawTPage(&buf->tpage[1], 0, 1, GetTPage(2, 0, 320, 0));
    SetDrawTPage(&buf->tpage[2], 0, 1, GetTPage(2, 0, 128, 0));
    SetDrawTPage(&buf->tpage[3], 0, 1, GetTPage(2, 0, 448, 0));
    b = work->buffer;
    SetTile(&b->bands[0]);
    b->bands[0].x0 = -160;
    b->bands[0].w = 320;
    b->bands[0].h = 6;
    setRGB0(&b->bands[0], 0, 0, 0);
    b->bands[1] = b->bands[0];
    b->bands[0].y0 = -112;
    b->bands[1].y0 = 106;
    b->bands[2] = b->bands[0];
    b->bands[3] = b->bands[1];
    c = work->buffer;
    setlen(&c->screen[0], 3);
    setcode(&c->screen[0], 0x60);
    c->screen[0].x0 = -160;
    c->screen[0].y0 = -112;
    c->screen[0].w = 320;
    c->screen[0].h = 224;
    setRGB0(&c->screen[0], 0, 0, 0);
    c->screen[1] = c->screen[0];
    return 0;
}

void wt_view_wave_init(void)
{
    int i;

    for (i = 0; i < 32; i++) {
        wt_view_wave[i] = rsin(i * 128) / 1024;
    }
}

// The picture redrawn from itself in sprites two rows high, rows moved up (or not) listed from 0x1F800200 up and
// rows moved down from 0x1F800400 down, so that each row is read before it is overwritten.
// Not built: kept as assembly until it matches (open-items.md).
void wt_view_draw(wt_view_work *work)
{
    unsigned long *ot;
    short *from;                        // walks the table while it is filled, then its start
    short *up;
    short *down;
    SPRT *s;
    int n_up;
    int n_down;
    int y;                              // the row, then the count left in a list
    int t;                              // the wave's step, then the rows split
    short off;

    ot = chanl_channels[1].ot[gv_buffer];
    addPrim(ot, &work->buffer->bands[gv_buffer * 2]);
    addPrim(ot, &work->buffer->bands[gv_buffer * 2 + 1]);
    up = (short *)getScratchAddr(0x80);
    down = (short *)getScratchAddr(0x100);
    from = (short *)getScratchAddr(3);
    for (y = 6, t = work->time; y < 218; t++, y += 2, from += 2) {
        off = wt_view_wave[t & 31];
        if (off <= 0) {
            *from = off + y;
            *up++ = y;
        } else {
            *from = off + y;
            *--down = y;
        }
    }
    from = (short *)getScratchAddr(0);
    t = 0;
    n_up = up - (from + 256);
    n_down = (from + 512) - down;
    s = work->buffer->sprts[2 + gv_buffer];
    {
        short r;

        up = from + 256;
        for (y = n_up; y > 0; y--) {
            if (*up - from[*up] != 1) {
                r = *up;
                s->y0 = r - 112;
                s->v0 = from[*up++];
                s->h = 2;
            } else {
                r = *up;
                s->y0 = r - 112;
                s->v0 = from[*up];
                s->h = 1;
                t++;
                addPrim(ot, s);
                s++;
                s->y0 = *up - 111;
                s->v0 = from[*up++] + 1;
                s->h = 1;
            }
            addPrim(ot, s);
            s++;
        }
        down = from + 512 - n_down;
        for (y = n_down; y > 0; y--) {
            s->y0 = *down - 112;
            s->v0 = from[*down++];
            s->h = 2;
            addPrim(ot, s);
            s++;
        }
    }
    addPrim(ot, &work->buffer->tpage[2 + gv_buffer]);
    s = work->buffer->sprts[gv_buffer];
    {
        short r;

        up = from + 256;
        for (y = n_up; y > 0; y--) {
            if (*up - from[*up] != 1) {
                r = *up;
                s->y0 = r - 112;
                s->v0 = from[*up++];
                s->h = 2;
            } else {
                r = *up;
                s->y0 = r - 112;
                s->v0 = from[*up];
                s->h = 1;
                t++;
                addPrim(ot, s);
                s++;
                s->y0 = *up - 111;
                s->v0 = from[*up++] + 1;
                s->h = 1;
            }
            addPrim(ot, s);
            s++;
        }
        down = from + 512 - n_down;
        for (y = n_down; y > 0; y--) {
            s->y0 = *down - 112;
            s->v0 = from[*down++];
            s->h = 2;
            addPrim(ot, s);
            s++;
        }
    }
    addPrim(ot, &work->buffer->tpage[gv_buffer]);
    if (t >= 17) {
        printf(wt_view_over);
    }
}
