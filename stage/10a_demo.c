// A demo camera (s10a and s10ar): through the sniper sight, a swaying view eases from 10000 above the player to the
// player, then to (1000, -29000, 20500); at frame 190 it ends, giving back what it put away, and runs 'p'.
#include "sdk.h"
#include "actor.h"
#include "pad.h"
#include "camera.h"
#include "display.h"
#include "control.h"
#include "sound.h"
#include "gcl.h"

typedef struct {
    actor head;
    int name;                           // not read in this file
    int map;
    SVECTOR eye;
    SVECTOR goal;
    SVECTOR at;                         // eases towards goal
    char unknown_40[0x50 - 0x40];
    int frame;
    int item;                           // the weapon and item as they were
    int weapon;
    int proc;
} s10a_demo_work;

extern int gv_frame_count;
extern int GM_GameStatus;
extern SVECTOR gamed_player_pos;        // gamed.c's
extern struct dg_chanl D_800B416C;      // chanl_channels[1]
// In each stage's data:
extern char s10a_demo_file[];           // "10a_demo.c"

void *rfsight_new_demo(void);

// a moved one nth of the way to b.
void s10a_demo_ease(SVECTOR *a, SVECTOR *b, int n)
{
    a->vx = (a->vx * (n - 1) + b->vx) / n;
    a->vy = (a->vy * (n - 1) + b->vy) / n;
    a->vz = (a->vz * (n - 1) + b->vz) / n;
}

void s10a_demo_look(s10a_demo_work *work)
{
    SVECTOR eye;
    SVECTOR mid;
    SVECTOR at;

    pads[0].press = pads[0].status &= ~0x1000;
    pads[1].press = pads[1].status &= ~0x1000;
    at.vy = work->at.vy + (rsin(gv_frame_count * 64) - rsin(gv_frame_count * 31) / 2 -
                           rsin(gv_frame_count * 180) / 2) / 32;
    at.vx = work->at.vx + (rsin(gv_frame_count * 23) - rsin(gv_frame_count * 45) / 2 -
                           rsin(gv_frame_count * 139) / 2) / 32;
    at.vz = work->at.vz;
    eye = work->eye;
    mid.vx = eye.vx + (at.vx - eye.vx) / 8;
    mid.vy = eye.vy + (at.vy - eye.vy) / 8;
    mid.vz = eye.vz + (at.vz - eye.vz) / 8;
    display_look_at(&D_800B416C, &eye, &mid, 5000);
    camera_final.v.eye = eye;
    camera_final.v.target = mid;
    camera_cam.shake = 0;
    camera_cam.screen_dist = 5000;
}

void s10a_demo_act(s10a_demo_work *work)
{
    GM_CurrentMap = work->map;
    if (gv_frame_count % 60 == 0) {
        sound_play_with(0, 63, 135);
    }
    if (work->frame == 0) {
        work->item = D_800B7534.item;
        work->weapon = D_800B7534.weapon;
        if (D_800B7534.item == 1 || D_800B7534.item == 12 || D_800B7534.item == 5 || D_800B7534.item == 6) {
            D_800B7534.item = -1;
        }
        if (D_800B7534.weapon == 9 || D_800B7534.weapon == 4) {
            D_800B7534.weapon = -1;
        }
        work->at = gamed_player_pos;
        work->at.vy += 10000;
        work->goal = work->at;
    } else if (work->frame < 20) {
        work->goal = gamed_player_pos;
        s10a_demo_ease(&work->at, &work->goal, 16);
    } else if (work->frame < 100) {
        work->goal = gamed_player_pos;
        s10a_demo_ease(&work->at, &work->goal, 8);
    } else if (work->frame < 190) {
        work->goal.vx = 1000;
        work->goal.vy = -29000;
        work->goal.vz = 20500;
        s10a_demo_ease(&work->at, &work->goal, 8);
    } else {
        GV_DestroyActor(&work->head);
    }
    s10a_demo_look(work);
    work->frame++;
}

void s10a_demo_die(s10a_demo_work *work)
{
    GM_GameStatus &= ~0x10000000;
    if (work->weapon == 9 || work->weapon == 4) {
        D_800B7534.weapon = work->weapon;
    }
    if (work->item == 1 || work->item == 12 || work->item == 5 || work->item == 6) {
        D_800B7534.item = work->item;
    }
    GCL_ForceExecProc(work->proc, 0);
}

// 'p' a procedure run when it ends.
int s10a_demo_init(s10a_demo_work *work, int name, int map)
{
    unsigned char *opt;

    work->name = name;
    work->map = map;
    GM_CurrentMap = map;
    opt = GCL_GetOption('p');
    if (opt) {
        work->proc = parse_int(opt);
    }
    work->eye.vy = -28000;
    work->frame = 0;
    work->eye.vx = 0;
    work->eye.vz = -23000;
    rfsight_new_demo();
    GM_GameStatus |= 0x10000000;
    GM_GameStatus |= 0x4A0000;
    return 0;
}

void *s10a_demo_new(int name, int map)
{
    s10a_demo_work *work;

    work = actor_new(4, sizeof(s10a_demo_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)s10a_demo_act, (actor_routine)s10a_demo_die, s10a_demo_file);
        if (s10a_demo_init(work, name, map) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}
