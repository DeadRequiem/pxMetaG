// Infrared sensor: a beam between the 'p' points, swept along 'm' over 's' frames and blinking with 'b'; crossing it
// calls three stage units (likely the alarm's) and runs 'e'. Seen with the thermal goggles, or near with cigarettes.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "chanl.h"
#include "prim.h"
#include "text.h"
#include "control.h"
#include "object.h"
#include "target.h"
#include "geom.h"
#include "gcl.h"
#include "util.h"
#include "stageutil.h"
#include "command.h"

typedef struct {
    actor head;
    int map;
    int name;
    dg_prim *prim;
    dg_texture *tex;
    SVECTOR verts[16];                  // each segment's two ends; 'p' at first
    SVECTOR start;
    SVECTOR end;
    SVECTOR dir;
    SVECTOR step;                       // an eighth of dir
    SVECTOR sweep;                      // 'm'
    int length;                         // not read
    int seg;                            // step's length
    int frame;
    int period;                         // 's' (60)
    int t;
    int back;                           // 1 while sweeping back
    int active;
    int blink;                          // 'b': 1 on, 2 off; 0 never
    int count;
    int on_time;
    int off_time;
    int lit;                            // set by message 1, cleared by message 2
    int glow;                           // 0 to 128, following lit
    int proc;                           // 'e'
    int runs;                           // 1
    int runs_left;                      // runs of proc left until the beam is clear again
} ir_cens_work;

extern int GM_GameStatus;
extern int gamed_alert_phase;
extern SVECTOR gamed_player_pos;
extern gm_object *player_object;
// In each stage's data:
extern unsigned short ir_cens_messages[3];      // "kill", then two (words not found)
extern SVECTOR ir_cens_head;            // 0, 512, 1024: from the player's part 6
extern unsigned char ir_cens_texture[]; // "lsight"
extern char ir_cens_file[];             // "ir_cens.c"

void ir_cens_lay(ir_cens_work *work, SVECTOR *from, int len);

// The eight packets of one buffer: each an eighth of the texture's width, row 'row' of 64 of its height.
void ir_cens_set_packs(POLY_GT4 *packs, dg_texture *tex, int row)
{
    int i;
    int w;
    int h;
    int u;
    int v;

    for (i = 0; i < 8; i++) {
        setlen(packs, 12);
        setcode(packs, 62);
        w = tex->w + 1;
        u = tex->u;
        packs->u0 = packs->u2 = u + w * i / 8;
        packs->u1 = packs->u3 = u + w * (i + 1) / 8 - 1;
        h = tex->h + 1;
        v = tex->v;
        packs->v0 = packs->v1 = v + h * row / 64;
        packs->v2 = packs->v3 = v + h * (row + 1) / 64 - 1;
        packs->tpage = tex->tpage;
        packs->clut = tex->clut;
        packs++;
    }
}

// All eight packets' corners to row 'row' of 64 of the texture.
void ir_cens_set_rows(POLY_GT4 *packs, dg_texture *tex, int row)
{
    int v;
    int i;

    v = tex->v + tex->h * row / 64;
    for (i = 0; i < 8; i++) {
        packs->v0 = packs->v1 = packs->v2 = packs->v3 = v;
        packs++;
    }
}

// Every corner of both buffers grey 'shade'.
void ir_cens_shade_all(ir_cens_work *work, int shade)
{
    POLY_GT4 *p0;
    POLY_GT4 *p1;
    unsigned long rgb;
    int i;

    p1 = (POLY_GT4 *)work->prim->packs[1];
    p0 = (POLY_GT4 *)work->prim->packs[0];
    rgb = (*(unsigned long *)&p0->r0 & 0xFF000000) | (shade << 16) | (shade << 8) | shade;
    for (i = 8; i > 0; i--) {
        *(unsigned long *)&p0->r0 = rgb;
        *(unsigned long *)&p0->r1 = rgb;
        *(unsigned long *)&p0->r2 = rgb;
        *(unsigned long *)&p0->r3 = rgb;
        p0++;
        *(unsigned long *)&p1->r0 = rgb;
        *(unsigned long *)&p1->r1 = rgb;
        *(unsigned long *)&p1->r2 = rgb;
        *(unsigned long *)&p1->r3 = rgb;
        p1++;
    }
}

