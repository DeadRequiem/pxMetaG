// The camera: an actor that each frame chooses among the stage's eight cameras (set by the script, switched by
// the traps' messages), moves the view it follows towards the subject or the chosen camera within bounds,
// shakes it, and gives the view shown to the display.

#include "sdk.h"
#include "actor.h"
#include "approach.h"
#include "camera.h"
#include "chanl.h"
#include "display.h"
#include "error.h"
#include "gcl.h"
#include "gamed.h"
#include "gvd.h"
#include "hzd.h"
#include "message.h"
#include "pad.h"
#include "traparea.h"
#include "util.h"

extern int GM_GameStatus;               // gamed.c's
extern int gamed_alert_phase;           // gamed.c's

// The stage view: the chosen stage camera's.
typedef struct {
    camera_view v;                      // its eye's pad the camera's bits
    int f1C;
    int f20;
    int f24;
} camera_stage_work;

// The subject's view.
typedef struct {
    camera_view v;
    SVECTOR f1C;
    int frames;
    SVECTOR rot2;
} camera_subject_work;

// How a stage camera is moved to: the shake's mode and its frames, by the camera's speed.
const short camera_speeds[8][2] = {
    { 0, 0 }, { 1, 30 }, { 2, 30 }, { 3, 30 }, { 3, 20 }, { 3, 10 }, { 3, 5 }, { 3, 3 },
};

int camera_default_len = 10000;
SVECTOR camera_default_rot = { 640, 2048, 0, 0 };
int camera_default_len2 = 10000;
int camera_last_mode = 0;
int camera_last_flags = 0;
hzd_named *camera_last_area = 0;
int camera_area_frames = 0;

SVECTOR camera_prev_eye;
int camera_on;                          // the stage cameras in use
int camera_held;                        // those the alert keeps
int camera_shake_y;
int camera_traps;                       // the stage cameras the traps ask for

camera_stage_work camera_stage;
camera_entry camera_entries[8];
camera_subject_work camera_subject;
camera_work camera_cam;
camera_final_work camera_final;

void camera_view_from_points(SVECTOR *eye, SVECTOR *target, SVECTOR *rot, int *len);
void camera_target_from_view(SVECTOR *eye, SVECTOR *target, SVECTOR *rot, int *len);
void camera_eye_from_view(SVECTOR *eye, SVECTOR *target, SVECTOR *rot, int *len);
int camera_choose_view(void);
void camera_follow_target(SVECTOR *p);
void camera_take_final(SVECTOR *eye, SVECTOR *target, SVECTOR *rot, int *len);
void camera_set_subject_rot(void);
void camera_select(int n, int from);
void camera_trap_clear(void);

// A value held between two others.
static __inline__ int camera_limit(int v, int lo, int hi)
{
    if (v < lo) {
        v = lo;
    }
    if (hi < v) {
        v = hi;
    }
    return v;
}

// The eye within bounds i.
void camera_clamp_eye(int i)
{
    camera_cam.eye.vx = camera_limit(camera_cam.eye.vx, camera_cam.min[i].vx, camera_cam.max[i].vx);
    camera_cam.eye.vy = camera_limit(camera_cam.eye.vy, camera_cam.min[i].vy, camera_cam.max[i].vy);
    camera_cam.eye.vz = camera_limit(camera_cam.eye.vz, camera_cam.min[i].vz, camera_cam.max[i].vz);
}

// A point kept near another: 500 across, 150 up and down.
void camera_clamp_near(SVECTOR *a, SVECTOR *b)
{
    a->vx = clamp_around(a->vx, b->vx, 500);
    a->vz = clamp_around(a->vz, b->vz, 500);
    a->vy = clamp_around(a->vy, b->vy, 150);
}

// A point within the second bounds i.
void camera_clamp_target(SVECTOR *p, int i)
{
    p->vx = camera_limit(p->vx, camera_cam.min2[i].vx, camera_cam.max2[i].vx);
    p->vy = camera_limit(p->vy, camera_cam.min2[i].vy, camera_cam.max2[i].vy);
    p->vz = camera_limit(p->vz, camera_cam.min2[i].vz, camera_cam.max2[i].vz);
}

