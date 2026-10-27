// The binoculars (0x80064540-0x80065848): in the first-person view, the head's goggles model, a turn by the pad,
// a zoom up to what a line along the view meets, and the view's marks, frame, bars and text in channel 2.

#include "sdk.h"
#include "actor.h"
#include "control.h"
#include "object.h"
#include "dg.h"
#include "bound.h"
#include "chanl.h"
#include "camera.h"
#include "geom.h"
#include "line.h"
#include "gvd.h"
#include "gamed.h"
#include "gcl.h"
#include "mem.h"
#include "menuman.h"
#include "pad.h"
#include "sound.h"
#include "util.h"
#include "itemutil.h"
#include "sight.h"

typedef struct {
    actor head;
    control *ctrl;
    gm_object *body;
    gm_object obj;                      // the goggles on the head while the view is first-person
    short saved[2];                     // the body's part 6 (itemutil_part6_set)
    map_record *map;
    pad_state *pad;
    int open;                           // frames the side marks have been opening, to 6
    short delay;                        // frames before the view starts
    short f5E;                          // set to 2, not read here
    short zooming;
    short zoom_step;                    // the side marks' step, 0 to 14 round
    SVECTOR start;                      // the player's turn when it was made
    SVECTOR rot;                        // the view's turn
    LINE_F2 *marks[2];                  // 16 a buffer: 8 side marks, each of two lines
    LINE_F4 *frame[2];                  // a buffer: the central box, and a line closing it
    short sway[2];                      // the box's offset, -8 to 8, by the pad's last direction
    LINE_F3 *bars[2];                   // 16 a buffer
    LINE_F3 *zoombar[2];
    int sound_count;
    int flags;                          // 1 << buffer: the marks are open in it; 0x8000 the goggles are on
} scope_work;

short scope_on = 0;                     // 1 while there is a scope
SVECTOR scope_line[2] = {{0, 0, 0, 0}, {0, 0, 3200, 0}};

extern int GM_GameStatus;               // gamed.c's
extern gm_object *player_object;
extern short snake_pitch_max;                // the player's look limits (snake.c's)
extern short snake_pitch_min;
// chanl_channels[1].bits and .ot by labels of their own: as fields of one array, the compiler makes one address
// serve both, where the original reaches each by its own.
extern short D_800B4174;
extern unsigned long *D_800B416C[2];

void snake_invert_pad(unsigned short *p);

// addPrim, unless gamed_flags has 0x4000000.
void scope_add_prim(unsigned long *ot, void *p)
{
    if (!(gamed_flags & 0x4000000)) {
        addPrim(ot, p);
    }
}

// The distance along the view to what a line of 3200 meets, or 3200.
int scope_range(scope_work *work)
{
    MATRIX *m;
    MATRIX tmp;
    SVECTOR line[2];
    int hit;
    int len;

    if (GM_GameStatus < 0) {
        m = &chanl_channels[1].eye;
    } else {
        m = &tmp;
        tmp = player_object->objs->world;
        tmp.t[0] = camera_subject.v.eye.vx;
        tmp.t[1] = camera_subject.v.eye.vy;
        tmp.t[2] = camera_subject.v.eye.vz;
    }
    geom_set_matrix(m);
    geom_transform(scope_line, line, 2);
    hit = 0;
    if (line_test(work->map->hzd, &line[0], &line[1], 15, 129)) {
        line_hit_point(&line[1]);
        hit = 1;
    }
    len = 3200;
    if (hit) {
        vec_sub(&line[1], &line[0], &line[0]);
        len = vec_length(&line[0]);
    }
    return len;
}

// A side mark: lines at x and 320 - x, from y down to 240 - y (p[0] and p[4]).
void scope_place_mark(LINE_F2 *p, int x, int y)
{
    p[0].x0 = p[0].x1 = x;
    p[4].x0 = p[4].x1 = 320 - x;
    p[0].y0 = p[4].y0 = y;
    p[0].y1 = p[4].y1 = 240 - y;
}

// The four side marks for a step.
void scope_marks(LINE_F2 *p, int step)
{
    int x;
    int y;
    int i;

    x = step + 258;
    y = 66 - (step * 9) / 15;
    for (i = 0; i < 4; i++) {
        scope_place_mark(p, x, y);
        p++;
        x += 15;
        y -= 9;
    }
}

