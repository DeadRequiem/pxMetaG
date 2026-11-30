// An explosion (0x80070120-0x80070660): two hits from a settings record, then the fire (explosion_large) and the
// screen's flash put back; 30 frames.

#include "sdk.h"
#include "actor.h"
#include "control.h"
#include "dg.h"
#include "chanl.h"
#include "gamed.h"
#include "prim.h"
#include "sound.h"
#include "target.h"
#include "blast.h"
#include "clutfx.h"

typedef struct {
    actor head;
    int map;
    SVECTOR pos;
    dg_prim *prim;                      // freed at the end; nothing here makes one
    int f30;
    int f34;
    int frames;
    target target;
} blast_work;

int blast_settings[8][5] = {
    {256, 5, 1000, 2000, 2},
    {256, 5, 1000, 2000, 6},
    {256, 5, 1000, 2000, 5},
    {256, 5, 1000, 2000, 4},
    {256, 5, 1000, 2000, 3},
    {256, 5, 1000, 2000, -1},
    {1024, 5, 1000, 2000, 10},
    {0, 0, 1, 1, -1},
};
SVECTOR blast_push = {100, 0, 0, 0};    // the hits' push; vx 50 from the first blast's second hit on
short blast_prim_size[4] = {2000, 2000, 4000, 4000};

extern int gamed_blast_map;
extern short gamed_blast_arg;
extern int (*gamed_blast_hook)(target *t, int f);  // a hook, or 0; not 0 takes the sound and the fire's frame
extern SVECTOR noise_pos;

void explosion_large(SVECTOR *pos);     // explosion.c's

// A noise unless a louder or longer one is on.
static __inline__ void blast_noise(int level, int frames, SVECTOR *pos)
{
    if (level < gamed_noise_level) {
        return;
    }
    if (level == gamed_noise_level && frames < gamed_noise_frames) {
        return;
    }
    gamed_noise_level = level;
    gamed_noise_frames = frames;
    noise_pos = *pos;
}

void blast_act(blast_work *work)
{
    int n;

    GM_CurrentMap = work->map;
    n = ++work->frames;
    if (n == 1) {
        explosion_large(&work->pos);
    }
    if (n == 2) {
        clutfx_flash_off();
    }
    if (n >= 30) {
        GV_DestroyActor(&work->head);
    }
}

void blast_die(blast_work *work)
{
    dg_prim *prim;

    if (work->frames < 2) {
        clutfx_flash_off();
    }
    prim = work->prim;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
}

// Two hits at its place, a weapon of the record's damage halved: the inner size first, then the outer pushing
// harder. Side 0 from the player, else 2. Then the hook, else sound 41.
void blast_damage(int *blast, blast_work *work, int player)
{
    SVECTOR size;
    target *t;

    t = &work->target;
    size.vx = size.vy = size.vz = blast[2];
    if (player) {
        target_set(t, 4, 0, &size);
    } else {
        target_set(t, 4, 2, &size);
    }
    target_set_weapon(t, 7, 2, blast[0] >> 1, blast[1], &blast_push);
    t->f44 = blast[4];
    GM_MoveTarget(&work->target, &work->pos);
    target_damage(t);
    size.vx = size.vy = size.vz = blast[3];
    blast_push.vx = 50;
    if (player) {
        target_set(t, 4, 0, &size);
    } else {
        target_set(t, 4, 2, &size);
    }
    target_set_weapon(t, 7, 2, blast[0] >> 1, 3, &blast_push);
    t->f44 = blast[4];
    GM_MoveTarget(&work->target, &work->pos);
    target_damage(t);
    if (gamed_blast_hook && gamed_blast_hook(&work->target, gamed_blast_arg)) {
        work->frames++;
    } else {
        sound_play_at(&work->pos, 41);
    }
}

int blast_init(int *blast, blast_work *work, MATRIX *m, int player)
{
    work->frames = 0;
    work->map = GM_CurrentMap;
    work->pos.vx = m->t[0];
    work->pos.vy = m->t[1];
    work->pos.vz = m->t[2];
    blast_damage(blast, work, player);
    return 0;
}

// Level 6; from the player's side; a noise of 255 for 32 frames; the flash even when none is made.
void *blast_new(MATRIX *m, int *blast)
{
    blast_work *work;

    work = actor_new(6, sizeof(blast_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)blast_act, (actor_routine)blast_die, "blast.c");
        gamed_blast_map = GM_CurrentMap;
        if (blast_init(blast, work, m, 1) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        blast_noise(255, 32, &work->pos);
    }
    clutfx_flash_on();
    return work;
}

// As blast_new, with the noise and the side given (tenage.c's).
void *blast_new2(MATRIX *m, int *blast, int noise, int player)
{
    blast_work *work;

    work = actor_new(6, sizeof(blast_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)blast_act, (actor_routine)blast_die, "blast.c");
        gamed_blast_map = GM_CurrentMap;
        if (blast_init(blast, work, m, player) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        if (noise) {
            blast_noise(255, 32, &work->pos);
        }
    }
    clutfx_flash_on();
    return work;
}