// a + b, each part held within a short.
void camera_add_sat(short *a, short *b, short *out)
{
    int i, v;

    for (i = 0; i < 3; i++, a++, b++, out++) {
        v = *a + *b;
        if (v != (short)v) {
            v = (v < 0) ? 0x8000 : 0x7FFF;
        }
        *out = v;
    }
}

// a - b, likewise.
void camera_sub_sat(short *a, short *b, short *out)
{
    int i, v;

    for (i = 0; i < 3; i++, a++, b++, out++) {
        v = *a - *b;
        if (v != (short)v) {
            v = (v < 0) ? 0x8000 : 0x7FFF;
        }
        *out = v;
    }
}

// No return: its caller tests what $v0 holds, which is 0 there (docs/open-items.md).
int camera_flags_low(void)
{
    int flags, m;

    flags = camera_cam.flags;
    for (m = 0x20; flags & m; ) {
        m >>= 1;
    }
}

// The pad's angle for the stage view: by its bits 0-1, none, its turn (worked out first if follow), or its
// bits' angle.
void camera_set_pad_angle(int follow)
{
    unsigned short bits;

    bits = camera_stage.v.eye.pad;
    switch (bits & 3) {
    case 0:
        pad_set_angle(0);
        break;
    case 1:
        if (follow) {
            camera_view_from_points(&camera_cam.eye, &camera_cam.target, &camera_stage.v.rot, &camera_stage.v.len);
        }
        pad_set_angle(camera_stage.v.rot.vy + 2048);
        break;
    case 2:
        pad_set_angle((short)bits >> 2);
        break;
    }
}

// The view becomes the stage view.
void camera_view_stage(void)
{
    camera_cam.eye = camera_stage.v.eye;
    camera_cam.target = camera_stage.v.target;
    camera_cam.interp = 0;
    camera_set_pad_angle(0);
}

// The same, the stage view's target at the subject's depth.
void camera_view_stage_depth(void)
{
    camera_stage.v.target.vz = camera_subject.v.target.vz;
    camera_cam.eye = camera_stage.v.eye;
    camera_cam.target = camera_stage.v.target;
    camera_cam.interp = 0;
    pad_set_angle(0);
}

// The stage view's eye on the subject's target.
void camera_view_stage_eye(void)
{
    camera_cam.eye = camera_stage.v.eye;
    camera_cam.target = camera_subject.v.target;
    camera_cam.interp = 0;
    camera_set_pad_angle(1);
}

// The subject's target, turn and distance; the eye from them.
void camera_view_subject(void)
{
    SVECTOR unused;                     // never used: the original's frame has it

    camera_cam.target = camera_subject.v.target;
    camera_cam.len = camera_subject.v.len;
    camera_cam.rot = camera_subject.v.rot;
    camera_cam.interp = 2;
    pad_set_angle(0);
}

// The subject's eye and second turn; the target from them.
void camera_view_subject_eye(void)
{
    camera_cam.eye = camera_subject.v.eye;
    camera_cam.len = 1000;
    camera_cam.rot = camera_subject.rot2;
    camera_cam.interp = 1;
    pad_set_angle(camera_subject.rot2.vy + 2048);
}

// Mode 1's move to the subject, frame n of 12.
void camera_move_to_subject(int n)
{
    SVECTOR d;
    int frames;

    if (n < 6) {
        approach_quarter_v((short *)&camera_cam.target, (short *)&camera_subject.v.eye, 3);
        approach_angle_quarter_v((short *)&camera_cam.rot, (short *)&camera_subject.rot2, 3);
        camera_cam.len = approach_quarter(camera_cam.len, 1000);
        vec_from_rot(&camera_cam.rot, camera_cam.len, &d);
        camera_sub_sat((short *)&camera_cam.target, (short *)&d, (short *)&camera_cam.eye);
    } else {
        frames = 12 - n;
        approach_frames_v((short *)&camera_cam.eye, (short *)&camera_subject.v.eye, frames, 3);
        approach_angle_frames_v((short *)&camera_cam.rot, (short *)&camera_subject.rot2, frames, 3);
        camera_cam.len = approach_frames(camera_cam.len, 1000, frames);
        vec_from_rot(&camera_cam.rot, camera_cam.len, &d);
        camera_add_sat((short *)&camera_cam.eye, (short *)&d, (short *)&camera_cam.target);
    }
    camera_cam.interp = 0;
    pad_set_angle(0);
}

