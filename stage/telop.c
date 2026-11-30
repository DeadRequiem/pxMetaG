// Captions: textures shown at a place on screen, faded in over 16 frames, held, and faded out. The script's maker
// shows 'n' of them ('d': x, y, wait, hold and texture each); telop_one_new one (demo event 5, by entry 5).
#include "sdk.h"
#include "actor.h"
#include "mem.h"
#include "dg.h"
#include "gcl.h"
#include "stageutil.h"

// A caption's packets for one buffer: tex2's sprite subtracted from the screen, then tex's added.
typedef struct {
    DR_TPAGE tpage;
    SPRT sprt;
    DR_TPAGE tpage2;
    SPRT sprt2;
} telop_packs;

typedef struct {
    telop_packs packs[2];               // by buffer
    int state;                          // 0 waiting, 1 fading in, 2 held, 3 fading out, 4 done
    int time;                           // left of this state: vertical blanks waiting and held, frames fading
    int hold;                           // the hold given less 16; held for twice it
    int shown;
    int shade;                          // 0 to 128
} telop_entry;

typedef struct {
    actor head;
    telop_entry *entries;
    int n;
} telop_work;

typedef struct {
    actor head;
    telop_entry *entry;
} telop_one;

extern int gv_frame_time;
extern int gv_buffer;
extern unsigned long *D_800B4358[2];    // chanl_channels[2].ot
// In each stage's data:
extern char telop_file[];               // "telop.c"

int MargePrim(void *p0, void *p1);
void SetSemiTrans(void *p, int abe);

// The caption at x, y: tex2 below, subtracted, and tex above it, added.
// Not built: kept as assembly until it matches (open-items.md).
void telop_set(telop_entry *e, int x, int y, dg_texture *tex, dg_texture *tex2)
{
    int tp;

    SetSprt(&e->packs[0].sprt);
    SetSemiTrans(&e->packs[0].sprt, 1);
    e->packs[0].sprt.r0 = 0;
    e->packs[0].sprt.g0 = 0;
    e->packs[0].sprt.b0 = 0;
    e->packs[0].sprt.x0 = x;
    e->packs[0].sprt.y0 = y;
    e->packs[0].sprt.u0 = tex2->u;
    e->packs[0].sprt.v0 = tex2->v;
    e->packs[0].sprt.w = tex2->w + 1;
    e->packs[0].sprt.h = tex2->h + 1;
    e->packs[0].sprt.clut = tex2->clut;
    e->packs[0].sprt2 = e->packs[0].sprt;
    e->packs[0].sprt2.u0 = tex->u;
    e->packs[0].sprt2.v0 = tex->v;
    e->packs[0].sprt2.w = tex->w + 1;
    e->packs[0].sprt2.h = tex->h + 1;
    e->packs[0].sprt2.clut = tex->clut;
    tp = tex->tpage & ~0x60;
    SetDrawTPage(&e->packs[0].tpage2, 0, 1, tp | 0x20);
    tp = tex2->tpage & ~0x60;
    SetDrawTPage(&e->packs[0].tpage, 0, 1, tp | 0x40);
    MargePrim(&e->packs[0].tpage, &e->packs[0].sprt);
    MargePrim(&e->packs[0].tpage2, &e->packs[0].sprt2);
    MargePrim(&e->packs[0].tpage, &e->packs[0].tpage2);
    e->packs[1] = e->packs[0];
    e->state = 0;
    e->shade = 0;
    e->shown = 0;
}

