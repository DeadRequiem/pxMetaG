// Sounds on the player's motion: while gamed_flags bit 2 is set and the player's action is 'm', each frame listed
// in 's' (frame and sound pairs) plays its sound at the player.
#include "sdk.h"
#include "actor.h"
#include "gcl.h"
#include "mem.h"
#include "error.h"
#include "control.h"
#include "gamed.h"
#include "sound.h"

typedef struct {
    int frame;
    int se;
} motse_pair;

typedef struct {
    actor head;
    int action;
    int count;
    motse_pair *pairs;                  // in area 2
} motse_work;

extern int player_action;
extern int player_action_frame;
// In each stage's data:
extern char motse_file[];               // "motse.c"

void motse_act(motse_work *work)
{
    motse_pair *pair;
    int i;

    if ((gamed_flags & 4) && player_action == work->action) {
        pair = work->pairs;
        for (i = 0; i < work->count; i++, pair++) {
            if (pair->frame == player_action_frame) {
                sound_play_kind(&gamed_player_control->pos, pair->se, 1);
                return;
            }
        }
    }
}

void motse_die(motse_work *work)
{
    mem_void_area2((char *)work->pairs);
}

int motse_init(motse_work *work)
{
    motse_pair *pair;
    unsigned char *p;
    int n;
    int i;

    work->action = parse_int(GCL_GetOption('m'));
    n = parse_int(GCL_GetOption('n'));
    work->count = n;
    pair = mem_alloc_area2(n * sizeof(motse_pair));
    if (!pair) {
        assertion_failed(motse_file, 77);
    }
    work->pairs = pair;
    if (!GCL_GetOption('s')) {
        assertion_failed(motse_file, 80);
    }
    i = 0;
    while ((p = parse_next()) != 0) {
        if (i == n) {
            return 0;
        }
        pair->frame = parse_int(p);
        p = parse_next();
        if (!p) {
            assertion_failed(motse_file, 87);
        }
        pair->se = parse_int(p);
        i++;
        pair++;
    }
    return 0;
}

void *motse_new(int name, int map)
{
    motse_work *work;

    work = actor_new(6, sizeof(motse_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)motse_act, (actor_routine)motse_die, motse_file);
        if (motse_init(work) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}