// Mode 1's frame.
void camera_update_mode1(void)
{
    int flags;

    flags = camera_cam.flags;
    if (flags & 0x100) {
        if (camera_subject.frames >= 12) {
            camera_cam.flags = flags & ~0x101;
        }
        camera_move_to_subject(camera_subject.frames);
    } else if (flags & 0x200) {
        if (camera_cam.funcs[0]) {
            camera_cam.funcs[0]();
        }
    } else {
        camera_view_subject_eye();
    }
    camera_subject.frames++;
}

// The view the flags choose; how its eye is to be bounded (0 not, else bounds 0 or 1 by the result less one).
int camera_choose_view(void)
{
    int flags;

    if (camera_cam.shift.pad == 1) {
        vec_add(&camera_subject.v.eye, &camera_cam.shift, &camera_subject.v.eye);
        camera_cam.shift.pad = 0;
    }
    camera_follow_target(&camera_subject.v.target);
    flags = camera_cam.flags;
    if (flags & 0x20) {
        camera_view_subject();
        return 2;
    }
    if (flags & 0x10) {
        camera_view_stage();
        return 0;
    }
    if (flags & 8) {
        camera_view_stage_depth();
        return 0;
    }
    if (flags & 4) {
        camera_view_stage_eye();
        return 0;
    }
    if (flags & 2) {
        if (camera_cam.funcs[1]) {
            camera_cam.funcs[1]();
        }
        if (camera_cam.flags & 0x80) {
            return 1;
        }
        return (camera_cam.flags >> 5) & 2;
    }
    camera_view_subject();
    return 1;
}

// Mode 0's blend into the chosen view, frame n of 12.
int camera_blend(int n)
{
    SVECTOR target, rot;
    void (*fv)(short *, short *, int);
    void (*fa)(short *, short *, int);
    int (*fs)(int, int);
    int r, len, frames;

    r = 0;
    if (n < 2) {
        frames = 2 - n;
        approach_frames_v((short *)&camera_cam.target, (short *)&camera_subject.v.eye, frames, 3);
        approach_angle_frames_v((short *)&camera_cam.rot, (short *)&camera_subject.rot2, frames, 3);
        camera_cam.len = approach_frames(camera_cam.len, 1000, frames);
        pad_set_angle(0);
    } else {
        if (n < 4) {
            fv = approach_quarter_v;
            fa = approach_angle_quarter_v;
            fs = approach_quarter;
        } else {
            fv = approach_half_v;
            fa = approach_angle_half_v;
            fs = approach_half;
        }
        target = camera_cam.target;
        rot = camera_cam.rot;
        len = camera_cam.len;
        r = camera_choose_view();
        switch (camera_cam.interp) {
        case 0:
            camera_view_from_points(&camera_cam.eye, &camera_cam.target, &camera_cam.rot, &camera_cam.len);
            break;
        case 1:
            camera_target_from_view(&camera_cam.eye, &camera_cam.target, &camera_cam.rot, &camera_cam.len);
            break;
        }
        fv((short *)&target, (short *)&camera_cam.target, 3);
        fa((short *)&rot, (short *)&camera_cam.rot, 3);
        len = fs(len, camera_cam.len);
        camera_cam.target = target;
        camera_cam.rot = rot;
        camera_cam.len = len;
    }
    camera_cam.interp = 2;
    return r;
}

