// Game objects: a model's object queued in the channels with its light and placed from the current matrix each
// frame; the full kind also runs its motion (motion.c) and keeps its parts' turns.
#include "sdk.h"
#include "cache.h"
#include "chanl.h"
#include "control.h"
#include "dg.h"
#include "dgobj.h"
#include "error.h"
#include "geom.h"
#include "mem.h"
#include "util.h"
#include "object.h"

extern MATRIX light_matrix;             // light.c's
extern SVECTOR zero_vector;             // its file is not known (docs/open-items.md)

int object_motion_ticks;                // root counter ticks spent in the objects' motions
int object_motion_count;                // motions run

// Each turn into -2048 to 2048.
void object_fold_rot(SVECTOR *rot)
{
    unsigned short x, y, z;
    int t;

    x = rot->vx;
    t = x & 0xFFF;
    x = t;
    if (t > 2048) {
        x = t | 0xF000;
    }
    rot->vx = x;
    y = rot->vy;
    t = y & 0xFFF;
    y = t;
    if (t > 2048) {
        y = t | 0xF000;
    }
    rot->vy = y;
    z = rot->vz;
    t = z & 0xFFF;
    z = t;
    if (t > 2048) {
        z = t | 0xF000;
    }
    rot->vz = z;
}

SVECTOR object_rot_diff(SVECTOR *from, SVECTOR to)
{
    SVECTOR d;
    unsigned short x;
    int t;

    x = to.vx - from->vx;
    t = x & 0xFFF;
    x = t;
    if (t > 2048) {
        x = t | 0xF000;
    }
    d.vx = x;
    x = to.vy - from->vy;
    t = x & 0xFFF;
    x = t;
    if (t > 2048) {
        x = t | 0xF000;
    }
    d.vy = x;
    x = to.vz - from->vz;
    t = x & 0xFFF;
    x = t;
    if (t > 2048) {
        x = t | 0xF000;
    }
    d.vz = x;
    return d;
}

// A frame of the motion, with the stack in the scratchpad.
void object_motion(gm_object *obj)
{
    int start;

    start = GetRCnt(0xF2000001);
    scratch_stack_to(0x1F8003FC);
    motion_act(obj->m_ctrl);
    scratch_stack_back();
    obj->action_state = obj->m_ctrl->a.result;
    obj->override_state = obj->m_ctrl->b.result;
    object_motion_ticks += (GetRCnt(0xF2000001) - start) & 0xFFFF;
    object_motion_count++;
    if (obj->m_ctrl->blend) {
        obj->m_ctrl->blend--;
    }
}

void object_init(gm_object *obj, int model, int flags, int motion)
{
    if (!model) {
        assertion_failed("object.c", 259);
    }
    mem_clear((char *)obj, sizeof(gm_object));
    obj->flags = flags;
    obj->light = &light_matrix;
    obj->map = GM_CurrentMap;
    GM_ConfigObjectModel(obj, model);
}

void GM_InitObject(gm_object_full *obj, int model, int flags, int motion)
{
    mem_clear((char *)obj->rots, sizeof(obj->rots));
    object_init(&obj->head, model, flags, motion);
}

// A frame of the motion, its move added to what it was.
void object_act_motion(gm_object *obj)
{
    SVECTOR before;

    if (obj->m_ctrl) {
        before = *obj->m_ctrl->step;
        object_motion(obj);
        vec_add(&before, obj->m_ctrl->step, obj->m_ctrl->step);
    }
}

void object_place(gm_object *obj)
{
    dg_obj *objs;

    objs = obj->objs;
    if (!objs) {
        assertion_failed("object.c", 307);
    }
    geom_read_matrix(&objs->world);
    if (obj->map != GM_CurrentMap) {
        obj->map = GM_CurrentMap;
        obj->objs->groups = GM_CurrentMap;
    }
    if (obj->m_ctrl) {
        *obj->m_ctrl->step = zero_vector;
    }
}

void object_act(gm_object *obj)
{
    dg_obj *objs;

    objs = obj->objs;
    if (!objs) {
        assertion_failed("object.c", 331);
    }
    geom_read_matrix(&objs->world);
    if (obj->map != GM_CurrentMap) {
        obj->map = GM_CurrentMap;
        obj->objs->groups = GM_CurrentMap;
    }
    if (obj->m_ctrl) {
        object_motion(obj);
    }
}