// The side marks coming in from the edges over 6 frames.
void scope_open(scope_work *work)
{
    int n;
    int d;
    int x;
    int i;
    unsigned long *ot;
    LINE_F2 *p;

    n = work->open;
    if (!actor_pause_mask) {
        work->open = n + 1;
    }
    if (n >= 6) {
        n = 6;
        work->flags |= 1 << gv_buffer;
    }
    d = n * 12;
    x = 320 - d;
    ot = chanl_channels[2].ot[gv_buffer];
    p = work->marks[gv_buffer];
    for (i = 0; i < 4; i++) {
        scope_place_mark(p, x, 66 - ((x - 258) * 9) / 15);
        scope_add_prim(ot, p);
        scope_add_prim(ot, p + 4);
        x += d / 4;
        p++;
    }
}

// The view's turn by the pad (faster the less it is zoomed), within the player's look limits and 512 of the
// player's turn (of where it started when there is no player); the box sways with it and comes back.
void scope_turn(scope_work *work, int buttons)
{
    SVECTOR base;
    short *sway;
    int zoom;
    int speed;
    int x;
    int y;
    int lo;
    int hi;
    zoom = camera_cam.screen_dist;
    sway = work->sway;
    if (gamed_player_control) {
        x = work->rot.vx;
        if (x < snake_pitch_min) {
            x = snake_pitch_min;
        } else if (x > snake_pitch_max) {
            x = snake_pitch_max;
        }
        work->rot.vx = x;
    }
    if (buttons & 0xF000) {
        x = work->rot.vx;
        y = work->rot.vy;
        base = work->start;
        if (gamed_player_control) {
            base.vx = gamed_player_control->turn.vx;
        }
        speed = zoom < 1024 ? 16 : zoom < 2048 ? 4 : 1;
        lo = base.vx - 512;
        hi = base.vx + 512;
        if (gamed_player_control) {
            if (lo < snake_pitch_min) {
                lo = snake_pitch_min;
            }
            if (hi > snake_pitch_max) {
                hi = snake_pitch_max;
            }
        }
        if (buttons & 0x5000) {
            if (buttons & 0x1000) {
                x -= speed;
                if (--sway[1] < -8) {
                    sway[1] = -8;
                }
            } else {
                x += speed;
                if (++sway[1] > 8) {
                    sway[1] = 8;
                }
            }
        }
        if (x < lo) {
            x = lo;
        }
        if (x > hi) {
            x = hi;
        }
        if (buttons & 0xA000) {
            if (buttons & 0x2000) {
                y -= speed;
                sway[0]++;
                y &= 0xFFF;
                if (sway[0] > 8) {
                    sway[0] = 8;
                }
            } else {
                y += speed;
                sway[0]--;
                y &= 0xFFF;
                if (sway[0] < -8) {
                    sway[0] = -8;
                }
            }
        }
        work->rot.vx = x;
        work->rot.vy = y;
    } else if (!actor_pause_mask) {
        if (sway[0]) {
            if (sway[0] > 0) {
                speed = -1;
            } else {
                speed = 1;
            }
            sway[0] += speed;
        }
        if (sway[1]) {
            if (sway[1] > 0) {
                speed = -1;
            } else {
                speed = 1;
            }
            sway[1] += speed;
        }
    }
    if (gamed_player_control) {
        gamed_player_control->rot = gamed_player_control->turn = work->rot;
    }
}

// The zoom: 0x20 in, up to what the view meets (320 to 3200), 0x40 out, a 32nd a frame, with the side marks
// stepping and a sound every 4 frames; then the zoom bar and the marks drawn.
void scope_zoom(scope_work *work, unsigned long *ot, int buttons)
{
    LINE_F2 *marks;
    LINE_F3 *bar;
    int zoom;
    int max;
    int r;
    int step;
    int i;
    int v;

    zoom = camera_cam.screen_dist;
    marks = work->marks[gv_buffer];
    bar = work->zoombar[gv_buffer];
    max = 3200;
    if (buttons & 0xF060) {
        r = scope_range(work);
        if (r < 3200) {
            max = r;
        }
        if (r < 320) {
            max = 320;
        }
        if (max < zoom) {
            zoom = max;
        }
    }
    step = work->zoom_step;
    if (((buttons & 0x20) && zoom != max) || ((buttons & 0x40) && zoom != 320)) {
        if ((buttons & 0x20) && zoom != max) {
            zoom += zoom / 32;
            if (zoom >= max) {
                zoom = max;
            } else {
                step++;
            }
            if (step == 15) {
                step = 0;
            }
        } else {
            zoom -= zoom / 32;
            if (zoom < 321) {
                zoom = 320;
            } else {
                step--;
            }
            if (step == -1) {
                step = 14;
            }
        }
        scope_marks(marks, step);
        work->zoom_step = step;
        work->zooming = 1;
        if (!actor_pause_mask) {
            if (!(work->sound_count & 3)) {
                sound_play_with(0, 63, 36);
            }
            work->sound_count++;
        }
    } else {
        scope_marks(marks, step);
        work->zooming = 0;
        work->sound_count = 0;
    }
    if (zoom < 320) {
        zoom = 320;
    }
    v = (zoom - 320) / 16 + 48;
    bar->x1 = bar->x2 = v;
    scope_add_prim(ot, bar);
    for (i = 0; i < 8; i++) {
        scope_add_prim(ot, marks);
        marks++;
    }
    camera_cam.screen_dist = zoom;
}

