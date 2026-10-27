// Motions (motion.c): the parts of an object turned, frame by frame, by the keys of its motion data.
#ifndef MOTION_H
#define MOTION_H

#include "sdk.h"

// A motion file ('o' in the cache).
typedef struct {
    unsigned short *data;               // the keys' bit streams, by halfword offsets
    int n_joints;
    int f08;
    unsigned short *actions;            // for each action: its frames, the root's offset and one per joint
} motion_data;

// A part's place in its stream of keys (36 bytes); the first of an action's is the root's, whose delta holds
// the bit widths of its position.
typedef struct {
    SVECTOR rot;
    SVECTOR delta;                      // to the next key
    int scale;                          // 65536 / length
    unsigned short *bits;
    short left;                         // frames left to the next key
    short length;                       // frames from key to key
    unsigned char curve;                // which ease (motion_curves)
    unsigned char bit;
    unsigned char width[3];             // of each delta's value in the stream
} motion_joint;

// An action running (24 bytes): the motion's own, and one overriding some of the parts.
typedef struct {
    short left;                         // frames left
    short frame;
    short root;                         // 0 the root moves the object, 1 it stops
    int mask;                           // parts this action leaves alone, one bit each (bit 0 the root)
    motion_joint *joints;
    short action;
    short f12;
    short repeat;                       // bit 0 starts it again, bit 1 while blending
    short result;                       // the last step's: 1 the last frame, 0 or -1
} motion_slot;

// Laid out by GM_ConfigMotionControl (80 bytes).
typedef struct {
    motion_data *oar;
    motion_slot a;
    motion_slot b;
    SVECTOR *rot;                       // the control's turn and step
    SVECTOR *step;
    short *height;                      // the object's root height
    int blend;                          // frames left to blend into the action (motion_blend)
    SVECTOR root_rot;
    SVECTOR *rots;
} motion_ctrl;

void motion_start(motion_ctrl *m, int action, int frame, int blend);
void motion_start_override(motion_ctrl *m, int action, int frame, int blend);
int motion_act(motion_ctrl *m);

#endif
