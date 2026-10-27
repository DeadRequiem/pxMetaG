// The thermal goggles (0x8007B350-0x8007B88C): item 6. As goggle.c's goggles: their model on the head (part 6)
// when the body has one; from its fourth frame GM_GameStatus 0x8, the stage's colour tables recoloured
// (clutfx_start runs goggleir_heat_cluts) and scn_mask.c's red mask over the screen; gglmng.c's actor all the
// while.

#include "sdk.h"
#include "actor.h"
#include "bound.h"
#include "control.h"
#include "object.h"
#include "dg.h"
#include "util.h"
#include "itemutil.h"
#include "gglmng.h"
#include "scn_mask.h"
#include "clutfx.h"

typedef struct {
    actor head;
    gm_object obj;
    control *ctrl;
    gm_object *body;
    int has_model;                      // 1 when the body has a part 6 to wear them on
    int frames;                         // counted to 11
    actor *mask;                        // scn_mask.c's
    actor *none;                        // ended by goggleir_die, never set (actor_new clears it)
    int unused[2];                      // not read or written
    actor *mng;                         // gglmng.c's
    short saved[2];                     // the body's part 6's polygon count and depth offset, as they were
} goggleir_work;

// As goggle.c's: where the colour tables (rows of 256 from y 196) are copied to and read from; their y moves on.
RECT goggleir_clut_to = {768, 226, 256, 2};
RECT goggleir_clut_from = {768, 196, 256, 2};

extern unsigned short clut_buffer[512];  // goggle.c's buffer too
extern int GM_GameStatus;               // gamed.c's
extern int D_800C0718;                  // set to 1 at the fourth frame; nothing found reads it


// A colour's heat: its brightest part m times 4 / 3, the red half of that plus 2 and the green and blue a
// quarter, each 31 at most, its top bit kept; black (0 or 0x8000) left as it is. The original keeps the
// quarter in the register it clamps first (docs/open-items.md).
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
unsigned short goggleir_heat(unsigned short c)
{
    int m, g, b, r, q, t;

    if (!(c & 0x7FFF)) {
        return c;
    }
    r = c & 0x1F;
    m = r;
    g = (c & 0x3E0) >> 5;
    if (m < g) {
        m = g;
    }
    b = (c & 0x7C00) >> 10;
    if (m < b) {
        m = b;
    }
    t = c & 0x8000;
    m = m * 4 / 3;
    r = m / 2 + 2;
    if (r > 31) {
        r = 31;
    }
    q = m / 4;
    g = q;
    if (g > 31) {
        g = 31;
    }
    b = q;
    if (b > 31) {
        b = 31;
    }
    return r | g << 5 | b << 10 | t;
}

// Recoloured copies of the colour tables: 15 pairs of rows through clut_buffer; in the last, its final 16
// colours are white's.
void goggleir_heat_cluts(void)
{
    unsigned short *p;
    unsigned short c;
    int i, n;

    goggleir_clut_to.y = 226;
    goggleir_clut_from.y = 196;
    for (i = 15; i > 0; i--) {
        DrawSync(0);
        StoreImage2(&goggleir_clut_from, (unsigned long *)clut_buffer);
        DrawSync(0);
        p = clut_buffer;
        for (n = 512; n > 0; n--) {
            *p = goggleir_heat(*p);
            p++;
        }
        if (i == 1) {
            c = goggleir_heat(0xFFFF);
            p = &clut_buffer[496];
            for (n = 16; n > 0; n--) {
                *p = c;
                p++;
            }
        }
        LoadImage2(&goggleir_clut_to, (unsigned long *)clut_buffer);
        goggleir_clut_from.y += 2;
        goggleir_clut_to.y += 2;
    }
}

// The model with the body (hidden with it); at the fourth frame (its count at 3) the colours, D_800C0718 and
// the mask.
void goggleir_act(goggleir_work *work)
{
    if (work->has_model) {
        GM_CurrentMap = work->ctrl->map->bits;
        work->obj.objs->groups = dg_shown_groups;
        if (work->body->objs->flags & 0x80) {
            work->obj.objs->flags |= 0x80;
        } else {
            work->obj.objs->flags &= ~0x80;
        }
    }
    if (work->frames == 3) {
        clutfx_start(goggleir_heat_cluts, goggleir_heat);
        D_800C0718 = 1;
        GM_GameStatus |= 8;
        work->mask = scn_mask_new(1);
    }
    if (work->frames < 11) {
        work->frames++;
    }
}

// All put back: GM_GameStatus 0x8 cleared, the colours (clutfx_stop), the actors ended, the model freed.
void goggleir_die(goggleir_work *work)
{
    GM_GameStatus &= ~8;
    clutfx_stop();
    if (work->mask) {
        actor_destroy_listed(work->mask);
    }
    if (work->none) {
        actor_destroy_listed(work->none);
    }
    if (work->mng) {
        actor_destroy_listed(work->mng);
    }
    if (work->has_model) {
        GM_FreeObject(&work->obj);
        itemutil_part6_restore(work->body, &work->saved[0], &work->saved[1]);
    }
}

// The model ('goggles', flags 877) on part 6 when the body has 7 parts or more; gglmng.c's actor (6): -1
// without it.
int goggleir_init(goggleir_work *work, gm_object *body)
{
    gm_object *obj;

    obj = &work->obj;
    if (body->objs->n_parts >= 7) {
        object_init(obj, name_code("goggles"), 877, 0);
        if (!work->obj.objs) {
            return -1;
        }
        GM_ConfigObjectRoot(obj, body, 6);
        if (body->light) {
            GM_ConfigObjectLight(obj, body->light);
        }
        work->body = body;
        itemutil_part6_set(body, &work->saved[0], &work->saved[1]);
        work->has_model = 1;
    }
    work->mng = gglmng_new(6);
    if (!work->mng) {
        return -1;
    }
    return 0;
}

// Level 6. Item 6 of the items' table. ctrl and frames are set even when actor_new fails, through the null
// pointer, as in goggle.c.
void *goggleir_new(control *ctrl, gm_object *body)
{
    goggleir_work *work;

    work = actor_new(6, sizeof(goggleir_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)goggleir_act, (actor_routine)goggleir_die, "goggleir.c");
        if (goggleir_init(work, body) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    work->ctrl = ctrl;
    work->frames = 0;
    return work;
}
