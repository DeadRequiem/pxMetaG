// The sights over the first-person view (0x800736C8-0x800746FC). A sight is a cached resource ('s' file) of
// primitives, kept twice (one copy per buffer), with keyframes for their corners, blinking items, text items and an
// offset that moves them all; it opens with its keyframes, and ends when the short it watches changes. Only one
// view (a code) at a time: makers for another return 0.

#include "sdk.h"
#include "actor.h"
#include "cache.h"
#include "chanl.h"
#include "control.h"
#include "gvd.h"
#include "gamed.h"
#include "error.h"
#include "mem.h"
#include "menuman.h"
#include "message.h"
#include "sight.h"

typedef struct {
    unsigned char anim;                 // keyframe set for its corners (from 1), 0 none
    unsigned char blink;                // bits 0-5 blink entry (from 1), 0 none; 6-7 the texture page's blending
    unsigned short offset;              // of the primitive among the data's
} sight_item;

// The resource. A primitive whose first word is 255 is text: place, colour and the string from byte 12.
typedef struct {
    unsigned short size;                // of the primitives
    unsigned char frames;               // of the opening
    unsigned char n;                    // items
    sight_item *items;
    long *prims;
    unsigned char *keys;                // per set, four keyframes (from 1) for the corners, 0 none
    unsigned char *moves;               // per keyframe: start frame, end frame, x and y steps (in quarters)
    unsigned char *blinks;              // per entry: period, frames shown
} sight_data;

typedef struct {
    actor head;
    int value;                          // it ends when *watch is no longer value
    short *watch;
    int map;
    int time;                           // frames since it was made
    int animate;                        // the opening done (set when made without one)
    sight_data *data;
    char *bufs[2];                      // the primitives, per buffer
    int n_tpages;
    DR_TPAGE *tpages[2];                // for the half see-through primitives, per buffer
    DVECTOR *offset;                    // or 0
    int still;                          // frames the offset has been (0, 0); from 3 it is no longer applied
    int flags;                          // 2 made without the opening; 0x100 << b buffer b reset; 0x8000 both drawn
    unsigned short buffer;              // gv_buffer last frame
    unsigned short flips;
} sight_work;

short sight_flag = 1;                   // watched by the sights sight_new_flag makes
int sight_count = 0;
int sight_view = -1;
int sight_hidden = 0;                   // bit 0: none drawn (messages 0xC927 and 3662 to address 12506)

// 0xC927 hides every sight, 3662 shows them again.
void sight_messages(sight_work *work)
{
    message *m;
    int n;

    n = message_receive(12506, &m);
    if (n <= 0) {
        return;
    }
    while (--n >= 0) {
        if (m->n == 0) {
            assertion_failed("sight.c", 103);
        }
        switch (m->data[0]) {
        case 3662:
            sight_hidden &= ~1;
            break;
        case 0xC927:
            sight_hidden |= 1;
            break;
        }
        m++;
    }
}

// Each corner with a keyframe slides into its place in the data between the keyframe's start and end frames
// (its steps in quarters a frame); time -1 puts it where it starts. Past the end, left alone once both
// buffers have it (flags 0x8000).
void sight_animate(sight_work *work, int time, P_TAG *prim, int anim, unsigned char *keys, unsigned char *moves,
                   int offset, int flags)
{
    DVECTOR d;
    char *xp;
    char *yp;
    char *src;
    unsigned char *k;
    unsigned char *m;
    int i, stride, t;

    xp = (char *)prim + 8;
    yp = (char *)prim + 10;
    k = &keys[anim * 4 - 4];
    stride = ((prim->code >> 2) & 4) + 4;
    src = (char *)work->data->prims + offset + 8;
    for (i = 0; i < 4; i++) {
        if (k[i] == 0) {
            goto next;
        }
        m = &moves[k[i] * 4 - 4];
        if (time == -1) {
            t = m[0] - m[1];
        } else {
            if (m[0] >= time) {
                goto next;
            }
            if (m[1] + 1 < time && (flags & 0x8000)) {
                goto next;
            }
            *(long *)xp = *(long *)src;
            t = time - m[1];
            if (t >= 0) {
                goto next;
            }
        }
        d.vx = t * (signed char)m[2] / 4;
        d.vy = t * (signed char)m[3] / 4;
        *(short *)xp += d.vx;
        *(short *)yp += d.vy;
next:
        src += stride;
        yp += stride;
        xp += stride;
    }
}

