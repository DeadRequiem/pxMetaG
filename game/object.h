// A game object (object.c): a model's object in the channels, with its light and, for the full kind, its
// motion and the parts' turns.
#ifndef OBJECT_H
#define OBJECT_H

#include "sdk.h"
#include "dg.h"
#include "motion.h"

// The plain kind (36 bytes).
typedef struct {
    dg_obj *objs;
    int flags;
    MATRIX *light;
    unsigned short map;                 // the maps it was last placed in
    short action;
    short override;
    short f12;
    motion_ctrl *m_ctrl;                // its motion, or 0
    short height;                       // the root part's height, the motion keeps it
    short action_state;                 // its action's last step (motion_slot.result)
    short override_state;               // the overriding action's
    short f1E;
    int f20;
} gm_object;

// The full kind: room for the turns of 24 parts.
typedef struct {
    gm_object head;
    SVECTOR rots[24];
} gm_object_full;

void object_fold_rot(SVECTOR *rot);
SVECTOR object_rot_diff(SVECTOR *from, SVECTOR to);
void object_motion(gm_object *obj);
void object_init(gm_object *obj, int model, int flags, int motion);
void GM_InitObject(gm_object_full *obj, int model, int flags, int motion);
void object_act_motion(gm_object *obj);
void object_place(gm_object *obj);
void object_act(gm_object *obj);
void GM_FreeObject(gm_object *obj);
void GM_ConfigObjectFlags(gm_object *obj, int flags);
void GM_ConfigObjectLight(gm_object *obj, MATRIX *light);
void GM_ConfigObjectStep(gm_object *obj, SVECTOR *step);
void GM_ConfigObjectRoot(gm_object *obj, gm_object *parent, int part);
void GM_ConfigObjectJoint(gm_object *obj);
void GM_ConfigObjectSlide(gm_object *obj);
void GM_ConfigObjectAction(gm_object *obj, int action, int a, int b);
void GM_ConfigObjectOverride(gm_object *obj, int action, int a, int b, int mask);
int GM_ConfigObjectMotion(gm_object *obj, int a, int b);
int GM_ConfigObjectModel(gm_object *obj, int model);

#endif
