// The missile sights' target boxes (0x800725C4-0x800736C8): every target on screen that can be locked gets a box, the
// one nearest the middle is locked (sgtrect3_target), brackets close in on it and it beeps.

#include "sdk.h"
#include "actor.h"
#include "chanl.h"
#include "display.h"
#include "gvd.h"
#include "gamed.h"
#include "sound.h"
#include "util.h"
#include "target.h"
#include "rmissile.h"
#include "amissile.h"
#include "sgtrect3.h"

typedef struct {
    actor head;
    short *watch;                       // it ends when *watch is no longer value
    short value;
    int colors[2];                      // 0 every target's, 1 the lock's (its brackets fade from it)
    target *lock;                       // the locked target, or 0
    int held;                           // frames the lock has been held
    int lost;                           // frames since it was lost; at 24 it is let go
    LINE_F3 boxes[2][32][2];            // per buffer, per target
    LINE_F2 ticks[2][32][4];
    LINE_F4 brackets[2][12][2];
    int f8572[12];                      // cleared when made; nothing reads it
    int count;                          // targets found this frame
    int timer;                          // frames, for the beep
    int show;                           // the lock drawn, and its beep every frame
    DR_TPAGE tpages[2][32];
    DR_TPAGE bracket_tpage[2];
} sgtrect3_work;

extern int map_shown;
extern SVECTOR gamed_player_pos;

char sgtrect3_active = 0;               // 1 while one exists
short sgtrect3_unused = 0;              // never read

void sgtrect3_add_prim(unsigned long *ot, void *p)
{
    if (!(gamed_flags & 0x4000000)) {
        addPrim(ot, p);
    }
}

// Channel 1's view (the first-person one) for RotTransPers.
void sgtrect3_set_view(void)
{
    dg_chanl *ch;

    ch = &chanl_channels[1];
    display_set_screen(&ch->area, ch->screen_dist);
    SetRotMatrix(&ch->view);
    SetTransMatrix(&ch->view);
}

// The box's half size: how far above xy on screen a point 3/5 of the target's half height (at least 500) over its
// centre comes out; 0 unless that is 0 to 224.
unsigned short sgtrect3_box_size(target *t, DVECTOR *xy)
{
    DVECTOR top;
    SVECTOR v;
    long p, flag;
    int up, d;

    up = t->size.vy * 3 / 5;
    if (up < 500) {
        up = 500;
    }
    v = t->center;
    v.vy += up;
    RotTransPers(&v, (long *)&top, &p, &flag);
    d = xy->vy - top.vy;
    if (d < 0) {
        d = 0;
    }
    if (d >= 225) {
        d = 0;
    }
    return (unsigned short)d;
}

// Side 2, in a shown map, nothing reached it this frame (damaged), and no class bit 0x20 or 0x200.
int sgtrect3_can_lock(target *t)
{
    int class;

    class = t->class;
    if (!(class & ~1) || !(t->map & map_shown) || t->side != 2 || t->damaged != 0 || (class & 0x220)) {
        return 0;
    }
    return 1;
}

// Up to 31 targets that can be locked, in front and boxed on screen: their screen places, box sizes and targets into
// the three arrays. The lock goes to the nearest one whose box holds the middle of the screen, from the guided
// missile (else the player), if more than 2400 away; it is kept 24 frames after that stops, and while a Stinger
// missile flies, as long as it can be locked.
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
void sgtrect3_find(sgtrect3_work *work, DVECTOR *xys, target **ts, unsigned short *sizes)
{
    SVECTOR from;
    SVECTOR d;
    DVECTOR xy;
    long p, flag;
    int n, count, best_d, len, x, y, h;
    DVECTOR *pxy;
    target **pt;
    target *best;
    unsigned short *ph;
    target *t, *table;
    SVECTOR *pos;

    table = 0;
    target_get_table(&n, &table);
    if (n == 1) {
        return;
    }
    count = 0;
    if (rmissile.guided) {
        from = rmissile.pos;
    } else {
        from = gamed_player_pos;
    }
    best_d = -1;
    best = 0;
    pxy = xys;
    pt = ts;
    ph = sizes;
    while (--n >= 0) {
        t = table;
        table++;
        if (!sgtrect3_can_lock(t)) {
            continue;
        }
        pos = &t->center;
        if (RotTransPers(pos, (long *)&xy, &p, &flag) <= 0) {
            continue;
        }
        x = xy.vx;
        y = xy.vy;
        h = sgtrect3_box_size(t, &xy);
        if (h == 0) {
            continue;
        }
        if (x + h < -160 || x - h > 160 || y + h < -112 || y - h > 112) {
            continue;
        }
        if (x < h && -h < x && y < h && -h < y) {
            d.vx = x;
            d.vy = y;
            d.vz = 0;
            if (best_d < 0) {
                best_d = 60000;
            }
            vec_sub(pos, &from, &d);
            len = vec_length(&d);
            if (len < best_d && len > 2400) {
                best_d = len;
                best = t;
            }
        }
        count++;
        *pxy++ = xy;
        *ph++ = h;
        *pt++ = t;
        if (count == 31) {
            break;
        }
    }
    if (!amissile_flying) {
        if (!best) {
            if (work->lock) {
                work->held++;
                if (++work->lost >= 24) {
                    work->held = 0;
                    work->lost = 0;
                    work->lock = 0;
                }
            }
        } else {
            work->lost = 0;
            if (work->lock == best) {
                work->held++;
            } else {
                work->held = 0;
            }
            work->lock = best;
        }
    } else if (work->lock) {
        if (!sgtrect3_can_lock(work->lock)) {
            work->held = 0;
            work->lost = 0;
            work->lock = 0;
        } else {
            work->lost = 24;
            work->held++;
        }
    }
    work->count = count;
}