// The central box, moved by the sway.
void scope_frame(scope_work *work, unsigned long *ot)
{
    LINE_F4 *p;
    short x;
    short y;
    short x0;
    short x1;
    short y0;
    short y1;

    x = work->sway[0];
    y = work->sway[1];
    p = work->frame[gv_buffer];
    x0 = x + 130;
    x1 = x + 189;
    y0 = y + 102;
    y1 = y + 137;
    p[0].x0 = p[0].x3 = p[1].x0 = p[1].x1 = x0;
    p[0].x1 = p[0].x2 = x1;
    p[0].y0 = p[0].y1 = p[1].y0 = y0;
    p[0].y2 = p[0].y3 = p[1].y1 = y1;
    scope_add_prim(ot, &p[0]);
    scope_add_prim(ot, &p[1]);
}

// 16 bars, one for each 16th of channel 1's ordering table as last drawn: half its packets with a length (296 at
// most), up from line 178.
void scope_bars(scope_work *work, unsigned long *ot)
{
    LINE_F3 *p;
    unsigned long *ot1;
    unsigned long *q;
    unsigned long *start;
    int shift;
    int i;
    int n;
    int y;

    shift = D_800B4174 - 4;
    p = work->bars[gv_buffer];
    ot1 = D_800B416C[1 - gv_buffer];
    for (i = 0; i < 16; i++) {
        q = &ot1[(i + 1) << shift];
        n = 0;
        start = &ot1[i << shift];
        while (start < q || q < ot1) {
            if (((P_TAG *)q)->len) {
                n++;
            }
            if (n == 296) {
                break;
            }
            q = (unsigned long *)((*q & 0xFFFFFF) | 0x80000000);
        }
        n /= 2;
        y = 178 - n;
        p->y0 = p->y1 = y;
        scope_add_prim(ot, p);
        p++;
    }
}

// The zoom and the view's pitch as text.
void scope_text(scope_work *work)
{
    if (!(gamed_flags & 0x4000000)) {
        menu_text_at(20, 34, 0);
        menu_text_color(127, 166, 97);
        menu_printf("- ZOOM LEVEL - - %d -", (short)(camera_cam.screen_dist / 320) * 100);
        menu_text_color(101, 133, 77);
        menu_text_at(32, 101, 1);
        menu_printf("%d", -work->rot.vx);
        menu_text_reset();
    }
}

void scope_act(scope_work *work)
{
    gm_object *body;
    unsigned short buttons;
    unsigned long *ot;

    if (!(work->flags & 0x8000)) {
        body = work->body;
        if (body->objs->n_parts >= 7 && (body->objs->flags & 0x80)) {
            object_init(&work->obj, name_code("goggles"), 109, 0);
            if (work->obj.objs) {
                GM_ConfigObjectRoot(&work->obj, body, 6);
                GM_ConfigObjectLight(&work->obj, body->light);
                itemutil_part6_set(body, &work->saved[0], &work->saved[1]);
                work->flags |= 0x8000;
            }
        }
    }
    if (work->flags & 0x8000) {
        GM_CurrentMap = work->ctrl->map->bits;
        work->obj.objs->groups = dg_shown_groups;
        if (gamed_flags & 0x4000000) {
            if (!(work->body->objs->flags & 0x80)) {
                work->obj.objs->flags &= ~0x80;
            }
            camera_cam.screen_dist = 320;
            return;
        }
        work->obj.objs->flags |= 0x80;
    }
    if (work->delay > 0) {
        if (!actor_pause_mask) {
            work->delay--;
        }
        return;
    }
    if (sight_view != 20936) {
        sight_new(20936, 20936, &D_800B7534.item, 1, 0);
        sound_play_with(0, 63, 21);
    }
    if ((work->flags & 3) != 3) {
        scope_open(work);
        return;
    }
    if (gamed_flags & 0x8000000) {
        work->pad = &pads[3];
    } else {
        work->pad = &pads[2];
    }
    buttons = work->pad->status;
    snake_invert_pad(&buttons);
    if (actor_pause_mask || (gamed_flags & 0x20000000) || GM_GameStatus < 0) {
        buttons = 0;
    }
    ot = chanl_channels[2].ot[gv_buffer];
    scope_turn(work, buttons);
    scope_zoom(work, ot, buttons);
    scope_frame(work, ot);
    scope_bars(work, ot);
    scope_text(work);
}