// The primitive's points from the data, moved by the offset: 1 for text, 2 to 4 for lines, 3 or 4 for polygons.
void sight_move(sight_work *work, P_TAG *prim, DVECTOR *off, int offset)
{
    int unused[1];
    char *xy;
    char *src;
    unsigned int code;
    int tex, n, i;

    if (work->still >= 3) {
        return;
    }
    xy = (char *)prim + 8;
    src = (char *)work->data->prims + offset;
    code = prim->code;
    tex = (code >> 4) & 1;
    if (*(long *)src == 255) {
        n = 1;
    } else if (code & 0x40) {
        if (code & 4) {
            n = 4;
        } else if (code & 8) {
            n = 3;
        } else {
            n = 2;
        }
    } else if (code & 8) {
        n = 4;
    } else {
        n = 3;
    }
    src += 8;
    for (i = 0; i < n; i++) {
        *(long *)xy = *(long *)src;
        src += tex * 4 + 4;
        ((short *)xy)[0] += off->vx;
        ((short *)xy)[1] += off->vy;
        xy += tex * 4 + 4;
    }
}

// Buffer's primitives back from the data, each length into its tag.
void sight_reset(sight_work *work, int buffer)
{
    long *dst;
    long *src;
    sight_item *it;
    char *buf;
    char *p;
    int i, n, size;

    i = 0;
    buf = work->bufs[buffer];
    dst = (long *)buf;
    it = work->data->items;
    n = work->data->n;
    size = work->data->size;
    src = work->data->prims;
    for (; i < size / 4; i++) {
        *dst++ = *src++;
    }
    while (--n >= 0) {
        p = buf + it->offset;
        if (*(long *)p != 255) {
            p[3] = *(long *)p;
        }
        it++;
    }
}

void sight_text(P_TAG *prim)
{
    menu_text_at(((short *)prim)[4], ((short *)prim)[5], 0);
    menu_text_color(((unsigned char *)prim)[4], ((unsigned char *)prim)[5], ((unsigned char *)prim)[6]);
    menu_printf("%s", (char *)prim + 12);
}

// Each item, unless blinked off: its keyframes until the opening is done, the offset, then drawn (with a
// texture page when half see-through) into channel 2, unless hidden or gamed_flags has 0x4000000.
void sight_act(sight_work *work)
{
    int n;
    sight_item *it;
    int time;
    int animate;
    int moving;
    unsigned int flags;
    char *buf;
    unsigned char abr;
    unsigned char *keys;
    unsigned char *moves;
    DVECTOR *off;
    DR_TPAGE *tpage;
    unsigned long *ot;
    P_TAG *prim;
    unsigned char *bt;
    unsigned char anim;
    unsigned char blink;
    int offset, b;

    if (work->value != *work->watch) {
        GV_DestroyActor(&work->head);
        return;
    }
    work->flags &= ~0x8000;
    if (work->buffer != gv_buffer) {
        if (++work->flips == 2) {
            work->flips = 0;
            work->flags |= 0x8000;
        }
    }
    work->buffer = gv_buffer;
    sight_messages(work);
    work->map = GM_CurrentMap;
    n = work->data->n;
    it = work->data->items;
    tpage = work->tpages[gv_buffer];
    time = work->time;
    animate = work->animate;
    ot = chanl_channels[2].ot[gv_buffer];
    keys = work->data->keys;
    moves = work->data->moves;
    buf = work->bufs[gv_buffer];
    if (!animate && work->data->frames < time) {
        if (!(work->flags & (0x100 << gv_buffer))) {
            work->flags |= 0x100 << gv_buffer;
            sight_reset(work, gv_buffer);
        }
        if ((work->flags & 0x300) == 0x300) {
            work->animate = 1;
        }
    }
    off = work->offset;
    flags = work->flags;
    if (off) {
        if (off->vx == 0 && off->vy == 0) {
            if (++work->still >= 3 && !(flags & 0x8000)) {
                work->still = 2;
            }
        } else {
            work->still = 0;
        }
    }
    moving = 0;
    if (!(flags & (0x100 << gv_buffer))) {
        moving = time != 0;
    }
    while (--n >= 0) {
        offset = it->offset;
        b = it->blink;
        anim = it->anim;
        it++;
        blink = b & 0x3F;
        prim = (P_TAG *)(buf + offset);
        abr = b >> 6;
        if (moving && anim) {
            sight_animate(work, time, prim, anim, keys, moves, offset, flags);
        }
        if (blink) {
            bt = &work->data->blinks[blink * 4 - 4];
            if (work->time % bt[0] < bt[1]) {
                continue;
            }
        }
        if (animate && off) {
            sight_move(work, prim, off, offset);
        }
        if (*(long *)prim == 255) {
            if (!(sight_hidden & 1) && !(gamed_flags & 0x4000000)) {
                sight_text(prim);
            }
            continue;
        }
        if (!(sight_hidden & 1) && !(gamed_flags & 0x4000000)) {
            addPrim(ot, prim);
        }
        if (prim->code & 2) {
            SetDrawTPage(tpage, 0, 1, abr << 5);
            if (!(sight_hidden & 1) && !(gamed_flags & 0x4000000)) {
                addPrim(ot, tpage);
            }
            tpage++;
        }
    }
    if (work->time < 0x7FFF0000 && !actor_pause_mask) {
        work->time++;
    }
    menu_text_reset();
}