// Mode 0's frame.
int camera_update_mode0(void)
{
    int flags, r;

    flags = camera_cam.flags;
    if (flags & 1) {
        if (camera_subject.frames >= 12) {
            camera_cam.flags = flags & ~0x101;
            camera_cam.frames = -1;
            camera_cam.shake = 0;
        }
        r = camera_blend(camera_subject.frames);
        camera_subject.frames++;
        return r;
    }
    return camera_choose_view();
}

// A change of mode or flags starts the blend again.
void camera_check_mode(void)
{
    int mode;

    mode = camera_cam.mode;
    if (mode != camera_last_mode) {
        camera_subject.frames = 0;
        camera_cam.shake = 0;
        if (mode == 0) {
            camera_cam.flags |= 1;
            camera_take_final(&camera_cam.eye, &camera_cam.target, &camera_cam.rot, &camera_cam.len);
        } else if (mode == 1) {
            camera_cam.flags |= 0x100;
            camera_take_final(&camera_cam.eye, &camera_cam.target, &camera_cam.rot, &camera_cam.len);
            if (!(camera_cam.flags & 1)) {
                if (camera_flags_low() & 0x3001E) {
                    camera_subject.v.rot = camera_cam.rot;
                    camera_subject.v.len = camera_cam.len;
                } else {
                    camera_set_subject_rot();
                }
            }
        } else {
            camera_cam.mode = 1;
        }
    }
    if (camera_cam.flags != camera_last_flags) {
        camera_subject.frames = 0;
    }
    camera_last_mode = camera_cam.mode;
    camera_last_flags = camera_cam.flags;
}

// The view shown: the view followed, or moved towards it by the shake's mode; then the screen's shakes.
void camera_update_final(void)
{
    SVECTOR d;

    camera_final.held = 0;
    camera_final.v.len = camera_cam.len;
    camera_final.screen_dist = camera_cam.screen_dist;
    if (!camera_cam.shake) {
        camera_final.v.eye = camera_cam.eye;
        camera_final.v.rot = camera_cam.rot;
        camera_final.v.target = camera_cam.target;
    } else {
        camera_view_from_points(&camera_cam.eye, &camera_cam.target, &camera_cam.rot, &camera_cam.len);
        vec_sub(&camera_cam.eye, &camera_prev_eye, &d);
        vec_add(&d, &camera_final.v.eye, &camera_final.v.eye);
        camera_prev_eye = camera_cam.eye;
        if (camera_cam.shake == 3) {
            approach_frames_v((short *)&camera_final.v.eye, (short *)&camera_cam.eye, camera_cam.frames, 3);
            approach_angle_frames_v((short *)&camera_final.v.rot, (short *)&camera_cam.rot, camera_cam.frames, 3);
        } else if (camera_cam.shake == 1) {
            approach_half_v((short *)&camera_final.v.eye, (short *)&camera_cam.eye, 3);
            approach_angle_half_v((short *)&camera_final.v.rot, (short *)&camera_cam.rot, 3);
        } else if (camera_cam.shake == 2) {
            approach_quarter_v((short *)&camera_final.v.eye, (short *)&camera_cam.eye, 3);
            approach_angle_quarter_v((short *)&camera_final.v.rot, (short *)&camera_cam.rot, 3);
        }
        if (camera_final.v.len > 10000) {
            camera_final.v.len = 10000;
        }
        camera_target_from_view(&camera_final.v.eye, &camera_final.v.target, &camera_final.v.rot, &camera_final.v.len);
        if (--camera_cam.frames < 0) {
            camera_cam.shake = 0;
            camera_cam.frames = -1;
        }
    }
    if (gamed_shake_level >= 255) {
        if (!camera_cam.mode) {
            camera_final.v.eye.vy += rand_around(512) * gamed_shake_frames / 32;
        } else {
            camera_final.v.eye.vy += rand_around(512) * gamed_shake_frames / 128;
        }
    }
    if (!camera_cam.mode) {
        camera_final.v.eye.vy += camera_shake_y;
    } else {
        camera_final.v.eye.vy += camera_shake_y / 4;
    }
    camera_shake_y = 0;
}