// Each segment end red by its distance from eye: 128 near, less 1 for each 16, 0 from 2048 (in the scratchpad).
void ir_cens_shade_near(ir_cens_work *work, SVECTOR *eye)
{
    VECTOR *d;
    VECTOR *e;
    SVECTOR *v;
    POLY_GT4 *p0;
    POLY_GT4 *p1;
    unsigned long rgb;
    int x, y, z;
    int len;
    int i;

    x = eye->vx;
    y = eye->vy;
    z = eye->vz;
    d = (VECTOR *)getScratchAddr(0);
    d->vx = x - work->verts[0].vx;
    d->vy = y - work->verts[0].vy;
    d->vz = z - work->verts[0].vz;
    d++;
    v = &work->verts[1];
    for (i = 8; i > 0; i--) {
        d->vx = x - v->vx;
        d->vy = y - v->vy;
        d->vz = z - v->vz;
        d++;
        v += 2;
    }
    d = (VECTOR *)getScratchAddr(0);
    for (i = 9; i > 0; i--) {
        Square0(d, d);
        len = SquareRoot0(d->vx + d->vy + d->vz);
        if (len > 2048) {
            len = 2048;
        }
        len = 128 - len / 16;
        d->pad = len;
        d++;
    }
    e = (VECTOR *)getScratchAddr(0);
    p0 = (POLY_GT4 *)work->prim->packs[0];
    p1 = (POLY_GT4 *)work->prim->packs[1];
    for (i = 8; i > 0; i--) {
        rgb = (*(unsigned long *)&p0->r0 & 0xFF000000) | e[0].pad;
        *(unsigned long *)&p0->r0 = rgb;
        *(unsigned long *)&p0->r2 = rgb;
        *(unsigned long *)&p1->r0 = rgb;
        *(unsigned long *)&p1->r2 = rgb;
        rgb = (*(unsigned long *)&p0->r0 & 0xFF000000) | e[1].pad;
        *(unsigned long *)&p0->r1 = rgb;
        *(unsigned long *)&p0->r3 = rgb;
        *(unsigned long *)&p1->r1 = rgb;
        *(unsigned long *)&p1->r3 = rgb;
        e++;
        p0++;
        p1++;
    }
}

// A corner's three colours each raised by add, to no more than 128, in both buffers' copies.
void ir_cens_add_colour(unsigned long *rgb0, unsigned long *rgb1, int add)
{
    unsigned long c;
    int r, g, b;

    c = *rgb0;
    r = c & 0xFF;
    g = (c >> 8) & 0xFF;
    b = (c >> 16) & 0xFF;
    r += add;
    r = (r > 128) ? 128 : r;
    g += add;
    g = (g > 128) ? 128 : g;
    b += add;
    b = (b > 128) ? 128 : b;
    c = (c & 0xFF000000) | r | (g << 8) | (b << 16);
    *rgb1 = c;
    *rgb0 = c;
}

void ir_cens_brighten(ir_cens_work *work, int add)
{
    POLY_GT4 *p0;
    POLY_GT4 *p1;
    int i;

    p0 = (POLY_GT4 *)work->prim->packs[0];
    p1 = (POLY_GT4 *)work->prim->packs[1];
    for (i = 8; i > 0; i--) {
        ir_cens_add_colour((unsigned long *)&p0->r0, (unsigned long *)&p1->r0, add);
        ir_cens_add_colour((unsigned long *)&p0->r1, (unsigned long *)&p1->r1, add);
        ir_cens_add_colour((unsigned long *)&p0->r2, (unsigned long *)&p1->r2, add);
        ir_cens_add_colour((unsigned long *)&p0->r3, (unsigned long *)&p1->r3, add);
        p0++;
        p1++;
    }
}

// The segments from 'from' a step at a time, until len runs out; the rest of the ends at that point.
void ir_cens_lay(ir_cens_work *work, SVECTOR *from, int len)
{
    SVECTOR *v;
    SVECTOR *s;
    int rest;
    int i;

    v = work->verts;
    s = (SVECTOR *)getScratchAddr(0);
    s[0] = work->step;
    s[1] = *from;
    for (i = 8; i > 0; i--) {
        *v++ = s[1];
        len -= work->seg;
        if (len > 0) {
            s[1].vx += s[0].vx;
            s[1].vy += s[0].vy;
            s[1].vz += s[0].vz;
            *v++ = s[1];
        } else {
            rest = len + work->seg;
            s[1].vx += s[0].vx * rest / work->seg;
            s[1].vy += s[0].vy * rest / work->seg;
            s[1].vz += s[0].vz * rest / work->seg;
            *v++ = s[1];
            while (--i) {
                *v++ = s[1];
                *v++ = s[1];
            }
            return;
        }
    }
}

