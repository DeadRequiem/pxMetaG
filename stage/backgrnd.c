// The VR menus' backdrop: three 160x224 sprites of the two halves "op_back_l" and "op_back_r" scrolling left a
// pixel a frame, the one gone off the left set again on the right every 160 frames; tinted by 't'.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "prim.h"
#include "chanl.h"
#include "gcl.h"
#include "util.h"

// A texture page word, then a sprite (24 bytes).
typedef struct {
    unsigned long tag;
    unsigned long tpage;
    unsigned char r0, g0, b0, code;
    short x0, y0;
    unsigned char u0, v0;
    unsigned short clut;
    short w, h;
} backgrnd_sprite;

typedef struct {
    actor head;
    dg_prim *prim;
    backgrnd_sprite sprites[3];
    int time;                           // frames since the last sprite was set again
    int right;                          // the next one set again takes "op_back_r"
    int next;                           // the one set again next
    int f78;                            // not touched in this file
    int hold;                           // when set, the packets are not written; nothing in this file sets it
    int tint;                           // 't'
    int f84[5];                         // not touched in this file
} backgrnd_work;

extern int GM_CurrentMap;
extern int gv_buffer;
// In each stage's data:
extern int backgrnd_tints[4][3];        // (r, g, b); 't' picks one, unchecked
extern unsigned char backgrnd_left[];   // "op_back_l"
extern unsigned char backgrnd_right[];  // "op_back_r"
extern char backgrnd_file[];            // "backgrnd.c"

void backgrnd_set(backgrnd_work *work, int code, backgrnd_sprite *p, int x, int y)
{
    dg_texture *tex;

    tex = text_get(code);
    p->tpage = 0xE1000200 | (tex->tpage & 0x9FF);
    p->tag = 0x05000000;
    p->code = 0x64;
    p->u0 = tex->u;
    p->v0 = tex->v;
    p->r0 = backgrnd_tints[work->tint][0];
    p->g0 = backgrnd_tints[work->tint][1];
    p->b0 = backgrnd_tints[work->tint][2];
    p->x0 = x;
    p->y0 = y;
    p->w = 160;
    p->h = 224;
    p->clut = tex->clut;
}

void backgrnd_scroll(backgrnd_work *work)
{
    backgrnd_sprite *s;
    int code;
    int i;

    s = work->sprites;
    for (i = 0; i < 3; i++) {
        s->x0--;
        s++;
    }
    if (work->time == 160) {
        s = &work->sprites[work->next];
        if (work->right) {
            code = name_code(backgrnd_right);
        } else {
            code = name_code(backgrnd_left);
        }
        backgrnd_set(work, code, s, 160, -112);
        work->time = 0;
        work->right = (work->right + 1) & 1;
        work->next = (work->next + 1) % 3;
    }
}

void backgrnd_act(backgrnd_work *work)
{
    backgrnd_sprite *p;
    backgrnd_sprite *s;
    int i;

    backgrnd_scroll(work);
    s = work->sprites;
    if (!work->hold) {
        p = (backgrnd_sprite *)work->prim->packs[gv_buffer];
        for (i = 0; i < 3; i++) {
            *p = *s;
            *(unsigned short *)p = 0xE800;  // the depth order.c sorts by
            p++;
            s++;
        }
        work->time++;
    }
}

void backgrnd_die(backgrnd_work *work)
{
    dg_prim *prim;

    prim = work->prim;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
}

// The prim is kept even when it could not be made (0), and 0 is returned all the same.
int backgrnd_init(backgrnd_work *work, int map)
{
    dg_prim *prim;
    backgrnd_sprite *s;
    unsigned char *p;

    GM_CurrentMap = map;
    prim_set_kind(sizeof(backgrnd_sprite), 2, 12, 0);
    prim = prim_make(2071, 3, 0, 0, 0);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    work->prim = prim;
    work->hold = 0;
    if ((p = GCL_GetOption('t'))) {
        work->tint = parse_int(p);
    } else {
        work->tint = 0;
    }
    s = &work->sprites[0];
    backgrnd_set(work, name_code(backgrnd_left), s, -160, -112);
    s = &work->sprites[1];
    backgrnd_set(work, name_code(backgrnd_right), s, 0, -112);
    s = &work->sprites[2];
    backgrnd_set(work, name_code(backgrnd_left), s, 160, -112);
    return 0;
}

void *backgrnd_new(int name, int map)
{
    backgrnd_work *work;

    work = actor_new(3, sizeof(backgrnd_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)backgrnd_act, (actor_routine)backgrnd_die, backgrnd_file);
        if (backgrnd_init(work, map) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}
