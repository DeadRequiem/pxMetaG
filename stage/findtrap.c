// Discovery trap: once armed ("enter"), if the player holds button 0x10 in camera mode 1 with the 'p' point in the
// screen box 's', the view turns to the point with the pads held and 'e' runs; "end" turns it back.
#include "sdk.h"
#include "actor.h"
#include "pad.h"
#include "control.h"
#include "camera.h"
#include "chanl.h"
#include "display.h"
#include "geom.h"
#include "approach.h"
#include "gamed.h"
#include "rmissile.h"
#include "gcl.h"
#include "util.h"
#include "stageutil.h"

typedef struct {
    actor head;
    int map;
    int name;
    SVECTOR pos;                        // 'p'; pad 1 while it is in the box
    SVECTOR size;                       // 's' (160, 112): the box's half sizes on screen
    int proc;                           // 'e'
    int state;                          // 1 armed, 2 turning to it, 4 turned, 8 turning back
    int frames;                         // 'w'
    char unknown_44[8];
} findtrap_work;

extern int GM_GameStatus;               // gamed.c's
// In each stage's data:
extern unsigned short findtrap_messages[3];     // "enter", "come out", "end" in Japanese
extern char findtrap_file[];            // "findtrap.c"
extern SVECTOR findtrap_rot;            // the view's turn to the point
extern int findtrap_frames;             // to the end of the turn
extern int findtrap_turned;             // 1 once turned to the point
extern SVECTOR findtrap_rot2;           // camera_subject.rot2 when it began; not read
extern SVECTOR findtrap_player_rot;     // the player's turn when it began, kept while it turns back
extern pad_state findtrap_pads[2];      // the pads when it began, given back at the end
extern int findtrap_cam_flag;           // camera_cam.flags & 0x200 when it began
extern void (*findtrap_cam_func)(void); // camera_cam.funcs[0] when it began


void camera_set_callback(int i, void (*func)(void));    // camera.c's

void findtrap_turn(void);
void findtrap_turn_back(void);

void findtrap_act(findtrap_work *work)
{
    MATRIX m;
    DVECTOR xy;
    long p[2];                          // both outputs go to p[0]
    SVECTOR d;                          // also the procedure's arguments

    GM_CurrentMap = work->map;
    switch (message_which(work->name, 3, findtrap_messages)) {
    case 0:
        if (work->state == 0) {
            work->state = 1;
        }
        break;
    case 1:
        work->state = 0;
        break;
    case 2:
        work->state = 8;
        camera_set_callback(0, findtrap_turn_back);
        findtrap_frames = work->frames;
        break;
    }
    if (work->state & 1) {
        if (work->state == 1 && camera_cam.mode == 1 && !(camera_cam.flags & 0x100) && (pads[0].status & 0x10) &&
            !rmissile.on) {
            m = chanl_channels[1].view;
            display_squash(&m);
            geom_set_matrix(&m);
            RotTransPers(&work->pos, (long *)&xy, p, p);
            if (xy.vx < work->size.vx && -work->size.vx < xy.vx && xy.vy < work->size.vy &&
                -work->size.vy < xy.vy) {
                work->pos.pad = 1;
            } else {
                work->pos.pad = 0;
            }
            if (work->pos.pad) {
                work->state |= 2;
                GM_GameStatus |= 0x40000000;
                pad_fixed.pad[0] = pads[0].status & 0x10;
                findtrap_cam_flag = camera_cam.flags & 0x200;
                findtrap_cam_func = camera_cam.funcs[0];
                camera_set_callback(0, findtrap_turn);
                camera_cam.flags |= 0x200;
                vec_sub(&work->pos, &camera_cam.eye, &d);
                findtrap_rot.vz = 0;
                findtrap_rot.vy = vec_dir(&d) & 0xFFF;
                findtrap_rot.vx = ratan2(-d.vy, SquareRoot0(d.vx * d.vx + d.vz * d.vz)) & 0xFFF;
                findtrap_turned = 0;
                camera_subject.rot2.vy &= 0xFFF;
                findtrap_frames = work->frames;
                findtrap_rot2 = camera_subject.rot2;
                findtrap_player_rot = gamed_player_control->rot;
                findtrap_pads[0] = pads[0];
                findtrap_pads[1] = pads[1];
            }
        }
        if ((work->state & 2) && findtrap_turned) {
            ((script_args *)&d)->argc = 0;
            ((script_args *)&d)->argv = 0;
            GCL_ExecProc(work->proc, (script_args *)&d);
            work->state = (work->state & ~2) | 4;
        }
    }
}

// Does not take back the camera callback, the camera's saved state or the pads (open-items.md).
void findtrap_die(findtrap_work *work)
{
    GM_GameStatus &= ~0x40000000;
    camera_cam.flags &= ~0x200;
}

int findtrap_init(findtrap_work *work, int name, int where)
{
    work->name = name;
    GM_CurrentMap = where;
    work->map = where;
    option_vector0('p', &work->pos);
    work->proc = option_int0('e');
    option_vector('s', 160, 112, 0, &work->size);
    work->size.vy = work->size.vy;      // a no-op, as in the original
    work->frames = option_int0('w');
    return 0;
}

void *findtrap_new(int name, int where)
{
    findtrap_work *work;

    work = actor_new(5, sizeof(findtrap_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)findtrap_act, (actor_routine)findtrap_die, findtrap_file);
        if (findtrap_init(work, name, where) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}

// The camera's callback while it turns to the point: only in the count's last 16, which then falls two a frame.
void findtrap_turn(void)
{
    int n;

    n = findtrap_frames;
    if (n >= 0) {
        if (n < 16) {
            findtrap_frames = n - 1;
            camera_cam.rot.vy &= 0xFFF;
            camera_cam.rot.vx &= 0xFFF;
            approach_angle_frames_v((short *)&camera_cam.rot, (short *)&findtrap_rot, n, 3);
        }
        camera_cam.interp = 1;
        if (--findtrap_frames < 0) {
            findtrap_turned = 1;
        }
    }
}

// The camera's callback while it turns back, as findtrap_turn; at the end the pads and the camera's state are
// given back.
void findtrap_turn_back(void)
{
    int n;

    n = findtrap_frames;
    if (n < 16) {
        findtrap_frames = n - 1;
        camera_cam.rot.vy &= 0xFFF;
        camera_cam.rot.vx &= 0xFFF;
        approach_angle_frames_v((short *)&camera_cam.rot, (short *)&camera_subject.rot2, n, 3);
    }
    gamed_player_control->rot = findtrap_player_rot;
    camera_cam.interp = 1;
    if (--findtrap_frames < 0) {
        findtrap_turned = 0;
        GM_GameStatus &= ~0x40000000;
        camera_cam.flags &= ~0x200;
        camera_set_callback(0, 0);
        pads[0] = findtrap_pads[0];
        pads[1] = findtrap_pads[1];
        camera_cam.flags |= findtrap_cam_flag;
        camera_cam.funcs[0] = findtrap_cam_func;
    }
}
