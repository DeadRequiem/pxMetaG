// The night-vision goggles (0x80079D24-0x8007A1BC): item 5. Their model on the head (part 6) when the body has one;
// from its third frame GM_GameStatus 0x4, the stage's colour tables greyed (clutfx_start runs
// goggle_grey_cluts) and scn_mask.c's mask over the screen; gglmng.c's actor all the while.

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
    gm_object obj;                      // the goggles
    control *ctrl;
    gm_object *body;
    int has_model;                      // 1 when the body has a part 6 to wear them on
    int frames;                         // counted to 11
    actor *mask;                        // scn_mask.c's
    actor *mng;                         // gglmng.c's
    short saved[2];                     // the body's part 6's polygon count and depth offset, as they were
} goggle_work;

// Where the colour tables (rows of 256 from y 196) are copied to, greyed, and read from; their y moves on.
RECT goggle_clut_to = {768, 226, 256, 2};
RECT goggle_clut_from = {768, 196, 256, 2};

extern unsigned short clut_buffer[512];  // goggleir.c's buffer too
extern int GM_GameStatus;               // gamed.c's


// A colour's grey: twice its brightest part, 31 at most, in all three, its top bit kept; black (0 or 0x8000)
// left as it is. The copies through r, g and b are the original's.
unsigned short goggle_grey(unsigned short c)
{
    int m, g, b, r, t;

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
    m <<= 1;
    if (m > 31) {
        m = 31;
    }
    r = g = b = m;
    return r | g << 5 | b << 10 | t;
}

// Greyed copies of the colour tables: 15 pairs of rows through clut_buffer.
void goggle_grey_cluts(void)
{
    unsigned short *p;
    int i, n;

    goggle_clut_to.y = 226;
    goggle_clut_from.y = 196;
    for (i = 15; i > 0; i--) {
        DrawSync(0);
        StoreImage2(&goggle_clut_from, (unsigned long *)clut_buffer);
        DrawSync(0);
        p = clut_buffer;
        for (n = 512; n > 0; n--) {
            *p = goggle_grey(*p);
            p++;
        }
        LoadImage2(&goggle_clut_to, (unsigned long *)clut_buffer);
        goggle_clut_from.y += 2;
        goggle_clut_to.y += 2;
    }
}

// The model with the body (hidden with it); at the third frame (its count at 2) the grey and the mask.
void goggle_act(goggle_work *work)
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
    if (work->frames == 2) {
        GM_GameStatus |= 4;
        clutfx_start(goggle_grey_cluts, goggle_grey);
        work->mask = scn_mask_new(0);
    }
    if (work->frames < 11) {
        work->frames++;
    }
}

// All put back: GM_GameStatus 0x4 cleared, the colours (clutfx_stop), the mask and gglmng.c's actor ended,
// the model freed.
void goggle_die(goggle_work *work)
{
    GM_GameStatus &= ~4;
    clutfx_stop();
    if (work->mask) {
        actor_destroy_listed(work->mask);
    }
    if (work->mng) {
        actor_destroy_listed(work->mng);
    }
    if (work->has_model) {
        GM_FreeObject(&work->obj);
        itemutil_part6_restore(work->body, &work->saved[0], &work->saved[1]);
    }
}

// The model ('goggles') on part 6 when the body has 7 parts or more; gglmng.c's actor (5): -1 without it.
int goggle_init(goggle_work *work, gm_object *body)
{
    gm_object *obj;

    obj = &work->obj;
    if (body->objs->n_parts >= 7) {
        object_init(obj, name_code("goggles"), 109, 0);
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
    work->mng = gglmng_new(5);
    if (!work->mng) {
        return -1;
    }
    return 0;
}

// Level 6. Item 5 of the items' table. ctrl and frames are set even when actor_new fails, through the null
// pointer (docs/open-items.md).
void *goggle_new(control *ctrl, gm_object *body)
{
    goggle_work *work;

    work = actor_new(6, sizeof(goggle_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)goggle_act, (actor_routine)goggle_die, "goggle.c");
        if (goggle_init(work, body) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    work->ctrl = ctrl;
    work->frames = 0;
    return work;
}
