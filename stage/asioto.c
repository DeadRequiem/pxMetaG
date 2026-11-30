// Footsteps: the player's steps as sounds, by the type of floor (the 't' codes among the player's events) or else
// by the floor's flags; some types also make a noise the guards hear.
#include "sdk.h"
#include "actor.h"
#include "control.h"
#include "gamed.h"
#include "gcl.h"
#include "sound.h"

typedef struct {
    actor head;
    int types[4];                       // floor codes
    int n_types;
    int type_steps[4][2];               // each type's sounds, by foot
    int floor_steps[4][2];              // on a floor of no type, by its flags' low two bits
    int rub_steps[4][2];                // sleeve rubs, while gamed_flags bit 1 is set
    int type_noise[4];                  // each type's steps make a noise
} asioto_work;

extern int player_action_frame;
extern SVECTOR gamed_player_pos;
extern SVECTOR noise_pos;
// In each stage's data:
extern char asioto_types_text[];            // " asioto se set err \n"
extern char asioto_noise_text[];            // " asioto se noise set err \n"
extern char asioto_rub_text[];              // " migi sodesuri %d \n" (right sleeve rub)
extern char asioto_file[];                  // "asioto.c"

// A noise unless a louder or longer one is on.
static __inline__ void asioto_noise(int level, int frames, SVECTOR *pos)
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

// The first of the types among the player's floor codes, or -1.
int asioto_find_type(asioto_work *work)
{
    trap_event *ev;
    int i;
    int j;

    ev = &gamed_player_control->event;
    for (i = 0; i < ev->n; i++) {
        for (j = 0; j < work->n_types; j++) {
            if (ev->list[i] == work->types[j]) {
                return j;
            }
        }
    }
    return -1;
}

int asioto_type(asioto_work *work)
{
    return asioto_find_type(work);
}

int asioto_step_ok(void)
{
    return (gamed_flags & 0x10050) == 0x10;
}

// The foot that steps on this frame of the player's action (frames 8 and 16), or -1.
int asioto_walk_foot(asioto_work *work)
{
    if (!asioto_step_ok()) {
        return -1;
    }
    if (player_action_frame == 8) {
        return 0;
    }
    if (player_action_frame == 16) {
        return 1;
    }
    return -1;
}

// The same at frames 12 and 24.
int asioto_rub_foot(asioto_work *work)
{
    if (player_action_frame == 12) {
        return 0;
    }
    if (player_action_frame == 24) {
        return 1;
    }
    return -1;
}

void asioto_act(asioto_work *work)
{
    int foot;
    int type;

    if (!gamed_player_control) {
        return;
    }
    if (gamed_flags & 2) {
        foot = asioto_rub_foot(work);
        if (foot < 0) {
            return;
        }
        sound_play_at(&gamed_player_pos, work->rub_steps[gamed_player_control->walls[0].pad & 3][foot]);
    } else {
        foot = asioto_walk_foot(work);
        if (foot < 0) {
            return;
        }
        type = asioto_type(work);
        if (type >= 0) {
            sound_play_at(&gamed_player_pos, work->type_steps[type][foot]);
            if (work->type_noise[type]) {
                asioto_noise(100, 4, &gamed_player_pos);
            }
        } else {
            sound_play_at(&gamed_player_pos, work->floor_steps[gamed_player_control->walls[0].pad & 3][foot]);
        }
    }
}

void asioto_die(asioto_work *work)
{
}

// -1 when 's' or 'n' does not give a value for each type (or 'n' is left out; open-items.md).
int asioto_init(asioto_work *work)
{
    int *type;
    int i;
    unsigned char *p;

    type = work->types;
    work->n_types = 0;
    if (GCL_GetOption('t')) {
        while ((p = parse_next())) {
            *type++ = parse_int(p);
            work->n_types++;
        }
    }
    i = 0;
    if (GCL_GetOption('s')) {
        while (i < work->n_types) {
            if (!parse_next()) {
                break;
            }
            work->type_steps[i][0] = parse_int(parse_next());
            work->type_steps[i][1] = parse_int(parse_next());
            i++;
        }
        if (i != work->n_types) {
            printf(asioto_types_text);
            return -1;
        }
    }
    i = 0;
    work->floor_steps[0][0] = 169;
    work->floor_steps[0][1] = 168;
    if (GCL_GetOption('f')) {
        while (i < 4) {
            if (!parse_next()) {
                break;
            }
            work->floor_steps[i][0] = parse_int(parse_next());
            work->floor_steps[i][1] = parse_int(parse_next());
            i++;
        }
    }
    i = 0;
    if (GCL_GetOption('n')) {
        while (i < work->n_types) {
            if (!parse_next()) {
                break;
            }
            work->type_noise[i] = parse_int(parse_next());
            i++;
        }
    }
    if (i != work->n_types) {
        printf(asioto_noise_text);
        return -1;
    }
    i = 0;
    work->rub_steps[0][0] = 5;
    work->rub_steps[0][1] = 6;
    if (GCL_GetOption('i')) {
        while (i < 4) {
            if (!parse_next()) {
                break;
            }
            work->rub_steps[i][0] = parse_int(parse_next());
            work->rub_steps[i][1] = parse_int(parse_next());
            printf(asioto_rub_text, work->rub_steps[i][0]);
            i++;
        }
    }
    return 0;
}

void *asioto_new(void)
{
    asioto_work *work;

    work = actor_new(4, sizeof(asioto_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)asioto_act, (actor_routine)asioto_die, asioto_file);
        if (asioto_init(work) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}
