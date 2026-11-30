// A sound played after a wait (0x80062554-0x800626B8), at the player's place, with a noise the guards hear.

#include "sdk.h"
#include "actor.h"
#include "gamed.h"
#include "sound.h"
#include "afterse.h"

typedef struct {
    actor head;
    short se;
    short time;                         // frames left
} afterse_work;

extern SVECTOR gamed_player_pos;
extern SVECTOR noise_pos;

// A noise unless a louder or longer one is on.
static __inline__ void afterse_noise(int level, int frames, SVECTOR *pos)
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

void afterse_act(afterse_work *work)
{
    if (--work->time == 0) {
        sound_play_kind(&gamed_player_pos, work->se, 1);
        afterse_noise(100, 16, &gamed_player_pos);
        GV_DestroyActor(&work->head);
    }
}

// None for sound 0 or no wait.
void *afterse_new(short se, short time)
{
    afterse_work *work;

    if (se == 0 || time == 0) {
        return 0;
    }
    work = actor_new(6, sizeof(afterse_work));
    if (!work) {
        return 0;
    }
    actor_set_routines(&work->head, (actor_routine)afterse_act, 0, "afterse.c");
    work->se = se;
    work->time = time;
    return work;
}
