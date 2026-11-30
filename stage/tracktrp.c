// Truck trap: on from a trap's "in" (0x0DD2) to its "out" (0xD5CC); once the player has kept still for 't' frames
// wearing a cardboard box (items 2 to 4), runs the 'e' option's proc for that box, every frame after.
#include "sdk.h"
#include "actor.h"
#include "pad.h"
#include "gcl.h"
#include "stageutil.h"

typedef struct {
    actor head;
    int where;
    int name;
    int limit;                          // the 't' option, 90 if not given
    int on;
    int time;                           // frames kept still
    SVECTOR pos;                        // where the player was
    int item;                           // the box worn, or -1
    int procs[3];                       // the 'e' option's, by box
    char unknown_4C[4];
} tracktrp_work;

extern int GM_GameStatus;
extern int gamed_alert_phase;
extern SVECTOR gamed_player_pos;
// In each stage's data:
extern unsigned short tracktrp_messages[2];     // 0x0DD2, 0xD5CC: "go in", "come out" (in Japanese)
extern char tracktrp_file[];                    // "tracktrp.c"


void tracktrp_act(tracktrp_work *work)
{
    int proc;

    switch (message_which(work->name, 2, tracktrp_messages)) {
    case 0:
        work->on = 1;
        work->item = -1;
        work->time = 0;
        work->pos = gamed_player_pos;
        break;
    case 1:
        work->on = 0;
        break;
    }
    if (work->on) {
        if (var_link[15] == work->item && var_link[15] != -1) {
            if (pads[0].status & 0xF013) {
                work->time = 0;
                work->pos = gamed_player_pos;
            }
            if (gamed_player_pos.vx != work->pos.vx || gamed_player_pos.vy != work->pos.vy ||
                gamed_player_pos.vz != work->pos.vz) {
                work->time = 0;
                work->pos = gamed_player_pos;
            }
            if (gamed_alert_phase) {
                work->time = 0;
            }
            if (GM_GameStatus & 0x10000000) {
                work->time = 0;
            }
            if (work->time > work->limit) {
                proc = 0;
                switch (work->item) {
                case 2:
                    proc = work->procs[0];
                    break;
                case 3:
                    proc = work->procs[1];
                    break;
                case 4:
                    proc = work->procs[2];
                    break;
                }
                if (proc) {
                    GCL_ExecProc(proc, 0);
                } else {
                    work->time = 0;
                }
            }
            work->time++;
        } else {
            if (var_link[15] == 2 || var_link[15] == 3 || var_link[15] == 4) {
                work->item = var_link[15];
            } else {
                work->item = -1;
            }
            work->time = 0;
            work->pos = gamed_player_pos;
        }
    }
}

void tracktrp_die(tracktrp_work *work)
{
}

int tracktrp_init(tracktrp_work *work, int name, int where)
{
    work->limit = option_int('t', 90);
    if (GCL_GetOption('e')) {
        work->procs[0] = parse_int(parse_next());
        work->procs[1] = parse_int(parse_next());
        work->procs[2] = parse_int(parse_next());
    }
    return 0;
}

void *tracktrp_new(int name, int where)
{
    tracktrp_work *work;

    work = actor_new(5, sizeof(tracktrp_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)tracktrp_act, (actor_routine)tracktrp_die, tracktrp_file);
        if (tracktrp_init(work, name, where) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        work->where = where;
        work->name = name;
    }
    return work;
}
