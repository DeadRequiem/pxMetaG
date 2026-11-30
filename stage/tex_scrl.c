// Texture scroll: each frame rolls the 't' textures up by 's' rows in VRAM (a message sets 's'), the rows passing
// through the 'w' texture's area; "start" and "stop" sent to one fixed name start and stop every scroller.
#include "sdk.h"
#include "actor.h"
#include "message.h"
#include "dg.h"
#include "gcl.h"
#include "mem.h"
#include "util.h"
#include "stageutil.h"

typedef struct {
    actor head;
    int where;
    int name;
    int stopped;                        // "stop" came, until "start"
    RECT spare;                         // the 'w' texture's area
    DR_STP *stp;                        // two, then both buffers' moves, in one allocation
    DR_MOVE *moves[2];                  // by buffer, three per area
    int speed;                          // rows a frame
    int count;
    RECT areas[1];                      // count of them, the 't' textures'
} tex_scrl_work;

extern unsigned long *D_800B4358[2];    // chanl_channels[2].ot
extern int gv_buffer;
// In each stage's data:
extern unsigned short tex_scrl_messages[2];     // "start", "stop" (in Japanese)
extern unsigned char tex_scrl_spare_name[];     // "scrl_tmp"
extern char tex_scrl_file[];                    // "tex_scrl.c"


// A texture's area in VRAM, for 4-bit textures.
void tex_scrl_area(dg_texture *tex, RECT *r)
{
    r->x = (tex->u >> 2) + ((tex->tpage << 6) & 0x3C0);
    r->y = tex->v + (((tex->tpage << 4) & 0x100) + ((tex->tpage >> 2) & 0x200));
    r->w = (tex->w >> 2) + 1;
    r->h = tex->h;
}

// The three moves that roll an area up by step rows: its top to the spare area, the rest up, the spare to its foot.
void tex_scrl_move(DR_MOVE *moves, RECT *area, RECT *spare, int step)
{
    RECT r;

    if (step < 0) {
        step += area->h;
    }
    if (spare->h < step) {
        step = spare->h;
    }
    r.x = area->x;
    r.y = area->y;
    r.w = area->w;
    r.h = step;
    SetDrawMove(&moves[2], &r, spare->x, spare->y);
    r.x = area->x;
    r.y = area->y + step;
    r.w = area->w;
    r.h = area->h - step;
    SetDrawMove(&moves[1], &r, area->x, area->y);
    r.x = spare->x;
    r.y = spare->y;
    r.w = area->w;
    r.h = step;
    SetDrawMove(&moves[0], &r, area->x, area->y + area->h - step);
}

void tex_scrl_act(tex_scrl_work *work)
{
    message *msg;
    int n;
    int v;
    DR_MOVE *moves;
    unsigned long *ot;
    RECT *area;
    int i;

    if (actor_pause_mask != 0) {
        return;
    }
    n = message_receive(work->name, &msg);
    for (; n > 0; n--) {
        v = msg->data[0];
        v &= 0x1FF;
        work->speed = v;
        if (v >= 256) {
            work->speed = v - 512;
        }
    }
    switch (message_which(0x53B6, 2, tex_scrl_messages)) {
    case 0:
        work->stopped = 0;
        break;
    case 1:
        work->stopped = 1;
        break;
    }
    if (work->stopped) {
        return;
    }
    moves = work->moves[gv_buffer];
    ot = D_800B4358[gv_buffer];
    area = work->areas;
    if (work->speed == 0) {
        return;
    }
    for (i = work->count; i > 0; i--) {
        tex_scrl_move(moves, area, &work->spare, work->speed);
        area++;
        addPrim(ot, &moves[0]);
        addPrim(ot, &moves[1]);
        addPrim(ot, &moves[2]);
        moves += 3;
    }
    addPrim(ot, &work->stp[gv_buffer]);
}

void tex_scrl_die(tex_scrl_work *work)
{
    if (work->stp) {
        mem_void_area2((char *)work->stp);
    }
}

int tex_scrl_init(tex_scrl_work *work, int name, int where, int count)
{
    dg_texture *tex;
    int i;

    if (GCL_GetOption('t')) {
        for (i = 0; i < count; i++) {
            tex = text_get(parse_int(parse_next()));
            if (tex == 0) {
                count--;
                i--;
            } else {
                tex_scrl_area(tex, &work->areas[i]);
            }
        }
    } else {
        count = 0;
    }
    tex = text_get(option_short('w', name_code(tex_scrl_spare_name)));
    if (tex == 0) {
        return -1;
    }
    tex_scrl_area(tex, &work->spare);
    work->speed = option_int('s', 1);
    work->stp = mem_alloc_area2(count * sizeof(DR_MOVE) * 6 + sizeof(DR_STP) * 2);
    work->moves[0] = (DR_MOVE *)(work->stp + 2);
    work->moves[1] = work->moves[0] + count * 3;
    SetDrawStp(work->stp, 0);
    SetDrawStp(work->stp + 1, 0);
    work->where = where;
    work->name = name;
    work->count = count;
    return 0;
}

void *tex_scrl_new(int name, int where)
{
    tex_scrl_work *work;
    int count;

    count = option_int('n', 1);
    work = actor_new(2, sizeof(tex_scrl_work) - sizeof(RECT) + count * sizeof(RECT));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)tex_scrl_act, (actor_routine)tex_scrl_die, tex_scrl_file);
        if (tex_scrl_init(work, name, where, count) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}