// Step i of 12 from the screen's edges (0, 29)-(319, 210) to the box; each faded by how long ago it was reached, the
// 12th left as made.
void sgtrect3_draw_brackets(sgtrect3_work *work, unsigned long *ot, LINE_F3 *box)
{
    LINE_F4 *l0;
    LINE_F4 *l1;
    int n, i, x0, y0, x1, y1, q;
    unsigned int k;

    n = work->held;
    if (n > 12) {
        n = 12;
    }
    l0 = work->brackets[gv_buffer][0];
    l1 = l0 + 1;
    for (i = 0; i < n; i++) {
        x0 = box->x0 * i / 12;
        y0 = (box->y0 - 29) * i / 12 + 29;
        x1 = (box->x1 - 319) * i / 12 + 319;
        y1 = (box->y2 - 210) * i / 12 + 210;
        q = (x1 - x0) / 6;
        l0->x0 = l0->x3 = x0 + q;
        l1->x0 = l1->x3 = x1 - q;
        l0->x1 = l0->x2 = x0;
        l1->x1 = l1->x2 = x1;
        l0->y0 = l0->y1 = l1->y0 = l1->y1 = y0;
        l0->y2 = l0->y3 = l1->y2 = l1->y3 = y1;
        if (i != 11) {
            k = 16 - (work->held - i);
            if ((int)k < 0) {
                k = 0;
            }
            l0->r0 = ((unsigned char *)&work->colors[1])[0] * k >> 4;
            l0->g0 = ((unsigned char *)&work->colors[1])[1] * k >> 4;
            l0->b0 = ((unsigned char *)&work->colors[1])[2] * k >> 4;
            l1->r0 = l0->r0;
            l1->g0 = l0->g0;
            l1->b0 = l0->b0;
        }
        sgtrect3_add_prim(ot, l0);
        sgtrect3_add_prim(ot, l1);
        l0 += 2;
        l1 += 2;
    }
    sgtrect3_add_prim(ot, &work->bracket_tpage[gv_buffer]);
}

// A box of half size w round xy, half see-through, and a tick out from the middle of each side, from w to 5/4 of w.
void sgtrect3_draw_box(unsigned long *ot, LINE_F3 *box, LINE_F2 *ticks, DVECTOR *xy, unsigned short w, int color)
{
    LINE_F2 *t1;
    int q;

    setlen(&box[0], 5);
    setlen(&box[1], 5);
    box[0].pad = 0x55555555;
    box[1].pad = 0x55555555;
    *(int *)&box[0].r0 = color;
    *(int *)&box[1].r0 = color;
    setcode(&box[0], 0x48);
    setcode(&box[1], 0x48);
    setSemiTrans(&box[0], 1);
    setSemiTrans(&box[1], 1);
    box[0].x0 = box[1].x0 = box[1].x1 = xy->vx - w;
    box[0].y0 = box[1].y0 = box[0].y1 = xy->vy - w;
    box[0].x2 = box[1].x2 = box[0].x1 = xy->vx + w;
    box[0].y2 = box[1].y2 = box[1].y1 = xy->vy + w;
    sgtrect3_add_prim(ot, &box[0]);
    sgtrect3_add_prim(ot, &box[1]);
    t1 = ticks + 1;
    *(int *)&ticks->r0 = color;
    *(int *)&t1->r0 = color;
    setlen(ticks, 3);
    setcode(ticks, 0x40);
    setlen(t1, 3);
    setcode(t1, 0x40);
    setSemiTrans(ticks, 1);
    setSemiTrans(t1, 1);
    ticks->x0 = ticks->x1 = t1->x0 = t1->x1 = xy->vx;
    q = w / 4 * 5;
    ticks->y0 = xy->vy - q;
    ticks->y1 = xy->vy - w;
    t1->y0 = xy->vy + q;
    t1->y1 = xy->vy + w;
    sgtrect3_add_prim(ot, ticks);
    sgtrect3_add_prim(ot, t1);
    ticks += 2;
    t1 += 2;
    *(int *)&ticks->r0 = color;
    *(int *)&t1->r0 = color;
    setlen(ticks, 3);
    setcode(ticks, 0x40);
    setlen(t1, 3);
    setcode(t1, 0x40);
    setSemiTrans(ticks, 1);
    setSemiTrans(t1, 1);
    ticks->y0 = ticks->y1 = t1->y0 = t1->y1 = xy->vy;
    ticks->x0 = xy->vx - q;
    ticks->x1 = xy->vx - w;
    t1->x0 = xy->vx + q;
    t1->x1 = xy->vx + w;
    sgtrect3_add_prim(ot, ticks);
    sgtrect3_add_prim(ot, t1);
}

