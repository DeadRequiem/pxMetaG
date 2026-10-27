// Stealth camouflage (0x800633C8-0x80063B3C): an object's packets drawn with the screen behind it as their texture,
// tinted; off while GM_GameStatus has 8 (bound.c's clut marking). One maker covers it at once, the other from its
// bottom up.

#include "sdk.h"
#include "actor.h"
#include "control.h"
#include "object.h"
#include "dg.h"
#include "opack.h"
#include "geom.h"
#include "gvd.h"
#include "itemutil.h"

extern int GM_GameStatus;               // gamed.c's

typedef struct {
    actor head;
    gm_object *obj;
    int part;
    int flags;                          // the object's flags as they were (NewKogaku2)
    int y;                              // packets below this screen line have it; moves up to y_end
    int y_end;
    int y_start;
    int step;                           // lines a frame
    int f3C;                            // 1 on the player's (name 8650)
    int color;                          // the packets' colour word
} kogaku2_work;

void kogaku2_act(kogaku2_work *work);
void kogaku2_die(kogaku2_work *work);
void kogaku2_act_off(kogaku2_work *work);
void kogaku2_die_off(kogaku2_work *work);

// The packets of buffer 1 - gv_buffer, all of them.
void kogaku2_texture(kogaku2_work *work)
{
    dg_obj *objs;
    dg_part *part;
    dg_part *p;
    POLY_GT4 *pack;
    int n;

    objs = work->obj->objs;
    part = objs->parts;
    for (n = objs->n_parts; n > 0; n--) {
        pack = part->packs[1 - gv_buffer];
        if (pack) {
            for (p = part; p; p = p->next) {
                pack = itemutil_screen_texture(pack, p->polys);
            }
        }
        part++;
    }
}

// The same for the packets below work->y.
void kogaku2_texture_below(kogaku2_work *work)
{
    dg_obj *objs;
    dg_part *part;
    dg_part *p;
    POLY_GT4 *pack;
    int n;

    objs = work->obj->objs;
    part = objs->parts;
    for (n = objs->n_parts; n > 0; n--) {
        pack = part->packs[1 - gv_buffer];
        if (pack) {
            for (p = part; p; p = p->next) {
                pack = itemutil_screen_texture_below(pack, p->polys, work->y);
            }
        }
        part++;
    }
}

// The object's flags back (but 0x80, its own) and its textures in both buffers' packets.
void kogaku2_restore(kogaku2_work *work)
{
    dg_obj *objs;
    dg_part *part;
    int n;

    objs = work->obj->objs;
    part = objs->parts;
    objs->flags = (objs->flags & 0x80) | (work->flags & ~0x80);
    for (n = objs->n_parts; n > 0; n--) {
        opack_set_textures(part, 0);
        opack_set_textures(part, 1);
        part++;
    }
}

void kogaku2_act(kogaku2_work *work)
{
    if (work->y > work->y_end) {
        work->y -= work->step;
        kogaku2_texture_below(work);
        if (work->y <= work->y_end) {
            itemutil_set_colors(work->obj->objs, work->color, 0);
        }
    } else {
        itemutil_set_colors(work->obj->objs, work->color, 1);
        kogaku2_texture(work);
    }
    if (GM_GameStatus & 8) {
        work->obj->objs->flags = work->flags;
        opack_free_obj(work->obj->objs, 0);
        opack_free_obj(work->obj->objs, 1);
        work->head.act = (actor_routine)kogaku2_act_off;
        work->head.die = (actor_routine)kogaku2_die_off;
    }
}

void kogaku2_die(kogaku2_work *work)
{
    kogaku2_restore(work);
}

// While GM_GameStatus has 8: on again when it is clear.
void kogaku2_act_off(kogaku2_work *work)
{
    if (!(GM_GameStatus & 8)) {
        work->obj->objs->flags &= ~8;
        work->obj->objs->flags &= ~0x10;
        work->obj->objs->flags |= 0x20;
        itemutil_set_colors(work->obj->objs, work->color, 0);
        work->head.act = (actor_routine)kogaku2_act;
        work->head.die = (actor_routine)kogaku2_die;
    } else {
        work->y = work->y_end;
    }
}