void sight_die(sight_work *work)
{
    if (work->bufs[0]) {
        mem_void_area2(work->bufs[0]);
    }
    if (work->tpages[0]) {
        mem_void_area2((char *)work->tpages[0]);
    }
    if (sight_count > 0) {
        if (--sight_count == 0) {
            sight_view = -1;
        }
    }
    sight_hidden &= ~1;
}

// Both buffers from the resource of code (kind 's'), with the keyframes at frame -1 unless made without the
// opening; a texture page for each half see-through primitive.
int sight_init(sight_work *work, int code, short *watch, short value, DVECTOR *offset)
{
    int size, n, i, count;
    sight_data *data;
    sight_item *it;
    long *src;
    long *dst;
    char *buf;
    char *p;
    unsigned char *keys;
    unsigned char *moves;
    DR_TPAGE *t;
    unsigned int flags;
    char *base;
    long *from;

    flags = work->flags;
    data = GV_GetCache(cache_id(code, 's'));
    work->data = data;
    if (!data) {
        return -1;
    }
    it = data->items;
    size = data->size;
    n = data->n;
    keys = data->keys;
    count = 0;
    moves = data->moves;
    buf = mem_alloc_area2(size * 2);
    work->bufs[0] = buf;
    if (!buf) {
        return -1;
    }
    work->bufs[1] = buf + size;
    dst = (long *)buf;
    base = (char *)dst;
    i = 0;
    src = work->data->prims;
    for (; i < size / 4; i++) {
        *dst++ = *src++;
    }
    while (--n >= 0) {
        p = base + it->offset;
        if (*(long *)p != 255) {
            p[3] = *(long *)p;
        }
        if (!(flags & 2) && it->anim) {
            sight_animate(work, -1, (P_TAG *)p, it->anim, keys, moves, 0, 0);
        }
        if (((P_TAG *)p)->code & 2) {
            count++;
        }
        it++;
    }
    from = (long *)buf;
    dst = (long *)(buf + size);
    for (i = 0; i < size / 4; i++) {
        *dst++ = *from++;
    }
    if (flags & 2) {
        work->time = work->data->frames + 2;
    } else {
        work->time = 0;
    }
    work->animate = (flags >> 1) & 1;
    work->value = value;
    work->watch = watch;
    if (count == 0) {
        work->tpages[0] = 0;
        work->tpages[1] = 0;
    } else {
        t = mem_alloc_area2(count * 16);
        if (!t) {
            return -1;
        }
        work->tpages[0] = t;
        work->tpages[1] = t + count;
    }
    work->n_tpages = count;
    work->offset = offset;
    work->still = 0;
    work->flags = 0;
    work->flips = 0;
    work->buffer = gv_buffer;
    return 0;
}

// Level 7. view: the code that counts as this view (sight_view).
void *sight_new(int code, int view, short *watch, int value, DVECTOR *offset)
{
    sight_work *work;

    if (sight_view != -1 && sight_view != view) {
        return 0;
    }
    work = actor_new(7, sizeof(sight_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)sight_act, (actor_routine)sight_die, "sight.c");
        work->flags = 0;
        if (sight_init(work, code, watch, value, offset) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        sight_view = view;
        sight_count++;
    }
    return work;
}

// As sight_new, watching sight_flag.
void *sight_new_flag(int code, DVECTOR *offset)
{
    sight_work *work;

    if (sight_view != -1 && sight_view != code) {
        return 0;
    }
    work = actor_new(7, sizeof(sight_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)sight_act, (actor_routine)sight_die, "sight.c");
        work->flags = 0;
        if (sight_init(work, code, &sight_flag, 1, offset) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        sight_view = code;
        sight_flag = 1;
        sight_count++;
    }
    return work;
}

// As sight_new, without the opening.
void *sight_new_instant(int code, int view, short *watch, int value, DVECTOR *offset)
{
    sight_work *work;

    if (sight_view != -1 && sight_view != view) {
        return 0;
    }
    work = actor_new(7, sizeof(sight_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)sight_act, (actor_routine)sight_die, "sight.c");
        work->flags = 2;
        if (sight_init(work, code, watch, value, offset) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        sight_view = view;
        sight_count++;
    }
    return work;
}

// As sight_new_flag, without the opening; sight_view and sight_count set before it is made.
void *sight_new_flag_instant(int code, DVECTOR *offset)
{
    sight_work *work;

    if (sight_view != -1 && sight_view != code) {
        return 0;
    }
    sight_view = code;
    sight_count++;
    work = actor_new(7, sizeof(sight_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)sight_act, (actor_routine)sight_die, "sight.c");
        work->flags = 2;
        if (sight_init(work, code, &sight_flag, 1, offset) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        sight_flag = 1;
    }
    return work;
}

// Ends the sights watching sight_flag.
void sight_flag_clear(void)
{
    sight_flag = 0;
}
