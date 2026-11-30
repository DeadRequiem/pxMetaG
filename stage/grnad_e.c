// Enemy's grenade: the grenade model in its holder's hand, shown while *flags has bit 0; it goes off in the hand
// when its timer runs out, and with bit 1 or 2 is thrown at the target (as tenage.c's thrown grenade).
#include "sdk.h"
#include "actor.h"
#include "control.h"
#include "object.h"
#include "geom.h"
#include "util.h"

typedef struct {
    actor head;
    control *ctrl;                      // the holder's
    gm_object *parent;                  // the holder's body
    gm_object_full obj;
    int part;                           // the hand
    int *flags;                         // bit 0 held, bit 1 thrown in a lob, bit 2 thrown flat
    SVECTOR target;
    int timer;
    int kind;                           // tenage.c's
} grnad_e_work;

// In each stage's data:
extern SVECTOR grnad_e_dirs[2];             // 0, 80, z (lob) and 0, 20, z (flat); z set to the distance / 8
extern char grnad_e_model_text[];           // "grenade model=%d \n"
extern char grnad_e_file[];                 // "grnad_e.c"

void *blast_new();                          // given one argument: settings from a leftover register (open-items.md)
void *tenage_new_enemy(SVECTOR *pos, SVECTOR *step, int timer, int kind, int model, int noise, int f11C);

void grnad_e_act(grnad_e_work *work)
{
    MATRIX *hand;
    int flags;
    control *ctrl;
    SVECTOR *dir;
    int d;
    SVECTOR pos;
    SVECTOR step;

    GM_CurrentMap = work->ctrl->map->bits;
    object_act(&work->obj.head);
    hand = &work->parent->objs->parts[work->part].world;
    flags = *work->flags;
    if (flags & 1) {
        if (--work->timer <= 0) {
            blast_new(hand);
            work->timer = 120;
        }
        if (flags & 6) {
            ctrl = work->ctrl;
            dir = grnad_e_dirs;
            geom_place(&ctrl->pos, &ctrl->rot);
            if (flags & 4) {
                dir++;
            }
            work->target.vy = ctrl->pos.vy;
            d = vec_distance(&ctrl->pos, &work->target);
            if (flags & 2) {
                d /= 2;
            }
            dir->vz = d / 8;
            geom_rotate(dir, &step, 1);
            pos.vx = hand->t[0];
            pos.vy = hand->t[1];
            pos.vz = hand->t[2];
            tenage_new_enemy(&pos, &step, work->timer, work->kind, 15240, 0, 0);
            work->timer = 120;
        }
        work->obj.head.objs->flags &= ~0x80;
    } else {
        work->obj.head.objs->flags |= 0x80;
        work->timer = 120;
    }
}

void grnad_e_die(grnad_e_work *work)
{
    GM_FreeObject(&work->obj.head);
}

int grnad_e_init(grnad_e_work *work, gm_object *parent, int part, int unused)
{
    gm_object_full *obj;

    obj = &work->obj;
    printf(grnad_e_model_text, 15240);
    GM_InitObject(obj, 15240, 877, 0);
    GM_ConfigObjectRoot(&obj->head, parent, part);
    return 0;
}

void *grnad_e_make(control *ctrl, gm_object *parent, int part, int *flags, int unused, SVECTOR *target, int kind)
{
    grnad_e_work *work;

    work = actor_new(5, sizeof(grnad_e_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)grnad_e_act, (actor_routine)grnad_e_die, grnad_e_file);
        if (grnad_e_init(work, parent, part, kind) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        work->ctrl = ctrl;
        work->parent = parent;
        work->part = part;
        work->flags = flags;
        work->timer = 120;
        work->kind = kind;
        work->target = *target;
    }
    return work;
}

void *grnad_e_new(control *ctrl, gm_object *body, int part, int *flags, SVECTOR *target, int unused)
{
    return grnad_e_make(ctrl, body, part, flags, unused, target, 0);
}

// Nothing calls it.
void *grnad_e_new_2(control *ctrl, gm_object *body, int part, int *flags, SVECTOR *target, int unused)
{
    return grnad_e_make(ctrl, body, part, flags, unused, target, 1);
}