void ir_cens_act(ir_cens_work *work)
{
    SVECTOR hit;
    SVECTOR a;
    SVECTOR b;
    SVECTOR off;
    SVECTOR eye;
    SVECTOR head;
    int t;
    int len;
    SVECTOR *m;

    GM_CurrentMap = work->map;
    switch (message_which(work->name, 3, ir_cens_messages)) {
    case 0:
        GV_DestroyActor(&work->head);
        return;
    case 1:
        work->lit = 1;
        break;
    case 2:
        work->lit = 0;
        break;
    }
    work->frame = (work->frame + 1) & 0x7F;
    if (++work->t == work->period) {
        work->t = 0;
        work->back ^= 1;
    }
    switch (work->blink) {
    case 1:
        if (++work->count >= work->on_time) {
            work->count = 0;
            work->blink = 2;
        } else {
            work->active = 1;
        }
        break;
    case 2:
        if (++work->count >= work->off_time) {
            work->count = 0;
            work->blink = 1;
        } else {
            work->active = 0;
        }
        break;
    case 0:
        break;
    }
    m = &work->sweep;
    if (work->back == 0) {
        t = work->t;
    } else {
        t = work->period - work->t;
    }
    off.vx = m->vx * t / work->period;
    off.vy = m->vy * t / work->period;
    off.vz = m->vz * t / work->period;
    vec_add(&work->start, &off, &a);
    vec_add(&work->end, &off, &b);
    // item 10, the stealth camouflage, passes unseen
    if (work->active && var_link[15] != 10) {
        if (target_line_nearest(&a, &b, work->map, &hit, 2)) {
            command_set_level_floor(255);
            command_target_player();
            if (gamed_alert_phase != 3) {
                command_alarm(&gamed_player_pos, 128);
            }
            vec_sub(&hit, &a, &hit);
            len = vec_length(&hit);
            if (work->runs_left > 0) {
                if (work->proc) {
                    GCL_ExecProc(work->proc, 0);
                }
                work->runs_left--;
            }
        } else {
            len = vec_length(&b);           // b's distance from the origin (open-items.md)
            work->runs_left = work->runs;
        }
    } else {
        len = vec_length(&b);           // b's distance from the origin (open-items.md)
        work->runs_left = work->runs;
    }
    ir_cens_lay(work, &a, len);
    // item 0, the cigarettes: seen near the player's head
    if (var_link[15] == 0 && work->active) {
        head = ir_cens_head;
        geom_set_matrix(&player_object->objs->parts[6].world);
        geom_transform(&head, &eye, 1);
        ir_cens_shade_near(work, &eye);
    } else if ((GM_GameStatus & 8) && work->active) {
        ir_cens_shade_all(work, 128);
    } else {
        ir_cens_shade_all(work, 0);
    }
    if (work->lit) {
        work->glow += 2;
        if (work->glow > 128) {
            work->glow = 128;
        }
    } else {
        work->glow -= 2;
        if (work->glow < 0) {
            work->glow = 0;
        }
    }
    if (work->glow) {
        ir_cens_brighten(work, work->glow);
    }
    ir_cens_set_rows((POLY_GT4 *)work->prim->packs[0], work->tex, work->frame / 2);
    ir_cens_set_rows((POLY_GT4 *)work->prim->packs[1], work->tex, work->frame / 2);
}

void ir_cens_die(ir_cens_work *work)
{
    dg_prim *prim;

    prim = work->prim;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
}

static __inline__ dg_prim *ir_cens_get_prim(int flags, int n, int chanl, SVECTOR *v, void *extra)
{
    dg_prim *prim;

    prim = prim_make(flags, n, chanl, v, extra);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    return prim;
}

int ir_cens_init(ir_cens_work *work, int name, int where)
{
    unsigned char *opt;
    SVECTOR *v;
    dg_prim *prim;
    dg_texture *tex;
    int i;

    GM_CurrentMap = where;
    opt = GCL_GetOption('p');
    if (opt) {
        v = work->verts;
        for (i = 0; i < 2; i++) {
            parse_vector(opt, (short *)v);
            v++;
            opt = parse_next();
        }
    }
    work->start = work->verts[0];
    work->end = work->verts[1];
    vec_sub(&work->verts[1], &work->verts[0], &work->dir);
    work->step.vx = work->dir.vx / 8;
    work->step.vy = work->dir.vy / 8;
    work->step.vz = work->dir.vz / 8;
    work->proc = option_int0('e');
    option_vector0('m', &work->sweep);
    work->period = option_int('s', 60);
    work->t = 0;
    if (GCL_GetOption('b')) {
        work->on_time = parse_int(parse_next());
        work->off_time = parse_int(parse_next());
        work->blink = 1;
    }
    prim = ir_cens_get_prim(22, 8, 0, work->verts, 0);
    work->prim = prim;
    if (!prim) {
        return -1;
    }
    tex = text_get(name_code(ir_cens_texture));
    work->tex = tex;
    if (!tex) {
        return -1;
    }
    ir_cens_set_packs((POLY_GT4 *)work->prim->packs[0], tex, 0);
    ir_cens_set_packs((POLY_GT4 *)work->prim->packs[1], tex, 0);
    ir_cens_lay(work, &work->start, 8000);
    work->length = vec_length(&work->dir);
    work->seg = vec_length(&work->step);
    work->active = 1;
    work->runs_left = 1;
    work->runs = 1;
    return 0;
}

void *ir_cens_new(int name, int where)
{
    ir_cens_work *work;

    work = actor_new(5, sizeof(ir_cens_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)ir_cens_act, (actor_routine)ir_cens_die, ir_cens_file);
        if (ir_cens_init(work, name, where) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        work->map = where;
        work->name = name;
        work->frame = rand_below(128);
    }
    return work;
}
