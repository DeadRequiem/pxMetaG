// Life raise: the life (var_link[11]) goes up 'c' a frame, 'l' in all, the most (var_link[12]) with it; then the
// most alone up to 'm', and the 'e' procedure runs. Sound 126 every 12 frames; the life bar is shown meanwhile.
#include "sdk.h"
#include "actor.h"
#include "gcl.h"
#include "sound.h"

typedef struct {
    actor head;
    int max;                            // the 'm' option: the most to reach
    int step;                           // the 'c' option (8): added to the life a frame, at most what is left
    int max_step;                       // the same, added to the most a frame once the life is done
    int proc;                           // the 'e' option: run at the end, or 0
    int unknown_30;
    int left;                           // the 'l' option: life still to add
    int time;                           // frames toward the next sound
} life_up_work;

extern int GM_GameStatus;
extern int gv_frame_time;               // gvd.c's
// In each stage's data:
extern char life_up_file[];             // "life_up.c"

void life_up_act(life_up_work *work)
{
    GM_GameStatus |= 0x8000;
    if (work->left <= 0) {
        var_link[12] += work->max_step;
        if (var_link[12] > work->max) {
            var_link[12] = work->max;
        }
    }
    if (work->left < work->step) {
        work->step = work->left;
    }
    var_link[11] += work->step;
    work->left -= work->step;
    if (var_link[11] > work->max) {
        var_link[11] = work->max;
    }
    if (var_link[11] > var_link[12]) {
        var_link[12] = var_link[11];
    }
    work->time += gv_frame_time;
    if (work->time >= 12) {
        work->time -= 12;
        sound_play_at(0, 126);
    }
    if (var_link[12] == work->max) {
        if (work->proc) {
            GCL_ExecProc(work->proc, 0);
        }
        GV_DestroyActor(&work->head);
    }
}

void life_up_die(life_up_work *work)
{
    GM_GameStatus &= 0xEFFF7FFF;
}

int life_up_init(life_up_work *work, int name, int map)
{
    if (GCL_GetOption('m')) {
        work->max = parse_int(parse_next());
    }
    if (GCL_GetOption('e')) {
        work->proc = parse_int(parse_next());
    }
    if (GCL_GetOption('c')) {
        work->step = parse_int(parse_next());
    } else {
        work->step = 8;
    }
    if (GCL_GetOption('l')) {
        work->left = parse_int(parse_next());
    } else {
        work->left = work->max - var_link[11];
    }
    work->max_step = work->step;
    GM_GameStatus |= 0x10008000;
    return 0;
}

void *life_up_new(int name, int map)
{
    life_up_work *work;

    work = actor_new(2, sizeof(life_up_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)life_up_act, (actor_routine)life_up_die, life_up_file);
        if (life_up_init(work, name, map) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}