// The view shown taken back into a view, unless held.
void camera_take_final(SVECTOR *eye, SVECTOR *target, SVECTOR *rot, int *len)
{
    if (!camera_final.held) {
        *eye = camera_final.v.eye;
        *target = camera_final.v.target;
        camera_view_from_points(eye, target, rot, len);
        camera_final.v.rot = *rot;
    }
}

// The view made whole by its interp: 1 the target from the eye, 2 the eye from the target.
void camera_apply_interp(void)
{
    switch (camera_cam.interp) {
    case 0:
        break;
    case 1:
        camera_target_from_view(&camera_cam.eye, &camera_cam.target, &camera_cam.rot, &camera_cam.len);
        break;
    case 2:
        camera_eye_from_view(&camera_cam.eye, &camera_cam.target, &camera_cam.rot, &camera_cam.len);
        break;
    }
}

// The turn and distance from the eye to the target.
void camera_view_from_points(SVECTOR *eye, SVECTOR *target, SVECTOR *rot, int *len)
{
    SVECTOR d;

    vec_sub(target, eye, &d);
    *len = vec_length(&d);
    rot->vz = 0;
    rot->vy = vec_dir(&d);
    rot->vx = ratan2(-d.vy, SquareRoot0(d.vx * d.vx + d.vz * d.vz));
}

// The target from the eye, the turn and the distance.
void camera_target_from_view(SVECTOR *eye, SVECTOR *target, SVECTOR *rot, int *len)
{
    SVECTOR d;

    vec_from_rot(rot, *len, &d);
    camera_add_sat((short *)eye, (short *)&d, (short *)target);
}

// The eye from the target, the turn and the distance.
void camera_eye_from_view(SVECTOR *eye, SVECTOR *target, SVECTOR *rot, int *len)
{
    SVECTOR d;

    vec_from_rot(rot, *len, &d);
    camera_sub_sat((short *)target, (short *)&d, (short *)eye);
}

// The subject's turn and distance: the defaults, or the stage view's while flag 0x20 is set.
void camera_set_subject_rot(void)
{
    if (!(camera_cam.flags & 0x20)) {
        camera_subject.v.len = camera_default_len;
        camera_subject.v.rot = camera_default_rot;
    } else {
        camera_subject.v.len = camera_stage.v.len;
        camera_subject.v.rot = camera_stage.v.rot;
    }
}

void camera_set_callback(int i, void (*func)(void))
{
    camera_cam.funcs[i] = func;
}

