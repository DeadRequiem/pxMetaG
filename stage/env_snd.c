// A sound at a place ('p'): sound 'n' by kind 't', every 'i' * 2 frames, 'c' times (below 0 for ever); on at first
// by 's', off and on by two messages.
#include "sdk.h"
#include "actor.h"
#include "sound.h"
#include "stageutil.h"

typedef struct {
    actor head;
    int map;
    int name;
    int on;
    SVECTOR pos;                        // 'p'
    short less;                         // 'r': for sound_play_less
    short se;                           // 'n'
    short kind;                         // 't': 1 to 4 sound_play_kind's kinds 0, 3, 2, 1; else sound_play_less by 'r'
    short interval;                     // 'i', in two frames
    short count;                        // 'c': times, below 0 for ever
    short left;
    int timer;                          // frame time until the next
    int unknown_44;
} env_snd_work;

extern int GM_CurrentMap;
extern int gv_frame_time;
// In each stage's data:
extern unsigned short env_snd_messages[4];  // 0xBA27 off, 0x560E on (words not found); "kill" and 0xBABB nothing
extern char env_snd_file[];                 // "env_snd.c"

void env_snd_act(env_snd_work *work)
{
    int t;
    int which;

    t = gv_frame_time;
    GM_CurrentMap = work->map;
    which = message_which(work->name, 4, env_snd_messages);
    message_found_arg();
    switch (which) {
    case 0:
        work->on = 0;
        break;
    case 1:
        work->on = 1;
        work->timer = 0;
        work->left = work->count;
        break;
    }
    if (!work->on) {
        return;
    }
    if (work->timer <= 0) {
        switch (work->kind) {
        case 1:
            sound_play_kind(&work->pos, work->se, 0);
            break;
        case 2:
            sound_play_kind(&work->pos, work->se, 3);
            break;
        case 3:
            sound_play_kind(&work->pos, work->se, 2);
            break;
        case 4:
            sound_play_kind(&work->pos, work->se, 1);
            break;
        case 0:
        default:
            sound_play_less(&work->pos, work->se, work->less);
            break;
        }
        if (work->count >= 0 && --work->left == 0) {
            work->on = 0;
            return;
        }
        work->timer = work->interval * 2;
    }
    work->timer -= t;
}

void env_snd_die(env_snd_work *work)
{
}

int env_snd_init(env_snd_work *work, int name, int map)
{
    work->name = name;
    work->map = map;
    option_vector0('p', &work->pos);
    work->less = option_int0('r');
    work->se = option_int0('n');
    work->kind = option_int0('t');
    work->interval = option_int0('i');
    work->count = option_int0('c');
    work->on = option_int0('s');
    return 0;
}

void *env_snd_new(int name, int map)
{
    env_snd_work *work;

    work = actor_new(5, sizeof(env_snd_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)env_snd_act, (actor_routine)env_snd_die, env_snd_file);
        if (env_snd_init(work, name, map) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}