void telop_draw(unsigned long *ot, telop_entry *e)
{
    telop_packs *p;
    int c;

    c = 0;
    if (!actor_pause_mask) {
        switch (e->state) {
        case 0:
            e->time -= gv_frame_time;
            if (e->time > 0) {
                break;
            }
            c = 0;
            e->time = 16;
            e->shade = 0;
            e->shown = 1;
            e->state++;
            break;
        case 1:
            c = e->shade;
            c += 8;
            e->time--;
            if (c > 128) {
                c = 128;
            }
            e->shade = c;
            c = c | c << 8 | c << 16;
            if (e->time > 0) {
                break;
            }
            e->time = e->hold * 2;
            e->state++;
            break;
        case 2:
            c = 0x808080;
            e->time -= gv_frame_time;
            if (e->time > 0) {
                break;
            }
            e->time = 16;
            e->shade = 128;
            e->state++;
            break;
        case 3:
            c = e->shade;
            c -= 8;
            e->time--;
            if (c < 0) {
                c = 0;
            }
            e->shade = c;
            c = c | c << 8 | c << 16;
            if (e->time > 0) {
                break;
            }
            e->shown = 0;
            e->state++;
            break;
        case 4:
            break;
        }
    } else {
        c = e->shade;
        c = c | c << 8 | c << 16;
    }
    if (e->shown) {
        p = &e->packs[gv_buffer];
        c |= *(unsigned long *)&p->sprt.r0 & 0xFF000000;
        *(unsigned long *)&p->sprt.r0 = c;
        *(unsigned long *)&p->sprt2.r0 = c;
        addPrim(ot, p);
    }
}

void telop_act(telop_work *work)
{
    telop_entry *e;
    unsigned long *ot;
    int done;
    int n;

    e = work->entries;
    n = work->n;
    ot = D_800B4358[gv_buffer];
    done = 0;
    for (; n > 0; n--, e++) {
        telop_draw(ot, e);
        if (e->state == 4) {
            done++;
        }
    }
    if (done == work->n) {
        GV_DestroyActor(&work->head);
    }
}

void telop_die(telop_work *work)
{
    if (work->entries) {
        mem_void_area2((char *)work->entries);
    }
}

int telop_init(telop_work *work, int name, int map)
{
    telop_entry *e;
    dg_texture *tex;
    int x;
    int y;
    int n;

    work->n = option_int('n', 1);
    e = mem_alloc_area2(work->n * sizeof(telop_entry));
    work->entries = e;
    if (!e || !GCL_GetOption('d')) {
        return -1;
    }
    n = work->n;
    while (n > 0) {
        n--;
        x = parse_int(parse_next());
        y = parse_int(parse_next());
        e->time = parse_int(parse_next()) * 2;
        e->hold = parse_int(parse_next()) - 16;
        tex = text_get(parse_int(parse_next()));
        telop_set(e, x, y, tex, tex);
        e++;
    }
    return 0;
}

void *telop_new(int name, int map)
{
    telop_work *work;

    work = actor_new(3, sizeof(telop_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)telop_act, (actor_routine)telop_die, telop_file);
        if (telop_init(work, name, map) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}

void telop_one_act(telop_one *work)
{
    telop_entry *e;

    e = work->entry;
    telop_draw(D_800B4358[gv_buffer], e);
    if (e->state == 4) {
        GV_DestroyActor(&work->head);
    }
}

void telop_one_die(telop_one *work)
{
    if (work->entry) {
        mem_void_area2((char *)work->entry);
    }
}

// tex and tex2 are textures, or texture codes (under 0x10000) for text_get.
void *telop_one_new(int x, int y, int wait, int hold, dg_texture *tex, dg_texture *tex2)
{
    telop_one *work;
    telop_entry *e;
    dg_texture *under;

    work = actor_new(3, sizeof(telop_one));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)telop_one_act, (actor_routine)telop_one_die, telop_file);
        e = work->entry = mem_alloc_area2(sizeof(telop_entry));
        if (!e) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        e->time = wait * 2;
        e->hold = hold - 16;
        if (!((unsigned long)tex & 0xFFFF0000)) {
            tex = text_get((int)tex);
            under = text_get((int)tex2);
        } else {
            under = tex2;
        }
        telop_set(e, x, y, tex, under);
    }
    return work;
}

void *telop_one_new_same(int x, int y, int wait, int hold, dg_texture *tex)
{
    return telop_one_new(x, y, wait, hold, tex, tex);
}
