// A tint over the whole screen: a tile fading between two colours ('c', black and red) every 't' frames, blended
// by 's'; the "open" messages start it, the "close" ones and "kill" fade it out.
#include "sdk.h"
#include "actor.h"
#include "mem.h"
#include "message.h"
#include "gcl.h"
#include "util.h"
#include "red_alrt.h"

typedef struct {
    DR_TPAGE tpage[2];                  // the blending, from 's'
    TILE tile[2];
} red_alrt_prims;

typedef struct {
    actor head;
    red_alrt_prims *prims;
    int fade;                           // each fade's frames
    int frames;                         // this fade's frames
    int frame;
    SVECTOR from;                       // this fade's colours
    SVECTOR to;
    int next;                           // the colour faded to next, 0 or 1
    SVECTOR colours[2];                 // 'c' (black and red)
    int map;
    int name;
    int state;                          // 1 on, 0 fading out, -1 the last fade, -2 off
    int time;                           // 't' (64)
    int mode;                           // 's', the blending (1)
    int life;                           // frames left, when timed
    int timed;                          // 1 when made by red_alrt_new_timed
} red_alrt_work;

extern int GM_CurrentMap;
extern int gv_buffer;
extern SVECTOR zero_vector;
extern unsigned long *D_800B416C[2];    // chanl_channels[1].ot
// In each stage's data:
extern red_alrt_work *red_alrt_last;    // the one whose act ran last; any one's die clears it
extern unsigned char red_alrt_hiraku[]; // "hiraku" (open) in Japanese, EUC-JP
extern unsigned char red_alrt_shimeru[]; // "shimeru" (close) in Japanese, EUC-JP
extern unsigned char red_alrt_open[];   // "open"
extern unsigned char red_alrt_close[];  // "close"
extern unsigned char red_alrt_kill[];   // "kill"
extern char red_alrt_file[];            // "red_alrt.c"

// Which of the n codes the messages to name brought last, or -1.
int red_alrt_message_which(unsigned short name, int n, unsigned short *codes)
{
    message *msg;
    int count;
    int found;
    int code;
    int i;

    count = message_receive(name, &msg);
    found = -1;
    for (; count > 0; count--, msg++) {
        code = msg->data[0];
        for (i = 0; i < n; i++) {
            if (code == codes[i]) {
                found = i;
            }
        }
    }
    return found;
}

void red_alrt_step(red_alrt_work *work)
{
    SVECTOR c;

    if (actor_pause_mask == 0) {
        if (++work->frame <= work->frames) {
            c.vx = work->from.vx + (work->to.vx - work->from.vx) * work->frame / work->frames;
            c.vy = work->from.vy + (work->to.vy - work->from.vy) * work->frame / work->frames;
            c.vz = work->from.vz + (work->to.vz - work->from.vz) * work->frame / work->frames;
        } else {
            c.vx = work->to.vx;
            c.vy = work->to.vy;
            c.vz = work->to.vz;
        }
        (gv_buffer + work->prims->tile)->r0 = c.vx;
        (gv_buffer + work->prims->tile)->g0 = c.vy;
        (gv_buffer + work->prims->tile)->b0 = c.vz;
    }
}

void red_alrt_fade_to(red_alrt_work *work, int frames, short r, short g, short b)
{
    work->frames = frames;
    work->to.vx = r;
    work->to.vy = g;
    work->to.vz = b;
}

void red_alrt_act(red_alrt_work *work)
{
    unsigned short codes[5];
    unsigned long *ot;
    int buf;

    GM_CurrentMap = work->map;
    if (work->timed == 1 && --work->life < 0) {
        GV_DestroyActor(&work->head);
    }
    codes[0] = name_code(red_alrt_hiraku);
    codes[1] = name_code(red_alrt_shimeru);
    codes[2] = name_code(red_alrt_open);
    codes[3] = name_code(red_alrt_close);
    codes[4] = name_code(red_alrt_kill);
    switch (red_alrt_message_which(work->name, 5, codes)) {
    case 0:
    case 2:
        work->state = 1;
        break;
    case 1:
    case 3:
    case 4:
        work->state = 0;
        break;
    }
    if (work->state == 0 || work->state == 1 || work->state == -1) {
        buf = gv_buffer;
        ot = D_800B416C[buf];
        addPrim(ot, &work->prims->tile[buf]);
        addPrim(ot, &work->prims->tpage[buf]);
        red_alrt_step(work);
        if (work->frame >= work->frames) {
            work->frame = 0;
            work->from = work->to;
            switch (work->next) {
            case 0:
                if (work->state == 0) {
                    red_alrt_fade_to(work, work->fade, 0, 0, 0);
                } else {
                    red_alrt_fade_to(work, work->fade, work->colours[0].vx, work->colours[0].vy,
                                     work->colours[0].vz);
                }
                break;
            case 1:
                if (work->state == 0) {
                    red_alrt_fade_to(work, work->fade, 0, 0, 0);
                } else {
                    red_alrt_fade_to(work, work->fade, work->colours[1].vx, work->colours[1].vy,
                                     work->colours[1].vz);
                }
                break;
            }
            work->next++;
            if (work->state == -1) {
                work->state = -2;
            }
            if (work->state == 0) {
                work->state = -1;
            }
            if (work->next >= 2) {
                work->next = 0;
            }
        }
    }
    red_alrt_last = work;
}

void red_alrt_die(red_alrt_work *work)
{
    if (work->prims) {
        mem_void_area2((char *)work->prims);
    }
    red_alrt_last = 0;
}