// Stage camera n (-1 none) becomes the stage view, moved to by camera from's speed.
void camera_select(int n, int from)
{
    camera_entry *e;
    int flags, type;

    flags = camera_cam.flags;
    camera_cam.flags = flags & ~0x3C;
    if (n == -1) {
        if (!(flags & 2)) {
            camera_set_subject_rot();
        }
    } else {
        e = &camera_entries[n];
        type = e->type;
        if (type == 0) {
            camera_cam.flags = (flags & ~0x3C) | 0x20;
            camera_subject.v.rot.vx = e->rot.vx;
            camera_subject.v.rot.vy = e->rot.vy;
            camera_subject.v.rot.vz = 0;
            camera_stage.v.target = camera_subject.v.target;
            camera_stage.v.rot = camera_subject.v.rot;
            camera_stage.v.len = camera_subject.v.len = e->rot.vz;
            camera_eye_from_view(&camera_stage.v.eye, &camera_stage.v.target, &camera_stage.v.rot, &camera_stage.v.len);
        } else {
            switch (e->mode) {
            case 0:
                camera_stage.v.eye = e->pos;
                camera_stage.v.target = e->rot;
                camera_view_from_points(&camera_stage.v.eye, &camera_stage.v.target, &camera_stage.v.rot, &camera_stage.v.len);
                break;
            case 1:
                camera_stage.v.eye = e->pos;
                camera_stage.v.rot.vx = e->rot.vx;
                camera_stage.v.rot.vy = e->rot.vy;
                camera_stage.v.rot.vz = 0;
                camera_stage.v.len = e->rot.vz;
                camera_target_from_view(&camera_stage.v.eye, &camera_stage.v.target, &camera_stage.v.rot, &camera_stage.v.len);
                break;
            case 2:
                camera_stage.v.target = e->pos;
                camera_stage.v.rot.vx = e->rot.vx;
                camera_stage.v.rot.vy = e->rot.vy;
                camera_stage.v.rot.vz = 0;
                camera_stage.v.len = e->rot.vz;
                camera_eye_from_view(&camera_stage.v.eye, &camera_stage.v.target, &camera_stage.v.rot, &camera_stage.v.len);
                break;
            }
            camera_stage.v.eye.pad = e->flags | (e->pos.pad << 2);
            camera_stage.f20 = 0;
            if (type == 1) {
                camera_cam.flags |= 0x10;
            } else if (type == 2) {
                camera_cam.flags |= 8;
            } else {
                camera_cam.flags |= 4;
            }
        }
    }
    if (camera_cam.mode == 1 || display_hold > 0) {
        camera_cam.shake = 0;
        camera_cam.frames = -1;
    } else if (from < 0) {
        camera_cam.shake = 2;
        camera_cam.frames = 30;
    } else {
        e = &camera_entries[from];
        camera_cam.shake = camera_speeds[e->speed][0];
        camera_cam.frames = camera_speeds[e->speed][1];
    }
}

// The traps' messages to the camera (0xC356): 0xD5CC a stage camera left, 0x0DD2 entered.
void camera_messages(void)
{
    message *msgs, *m;
    int n, k, out, bit, i;

    n = message_receive(0xC356, &msgs);
    if (!n) {
        return;
    }
    out = 0;
    for (m = msgs, k = n; k > 0; k--, m++) {
        i = m->data[0];
        if (m->data[1] == 0xD5CC) {
            bit = 1 << i;
            out |= bit;
            camera_traps &= ~bit;
            printf("[%d]cam out %d\n", gv_frame_count, i);
        }
    }
    for (m = msgs, k = n; k > 0; k--, m++) {
        i = m->data[0];
        if (m->data[1] == 0x0DD2) {
            bit = 1 << i;
            camera_traps |= bit;
            if ((out >> i) & 1) {
                camera_on &= ~bit;
            }
            printf("[%d]cam in %d\n", gv_frame_count, i);
        }
    }
}

// The stage camera the traps ask for (the highest set), when that changes; whether it did.
int camera_choose(actor *unused)
{
    int m, diff, i, from;
    unsigned int b;

    m = camera_traps;
    if (gamed_alert_phase == 3) {
        if (camera_cam.alert_from < 8) {
            m &= -1 << camera_cam.alert_from;
        }
        if (camera_held) {
            m &= ~camera_held;
        }
    }
    diff = m ^ camera_on;
    if (!diff) {
        return 0;
    }
    camera_on = m;
    for (b = 1, i = 0; i < 7; i++, b <<= 1) {
        if (diff & b) {
            break;
        }
    }
    for (diff = m, b = 0x80, from = i, i = 7; i >= 0; i--, b >>= 1) {
        if (diff & b) {
            if (camera_entries[i].type != -1) {
                break;
            }
            camera_traps &= ~b;
        }
    }
    camera_take_final(&camera_cam.eye, &camera_cam.target, &camera_cam.rot, &camera_cam.len);
    camera_select(i, from);
    printf("[%d]change camera %d\n", gv_frame_count, i);
    GM_GameStatus &= ~0x40;
    if (camera_entries[i].rot.pad & 1) {
        GM_GameStatus |= 0x40;
    }
    return 1;
}