void GM_FreeObject(gm_object *obj)
{
    dg_obj *objs;

    objs = obj->objs;
    if (objs) {
        chanl_dequeue_obj(objs);
        dgobj_free(objs);
    }
}

void GM_ConfigObjectFlags(gm_object *obj, int flags)
{
    dg_obj *objs;

    objs = obj->objs;
    if (!objs) {
        assertion_failed("object.c", 369);
    }
    obj->flags = flags;
    objs->flags = flags;
}

void GM_ConfigObjectLight(gm_object *obj, MATRIX *light)
{
    dg_obj *objs;

    objs = obj->objs;
    if (!light) {
        assertion_failed("object.c", 381);
    }
    if (!objs) {
        assertion_failed("object.c", 382);
    }
    obj->light = light;
    objs->light = light;
}

void GM_ConfigObjectStep(gm_object *obj, SVECTOR *step)
{
}

// Follows a part of another object (its world matrix and light), or nothing for no parent or a part below 0.
void GM_ConfigObjectRoot(gm_object *obj, gm_object *parent, int part)
{
    dg_obj *objs;
    dg_obj *pobjs;

    objs = obj->objs;
    if (!objs) {
        assertion_failed("object.c", 405);
    }
    if (!parent || part < 0) {
        objs->follow = 0;
        objs->light = obj->light = &light_matrix;
    } else {
        pobjs = parent->objs;
        if (!pobjs) {
            assertion_failed("object.c", 411);
        }
        objs->follow = &pobjs->parts[part].world;
        objs->light = obj->light = parent->light;
    }
}

void GM_ConfigObjectJoint(gm_object *obj)
{
    dg_obj *objs;

    objs = obj->objs;
    if (!objs) {
        assertion_failed("object.c", 426);
    }
    objs->rots = ((gm_object_full *)obj)->rots;
}

void GM_ConfigObjectSlide(gm_object *obj)
{
    dg_obj *objs;

    objs = obj->objs;
    if (!objs) {
        assertion_failed("object.c", 439);
    }
    objs->movs = ((gm_object_full *)obj)->rots;
}

void GM_ConfigObjectAction(gm_object *obj, int action, int a, int b)
{
    if (obj->m_ctrl) {
        motion_start(obj->m_ctrl, action, a, b);
        obj->action = action;
        obj->action_state = 0;
        obj->m_ctrl->blend = b;
    }
}

// With a mask of parts, those parts take the action given over the one running; with none, the override ends.
void GM_ConfigObjectOverride(gm_object *obj, int action, int a, int b, int mask)
{
    int act, frames;

    act = action;
    frames = b;
    if (mask) {
        if (!obj->m_ctrl) {
            return;
        }
        motion_start_override(obj->m_ctrl, act, a, frames);
    } else {
        obj->m_ctrl->b.repeat = 0;
        if (obj->m_ctrl->a.repeat == 0) {
            obj->m_ctrl->a.repeat = 2;
        }
    }
    obj->override = act;
    obj->override_state = 0;
    obj->m_ctrl->blend = frames;
    obj->m_ctrl->a.mask = mask;
    obj->m_ctrl->b.mask = ~mask;
}

int GM_ConfigObjectMotion(gm_object *obj, int a, int b)
{
    GM_ConfigObjectAction(obj, obj->action, 0, b);
    return 0;
}

int GM_ConfigObjectModel(gm_object *obj, int model)
{
    dg_obj *old;
    dg_obj *objs;
    dg_kmd *kmd;

    if (!model) {
        assertion_failed("object.c", 524);
    }
    old = obj->objs;
    kmd = GV_GetCache(cache_id(model, 'k'));
    if (!kmd) {
        fatal_error("model \"%d\" not found\n", model);
    }
    objs = dgobj_make(kmd, obj->flags, 0);
    if (!objs) {
        print_error("model \"%d\" making failed\n", model);
        return -1;
    }
    if (old) {
        chanl_dequeue_obj(old);
        dgobj_free(old);
    }
    obj->objs = objs;
    objs->light = obj->light;
    objs->groups = obj->map;
    chanl_queue_obj(objs);
    return 0;
}