int red_alrt_parse_vectors(unsigned char *opt, SVECTOR *out)
{
    unsigned char *p;
    int n;

    n = 0;
    while ((p = parse_next())) {
        parse_vector(p, (short *)out);
        out++;
        n++;
    }
    return n;
}

int red_alrt_init(red_alrt_work *work, int name, int map)
{
    red_alrt_prims *prims;
    unsigned char *p;

    work->timed = 0;
    work->name = name;
    work->map = map;
    GM_CurrentMap = map;
    if ((p = GCL_GetOption('t'))) {
        work->time = parse_int(p);
        if (work->time < 2) {
            work->time = 1;
        }
    } else {
        work->time = 64;
    }
    if ((p = GCL_GetOption('c'))) {
        red_alrt_parse_vectors(p, work->colours);
    } else {
        work->colours[0].vx = 0;
        work->colours[0].vy = 0;
        work->colours[0].vz = 0;
        work->colours[1].vx = 255;
        work->colours[1].vy = 0;
        work->colours[1].vz = 0;
    }
    if ((p = GCL_GetOption('s'))) {
        work->mode = parse_int(p) % 3;
    } else {
        work->mode = 1;
    }
    if (work->mode == 2) {
        work->colours[0].vx = 255 - work->colours[0].vx;
        work->colours[0].vy = 255 - work->colours[0].vy;
        work->colours[0].vz = 255 - work->colours[0].vz;
        work->colours[1].vx = 255 - work->colours[1].vx;
        work->colours[1].vy = 255 - work->colours[1].vy;
        work->colours[1].vz = 255 - work->colours[1].vz;
    }
    prims = mem_alloc_area2(sizeof(red_alrt_prims));
    work->prims = prims;
    if (!prims) {
        return -1;
    }
    setlen(&prims->tpage[0], 1);
    prims->tpage[0].code[0] = 0xE1000200 | ((work->mode << 5) & 0x9FF);
    setlen(&prims->tpage[1], 1);
    prims->tpage[1].code[0] = 0xE1000200 | ((work->mode << 5) & 0x9FF);
    setlen(&prims->tile[0], 3);
    setcode(&prims->tile[0], 0x62);
    prims->tile[0].x0 = -160;
    prims->tile[0].y0 = -112;
    prims->tile[0].w = 320;
    prims->tile[0].h = 224;
    prims->tile[1] = prims->tile[0];
    prims->tile[0].r0 = 0;
    prims->tile[0].g0 = 0;
    prims->tile[0].b0 = 0;
    prims->tile[1].r0 = 0;
    prims->tile[1].g0 = 0;
    prims->tile[1].b0 = 0;
    work->from = zero_vector;
    work->to.vx = 0;
    work->to.vy = 0;
    work->to.vz = 0;
    work->frames = 1;
    work->next = 0;
    work->state = 0;
    work->fade = work->time;
    return 0;
}

int red_alrt_init_timed(red_alrt_work *work, int name, int time, SVECTOR *a, SVECTOR *b, int mode, int life)
{
    red_alrt_prims *prims;

    work->timed = 1;
    work->name = name;
    work->time = time;
    work->map = GM_CurrentMap;
    work->life = life;
    work->colours[0] = *a;
    work->colours[1] = *b;
    work->mode = mode;
    if (work->mode == 2) {
        work->colours[0].vx = 255 - work->colours[0].vx;
        work->colours[0].vy = 255 - work->colours[0].vy;
        work->colours[0].vz = 255 - work->colours[0].vz;
        work->colours[1].vx = 255 - work->colours[1].vx;
        work->colours[1].vy = 255 - work->colours[1].vy;
        work->colours[1].vz = 255 - work->colours[1].vz;
    }
    prims = mem_alloc_area2(sizeof(red_alrt_prims));
    work->prims = prims;
    if (!prims) {
        return -1;
    }
    setlen(&prims->tpage[0], 1);
    prims->tpage[0].code[0] = 0xE1000200 | ((work->mode << 5) & 0x9FF);
    setlen(&prims->tpage[1], 1);
    prims->tpage[1].code[0] = 0xE1000200 | ((work->mode << 5) & 0x9FF);
    setlen(&prims->tile[0], 3);
    setcode(&prims->tile[0], 0x62);
    prims->tile[0].x0 = -160;
    prims->tile[0].y0 = -112;
    prims->tile[0].w = 320;
    prims->tile[0].h = 224;
    prims->tile[1] = prims->tile[0];
    prims->tile[0].r0 = work->colours[0].vx;
    prims->tile[0].g0 = work->colours[0].vy;
    prims->tile[0].b0 = work->colours[0].vz;
    prims->tile[1].r0 = work->colours[0].vx;
    prims->tile[1].g0 = work->colours[0].vy;
    prims->tile[1].b0 = work->colours[0].vz;
    work->from = work->colours[0];
    work->to = work->colours[1];
    work->frame = 0;
    work->frames = time;
    work->next = 0;
    work->fade = work->time;
    work->state = 1;
    return 0;
}

void *red_alrt_new(int name, int map)
{
    red_alrt_work *work;

    work = actor_new(3, sizeof(red_alrt_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)red_alrt_act, (actor_routine)red_alrt_die, red_alrt_file);
        if (red_alrt_init(work, name, map) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}

void *red_alrt_new_timed(int name, int time, SVECTOR *a, SVECTOR *b, int mode, int life)
{
    red_alrt_work *work;

    work = actor_new(3, sizeof(red_alrt_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)red_alrt_act, (actor_routine)red_alrt_die, red_alrt_file);
        if (red_alrt_init_timed(work, name, time, a, b, mode, life) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}

void red_alrt_off(void)
{
    if (red_alrt_last) {
        red_alrt_last->state = 0;
    }
}