// A target kept near the subject's eye and moved to it, within the second bounds.
void camera_follow_target(SVECTOR *p)
{
    SVECTOR v;
    SVECTOR *eye;

    v = *p;
    eye = &camera_subject.v.eye;
    if (display_hold > 0) {
        *p = *eye;
    } else {
        camera_clamp_near(&v, eye);
        approach_quarter_v((short *)p, (short *)&v, 3);
    }
    camera_clamp_target(p, (camera_cam.flags >> 5) & 1);
}

// Everything moved by v (the map's move).
void camera_shift(SVECTOR *v)
{
    camera_cam.shift = *v;
    camera_cam.shift.pad = 1;
    vec_add(&camera_final.v.eye, v, &camera_final.v.eye);
    vec_add(&camera_final.v.target, v, &camera_final.v.target);
    vec_add(&camera_cam.eye, v, &camera_cam.eye);
    vec_add(&camera_cam.target, v, &camera_cam.target);
    vec_add(&camera_subject.f1C, v, &camera_subject.f1C);
    vec_add(&camera_subject.v.eye, v, &camera_subject.v.eye);
    vec_add(&camera_subject.v.target, v, &camera_subject.v.target);
    vec_add(&camera_prev_eye, v, &camera_prev_eye);
}

// The camera's actor, each frame.
void camera_act(actor *a)
{
    int changed, n;

    if (GM_GameStatus < 0) {
        return;
    }
    if (!actor_pause_mask) {
        camera_messages();
        changed = camera_choose(a);
        camera_check_mode();
        if (camera_cam.mode == 1) {
            camera_update_mode1();
            camera_apply_interp();
        } else {
            n = camera_update_mode0();
            camera_apply_interp();
            if (n > 0) {
                camera_clamp_eye(n - 1);
            }
        }
        if (changed) {
            camera_prev_eye = camera_cam.eye;
        }
        camera_update_final();
    }
    display_look_at(&chanl_channels[1], &camera_final.v.eye, &camera_final.v.target, camera_final.screen_dist);
}

// The camera's actor, and its start.
void *camera_start(void)
{
    actor *a;

    a = actor_new(2, sizeof(actor));
    if (a) {
        actor_set_routines(a, camera_act, 0, "camera.c");
    }
    camera_cam.screen_dist = 320;
    camera_final.screen_dist = 320;
    camera_on = 0;
    camera_traps = 0;
    camera_cam.mode = 0;
    camera_last_mode = 0;
    camera_cam.flags = 0;
    camera_last_flags = 0;
    camera_cam.shift.pad = 0;
    camera_subject.v.len = 10000;
    camera_cam.len = 10000;
    camera_final.v.len = 10000;
    camera_set_subject_rot();
    camera_subject.rot2.vx = 0;
    camera_subject.rot2.vy = 2048;
    camera_subject.rot2.vz = 0;
    return a;
}

// For a new stage: no bounds, the default turn, no stage cameras.
void camera_reset(void)
{
    int i;

    camera_cam.alert_from = 100;
    camera_cam.max[0].vx = 32767;
    camera_cam.max[0].vy = 32767;
    camera_cam.max[0].vz = 32767;
    camera_cam.min[0].vx = -32767;
    camera_cam.min[0].vy = -32767;
    camera_cam.min[0].vz = -32767;
    camera_cam.max2[0].vx = 32767;
    camera_cam.max2[0].vy = 32767;
    camera_cam.max2[0].vz = 32767;
    camera_cam.max[1].vx = 32767;
    camera_cam.max[1].vy = 32767;
    camera_cam.max[1].vz = 32767;
    camera_cam.max2[1].vx = 32767;
    camera_cam.max2[1].vy = 32767;
    camera_cam.max2[1].vz = 32767;
    camera_default_rot.vx = 640;
    camera_cam.min2[0].vx = -32767;
    camera_cam.min2[0].vy = -32767;
    camera_cam.min2[0].vz = -32767;
    camera_cam.min[1].vx = -32767;
    camera_cam.min[1].vy = -32767;
    camera_cam.min[1].vz = -32767;
    camera_cam.min2[1].vx = -32767;
    camera_cam.min2[1].vy = -32767;
    camera_cam.min2[1].vz = -32767;
    camera_default_rot.vy = 2048;
    camera_default_rot.vz = 0;
    for (i = 0; i < 8; i++) {
        camera_entries[i].type = -1;
    }
    camera_held = 0;
}