void kogaku2_die_off(kogaku2_work *work)
{
}

// Level 1. Item 10 of the items' table; the stages' own code calls it too, and some stages' chara tables (0x1A).
void *NewKogaku2(control *ctrl, gm_object *obj, int part)
{
    kogaku2_work *work;
    dg_obj *objs;

    work = actor_new(1, sizeof(kogaku2_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)kogaku2_act, (actor_routine)kogaku2_die, "kogaku2.c");
        work->obj = obj;
        work->part = part;
        work->y = 0;
        work->y_end = 1;
        objs = work->obj->objs;
        work->flags = objs->flags;
        objs->flags &= ~8;
        objs->flags &= ~0x10;
        objs->flags |= 0x20;
        if (ctrl->name == 8650) {
            work->f3C = 1;
            work->color = 0x3C60A080;
            itemutil_set_colors(objs, 0x3C60A080, 0);
        } else {
            work->color = 0x3C808080;
            itemutil_set_colors(objs, 0x3C808080, 0);
        }
    }
    return work;
}

// Level 1: from the bottom of the object's box on the screen up to its top, a tenth of it a frame. Some stages'
// chara tables (0x1B). work->flags is left 0, so kogaku2_restore leaves the object only its 0x80
// (docs/open-items.md).
void *kogaku2_new_rising(control *ctrl, gm_object *obj, int part)
{
    kogaku2_work *work;
    dg_obj *objs;
    dg_kmd *kmd;
    SVECTOR pts[9];
    long sxy[9];
    long dummy;
    SVECTOR *pt;
    long *s;
    int i;
    int n;
    int x0;
    int y0;
    int z0;
    int x1;
    int y1;
    int z1;
    int y;
    int top;
    int bottom;

    work = actor_new(1, sizeof(kogaku2_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)kogaku2_act, (actor_routine)kogaku2_die, "kogaku2.c");
        work->obj = obj;
        work->part = part;
        objs = work->obj->objs;
        objs->flags &= ~8;
        kmd = (dg_kmd *)objs->model;
        geom_set_matrix(&objs->parts[0].screen);
        x0 = kmd->box[0];
        y0 = kmd->box[1];
        z0 = kmd->box[2];
        x1 = kmd->box[3];
        y1 = kmd->box[4];
        z1 = kmd->box[5];
        pt = pts;
        for (i = 9; i > 0; i--) {
            if (i & 1) {
                pt->vx = x0;
            } else {
                pt->vx = x1;
            }
            if (i & 2) {
                pt->vy = y0;
            } else {
                pt->vy = y1;
            }
            if (i & 4) {
                pt->vz = z0;
            } else {
                pt->vz = z1;
            }
            pt++;
        }
        RotTransPers3(&pts[0], &pts[1], &pts[2], &sxy[0], &sxy[1], &sxy[2], &dummy, &dummy);
        RotTransPers3(&pts[3], &pts[4], &pts[5], &sxy[3], &sxy[4], &sxy[5], &dummy, &dummy);
        RotTransPers3(&pts[6], &pts[7], &pts[8], &sxy[6], &sxy[7], &sxy[8], &dummy, &dummy);
        bottom = -20000;
        top = 20000;
        s = sxy;
        for (n = 8; n > 0; n--) {
            y = ((short *)s)[1];
            bottom = y > bottom ? y : bottom;
            top = y < top ? y : top;
            s++;
        }
        work->y = bottom;
        work->y_start = bottom;
        work->y_end = top;
        work->step = (bottom - top) / 10;
        if (work->step == 0) {
            work->step = 1;
        }
        if (ctrl->name == 8650) {
            work->f3C = 1;
            work->color = 0x3C60A080;
        } else {
            work->color = 0x3C808080;
        }
    }
    return work;
}
