// A stretch of water ('b'): splashes and a noise as the player goes in and out; the proc 'e' told as the head and the
// camera go under and come up (the camera under, outside crawlspaces, 20 frames a second); grenades in it go out.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "prim.h"
#include "chanl.h"
#include "dgd.h"
#include "geom.h"
#include "object.h"
#include "control.h"
#include "camera.h"
#include "gamed.h"
#include "gcl.h"
#include "sound.h"
#include "stageutil.h"

typedef struct {
    actor head;
    int map;
    int name;
    SVECTOR box[2];                     // 'b': low and high corners; box[1].vy the surface
    CVECTOR colour;                     // 'c': the view's tint under it
    int body_in;
    int splash;                         // a big splash on the next way in
    int quiet;                          // 's': no noise
    int head_in;                        // the head, or in a crawlspace the view's eye
    int eye_in;                         // the camera's eye
    int proc;                           // 'e'
} wt_area_work;

extern int gamed_over_state;
extern gm_object *player_object;
extern control *tenage_ctrls[16];
extern int tenage_count;
extern SVECTOR noise_pos;
// In each stage's data:
extern unsigned short wt_area_messages[2];  // 0x43D3 a splash next time, 0x4235 none (words not found)
extern SVECTOR wt_area_front;               // (0, 0, 100)
extern char wt_area_file[];                 // "wt_area.c"

void splash2_fan(int dir, SVECTOR *pos, int no_ripple);
void *ripple_new(MATRIX *place, int size);
void *wt_view_new_box(int name, int map, SVECTOR *box, CVECTOR *colour);

// A noise unless a louder or longer one is on.
static __inline__ void wt_area_noise(int level, int frames, SVECTOR *pos)
{
    if (level < gamed_noise_level) {
        return;
    }
    if (level == gamed_noise_level && frames < gamed_noise_frames) {
        return;
    }
    noise_pos = *pos;
    gamed_noise_level = level;
    gamed_noise_frames = frames;
}

// Whether p lies inside the box (its edges outside).
int wt_area_in_box(SVECTOR *box, SVECTOR *p)
{
    if (p->vx > box[0].vx && p->vx < box[1].vx && p->vy > box[0].vy && p->vy < box[1].vy &&
        p->vz > box[0].vz && p->vz < box[1].vz) {
        return 1;
    }
    return 0;
}

void wt_area_proc_run_arg(int proc, int arg)
{
    script_args args;
    int value;

    value = arg;
    if (proc) {
        args.argc = 1;
        args.argv = &value;
        GCL_ExecProc(proc, &args);
    }
}

void wt_area_act(wt_area_work *work)
{
    SVECTOR pos;
    MATRIX place;
    control **t;
    int i;
    int in;

    place = prim_identity;
    switch (message_which(work->name, 2, wt_area_messages)) {
    case 0:
        work->splash = 1;
        break;
    case 1:
        work->splash = 0;
        break;
    }
    if (!gamed_player_control) {
        return;
    }
    in = wt_area_in_box(work->box, &gamed_player_control->pos);
    if (!work->body_in) {
        if (in) {
            pos = gamed_player_control->pos;
            pos.vy = work->box[1].vy;
            if (work->splash) {
                splash2_fan(gamed_player_control->rot.vy + 2048, &pos, 0);
                sound_play_at(&pos, 176);
                if (!work->quiet) {
                    wt_area_noise(100, 2, &pos);
                }
                work->splash = 0;
            } else {
                sound_play_at(&pos, 177);
            }
            work->body_in = 1;
            gamed_flags |= 0x1000000;   // wet steps and falls (snakestate.c)
        }
    } else if (!in) {
        pos = gamed_player_control->pos;
        pos.vy = work->box[1].vy;
        sound_play_at(&pos, 177);
        if (!work->quiet) {
            wt_area_noise(100, 2, &pos);
        }
        work->body_in = 0;
        gamed_flags &= ~0x1000000;
    }
    pos = gamed_player_control->pos;
    if (gamed_flags & 2) {              // in a crawlspace
        pos = camera_subject.v.eye;
    } else if (gamed_flags & 0x40) {    // lying down
        pos.vy += 320;
    } else {
        pos.vy = player_object->objs->parts[6].world.t[1];
    }
    in = wt_area_in_box(work->box, &pos);
    if (!work->head_in) {
        if (in) {
            wt_area_proc_run_arg(work->proc, 0x2A74);
            work->head_in = 1;
        }
    } else if (!in && !gamed_over_state) {
        geom_place(&pos, &gamed_player_control->rot);
        geom_transform(&wt_area_front, &pos, 1);
        sound_play_at(&pos, 179);
        wt_area_proc_run_arg(work->proc, 0xF26E);
        work->head_in = 0;
    }
    pos.vx = chanl_channels[1].eye.t[0];
    pos.vy = chanl_channels[1].eye.t[1];
    pos.vz = chanl_channels[1].eye.t[2];
    in = wt_area_in_box(work->box, &pos);
    if (!work->eye_in) {
        if (in) {
            sound_play_with(0, 63, 178);
            wt_area_proc_run_arg(work->proc, 0xF6D8);
            work->eye_in = 1;
            if (!(gamed_flags & 2)) {
                dgd_vblanks = 3;
            }
        }
    } else if (!in) {
        sound_send(0xFF0000FE, 0);
        wt_area_proc_run_arg(work->proc, 0xBED3);
        work->eye_in = 0;
        dgd_vblanks = 2;
    }
    if (tenage_count) {
        for (t = tenage_ctrls, i = 16; i > 0; i--, t++) {
            if (*t && wt_area_in_box(work->box, &(*t)->pos)) {
                place.t[0] = (*t)->pos.vx;
                place.t[1] = work->box[1].vy;
                place.t[2] = (*t)->pos.vz;
                ripple_new(&place, 2048);
                (*t)->pos.pad = 1;
            }
        }
    }
}

void wt_area_die(wt_area_work *work)
{
}

int wt_area_init(wt_area_work *work, int name, int map)
{
    work->colour.r = 100;
    work->colour.g = 128;
    work->colour.b = 120;
    if (GCL_GetOption('b')) {
        parse_vector(parse_next(), (short *)&work->box[0]);
        parse_vector(parse_next(), (short *)&work->box[1]);
    }
    if (GCL_GetOption('c')) {
        work->colour.r = parse_int(parse_next());
        work->colour.g = parse_int(parse_next());
        work->colour.b = parse_int(parse_next());
    }
    work->quiet = option_int0('s');
    work->proc = option_int0('e');
    wt_view_new_box(name, map, work->box, &work->colour);
    return 0;
}

void *wt_area_new(int name, int map)
{
    wt_area_work *work;

    work = actor_new(5, sizeof(wt_area_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)wt_area_act, (actor_routine)wt_area_die, wt_area_file);
        if (wt_area_init(work, name, map) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        work->map = map;
        work->name = name;
    }
    return work;
}