void scope_die(scope_work *work)
{
    if (work->marks[0]) {
        mem_void_area2((char *)work->marks[0]);
    }
    if (work->frame[0]) {
        mem_void_area2((char *)work->frame[0]);
    }
    if (work->bars[0]) {
        mem_void_area2((char *)work->bars[0]);
    }
    if (work->zoombar[0]) {
        mem_void_area2((char *)work->zoombar[0]);
    }
    camera_cam.screen_dist = 320;
    if (work->flags & 0x8000) {
        itemutil_part6_restore(work->body, &work->saved[0], &work->saved[1]);
        GM_FreeObject(&work->obj);
    }
    scope_on = 0;
}

void scope_init_marks(LINE_F2 *p)
{
    int i;

    for (i = 0; i < 16; i++) {
        *(unsigned long *)&p->r0 = 0x41412E;
        setlen(p, 3);
        setcode(p, 0x42);
        p++;
    }
}

void scope_init_frame(LINE_F4 *p)
{
    int i;

    for (i = 0; i < 2; i++) {
        *(unsigned long *)&p->r0 = 0x68B187;
        setlen(p, 6);
        setcode(p, 0x4C);
        p->pad = 0x55555555;
        p++;
        *(unsigned long *)&p->r0 = 0x68B187;
        setlen(p, 3);
        setcode(p, 0x40);
        p++;
    }
}

void scope_init_bars(scope_work *work)
{
    LINE_F3 *p;
    int i;
    int j;

    p = work->bars[0];
    for (j = 0; j < 2; j++) {
        for (i = 0; i < 16; i++) {
            *(unsigned long *)&p->r0 = 0x287147;
            setlen(p, 5);
            setcode(p, 0x48);
            p->pad = 0x55555555;
            setSemiTrans(p, 1);
            p->x0 = 68 + i * 12;
            p->x1 = p->x2 = 76 + i * 12;
            p->y2 = 178;
            p++;
        }
    }
}

void scope_init_zoombar(LINE_F3 *p)
{
    int i;

    for (i = 0; i < 2; i++) {
        *(unsigned long *)&p->r0 = 0x287147;
        setlen(p, 5);
        setcode(p, 0x48);
        p->pad = 0x55555555;
        p->x0 = p->x1 = p->x2 = 48;
        p->y0 = p->y1 = 46;
        p->y2 = 52;
        p++;
    }
}

int scope_init(scope_work *work, control *ctrl, gm_object *body)
{
    if (!(work->marks[0] = mem_alloc_area2(256))) {
        return -1;
    }
    work->marks[1] = work->marks[0] + 8;
    if (!(work->frame[0] = mem_alloc_area2(112))) {
        return -1;
    }
    work->frame[1] = work->frame[0] + 2;
    if (!(work->bars[0] = mem_alloc_area2(768))) {
        return -1;
    }
    work->bars[1] = work->bars[0] + 16;
    if (!(work->zoombar[0] = mem_alloc_area2(48))) {
        return -1;
    }
    work->zoombar[1] = work->zoombar[0] + 1;
    scope_init_marks(work->marks[0]);
    scope_init_frame(work->frame[0]);
    scope_init_bars(work);
    scope_init_zoombar(work->zoombar[0]);
    work->pad = &pads[2];
    work->delay = 16;
    work->open = 0;
    work->f5E = 2;
    work->zooming = 0;
    work->zoom_step = 0;
    work->rot.vy = work->start.vy = ctrl->turn.vy;
    work->rot.vx = work->start.vx = ctrl->turn.vx;
    work->start.vz = 0;
    work->rot.vz = 0;
    work->sway[0] = work->sway[1] = 0;
    work->map = ctrl->map;
    work->flags = 0;
    work->ctrl = ctrl;
    work->body = body;
    return 0;
}

// Level 7; only one at a time. Item 1 of the items' table.
void *scope_new(control *ctrl, gm_object *body)
{
    scope_work *work;

    if (scope_on) {
        return 0;
    }
    work = actor_new(7, sizeof(scope_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)scope_act, (actor_routine)scope_die, "scope.c");
        if (scope_init(work, ctrl, body) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        scope_on = 1;
    }
    return work;
}