// The lock in colour 1, with its brackets, when show is set, and then only while it is on screen.
void sgtrect3_draw(sgtrect3_work *work, DVECTOR *xys, target **ts, unsigned short *sizes)
{
    LINE_F3 *box;
    LINE_F2 *ticks;
    DR_TPAGE *tpage;
    unsigned long *ot;
    target *lock;
    int *colors;
    target *t;
    DVECTOR xy;
    int n, show, color;
    unsigned short h;

    n = work->count;
    colors = work->colors;
    show = work->show;
    box = work->boxes[gv_buffer][0];
    ticks = work->ticks[gv_buffer][0];
    tpage = work->tpages[gv_buffer];
    ot = chanl_channels[2].ot[gv_buffer];
    lock = work->lock;
    while (--n >= 0) {
        h = *sizes;
        t = *ts;
        if (t != lock || !show) {
            color = colors[0];
        } else {
            if ((unsigned short)(xys->vx + 160) > 320 || (unsigned short)(xys->vy + 112) > 224) {
                goto next;
            }
            color = colors[1];
        }
        xy = *xys;
        xy.vx += 160;
        xy.vy += 112;
        sgtrect3_draw_box(ot, box, ticks, &xy, h, color);
        sgtrect3_add_prim(ot, tpage);
        if (t == lock && show) {
            sgtrect3_draw_brackets(work, ot, box);
        }
        box += 2;
        ticks += 4;
        tpage++;
next:
        xys++;
        ts++;
        sizes++;
    }
}

// Sound 79 for a lock: every frame with show set, else every (distance * 3 / 2000) frames.
void sgtrect3_sound(sgtrect3_work *work)
{
    SVECTOR d;
    SVECTOR from;
    int period;

    if (actor_pause_mask) {
        return;
    }
    if (!work->show) {
        work->timer++;
        if (!work->lock) {
            return;
        }
        if (rmissile.guided) {
            from = rmissile.pos;
        } else {
            from = gamed_player_pos;
        }
        vec_sub(&work->lock->center, &from, &d);
        period = vec_length(&d) * 3 / 2000;
        if (period == 0) {
            period = 1;
        }
        if (work->timer % period) {
            return;
        }
    } else if (!work->lock) {
        return;
    }
    sound_play_with(0, 63, 79);
}

void sgtrect3_act(sgtrect3_work *work)
{
    DVECTOR xys[32];
    target *ts[32];
    unsigned short sizes[32];

    if (work->value != *work->watch) {
        GV_DestroyActor(&work->head);
        return;
    }
    sgtrect3_target = 0;
    sgtrect3_set_view();
    sgtrect3_find(work, xys, ts, sizes);
    sgtrect3_draw(work, xys, ts, sizes);
    sgtrect3_sound(work);
    sgtrect3_target = work->lock;
}

void sgtrect3_die(sgtrect3_work *work)
{
    sgtrect3_active = 0;
}

void sgtrect3_init_brackets(sgtrect3_work *work, int color)
{
    LINE_F4 *l;
    int b, i;

    for (b = 0; b < 2; b++) {
        l = work->brackets[b][0];
        for (i = 0; i < 24; i++) {
            *(int *)&l->r0 = color;
            setLineF4(l);
            setSemiTrans(l, 1);
            l++;
        }
    }
    for (b = 11; b >= 0; b--) {
        work->f8572[b] = 0;
    }
}

int sgtrect3_init(sgtrect3_work *work, int *colors)
{
    DR_TPAGE *tp;
    DR_TPAGE *p;
    int b, i;

    tp = work->bracket_tpage;
    for (b = 0; b < 2; b++, tp++) {
        p = work->tpages[b];
        for (i = 0; i < 32; i++) {
            SetDrawTPage(p, 0, 1, 0);
            p++;
        }
        SetDrawTPage(tp, 0, 1, 32);
    }
    sgtrect3_init_brackets(work, colors[1]);
    return 0;
}

// Level 7; 0 while one exists. The lock kept from the last one while a Stinger missile flies.
void *sgtrect3_new(short *watch, short value, int *colors, int show)
{
    sgtrect3_work *work;

    if (sgtrect3_active) {
        return 0;
    }
    work = actor_new(7, sizeof(sgtrect3_work));
    if (!work) {
        return 0;
    }
    actor_set_routines(&work->head, (actor_routine)sgtrect3_act, (actor_routine)sgtrect3_die, "sgtrect3.c");
    if (sgtrect3_init(work, colors) < 0) {
        GV_DestroyActor(&work->head);
        return 0;
    }
    sgtrect3_active = 1;
    work->colors[0] = colors[0];
    work->colors[1] = colors[1];
    work->watch = watch;
    work->value = value;
    if (!amissile_flying) {
        sgtrect3_target = 0;
    }
    work->held = 0;
    work->lost = 0;
    work->show = show;
    work->timer = 0;
    work->lock = sgtrect3_target;
    return work;
}