void camera_subject_target_to_eye(void)
{
    camera_subject.v.target = camera_subject.v.eye;
}

// Stage camera i's flags: bit 1 keeps it in the alert.
void camera_set_entry_flags(int i, int flags)
{
    if (flags & 2) {
        flags = 1 << i;
    } else {
        flags = 0;
    }
    camera_held = (camera_held & ~(1 << i)) | flags;
}

// Bounds i of the eye.
void camera_set_bounds(SVECTOR *min, SVECTOR *max, int i)
{
    if (!min || !max) {
        assertion_failed("camera.c", 1528);
    }
    camera_cam.min[i] = *min;
    camera_cam.max[i] = *max;
}

// Second bounds i, of the target.
void camera_set_bounds2(SVECTOR *min, SVECTOR *max, int i)
{
    if (!min || !max) {
        assertion_failed("camera.c", 1541);
    }
    camera_cam.min2[i] = *min;
    camera_cam.max2[i] = *max;
}

void camera_set_default_rot(SVECTOR *rot)
{
    camera_default_rot = *rot;
    camera_set_subject_rot();
}

void camera_set_default_len(int len)
{
    camera_default_len2 = len;
    camera_default_len = len;
    camera_set_subject_rot();
}

void camera_clear_on(void)
{
    camera_on = 0;
}

void camera_set_shake(int shake, int frames)
{
    camera_cam.shake = shake;
    camera_cam.frames = frames;
    camera_prev_eye = camera_cam.eye;
}

// A shake, and the view handed to the callback.
void camera_set_shake_held(int shake, int frames)
{
    camera_set_shake(shake, frames);
    camera_cam.flags |= 2;
}

// The callback's view given back.
void camera_release(void)
{
    if (!camera_cam.mode) {
        camera_subject.v.eye = camera_subject.v.target = camera_cam.target;
    }
    camera_cam.flags &= ~2;
}

void camera_clamp_eye_to(int i)
{
    camera_clamp_eye(i);
}

void camera_clamp_target_to(int i)
{
    camera_clamp_target(&camera_cam.target, i);
}

// The camera behind a trap area given up.
void camera_trap_clear(void)
{
    if (GM_GameStatus & 0x10) {
        GM_GameStatus &= ~0x10;
        camera_traps &= ~8;
        camera_on |= 8;
    }
    camera_area_frames = 0;
    camera_last_area = 0;
}

// Behind a trap area (unless the alert is on and var_link[13] bit 0x100 clear), after ten frames stage
// camera 3 is set from the area's six values.
void camera_trap_check(hzd_handler *hzd, SVECTOR *pos)
{
    hzd_named *area;
    unsigned short *p;

    if (((unsigned short)var_link[13] & 0x100) || gamed_alert_phase != 3) {
        area = HZD_CheckBehindTrap(hzd, pos);
        if (area) {
            if (camera_last_area == area) {
                return;
            }
            if (++camera_area_frames < 10) {
                return;
            }
            p = (unsigned short *)area->name;
            camera_entries[3].type = 1;
            camera_last_area = area;
            camera_entries[3].speed = 2;
            camera_entries[3].mode = 0;
            camera_entries[3].flags = 2;
            camera_entries[3].pos.pad = pad_get_angle();
            camera_entries[3].rot.vx = p[0];
            camera_entries[3].rot.vy = p[1];
            camera_entries[3].rot.vz = p[2];
            camera_traps |= 8;
            camera_entries[3].pos.vx = p[3];
            camera_on &= ~8;
            camera_entries[3].pos.vy = p[4];
            GM_GameStatus |= 0x10;
            camera_entries[3].pos.vz = p[5];
            return;
        }
    }
    camera_trap_clear();
}
