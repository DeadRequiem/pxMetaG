// Actor system: 9 levels of actor lists, run in order each frame unless paused, emptied by kill threshold.
#include "sdk.h"
#include "actor.h"
#include "error.h"
#include "mem.h"
#include "pad.h"
#include "mts_new.h"

typedef struct {
    actor head;
    actor tail;
    short pause;                        // level skipped while pause & actor_pause_mask
    short kill;                         // actor_kill_levels(k) empties it when k >= kill
} actor_level;

typedef struct {
    short pause;
    short kill;
} actor_level_default;

actor_level_default actor_level_defaults[9] = {
    {0, 7}, {0, 7}, {9, 4}, {9, 4}, {15, 4}, {15, 4}, {15, 4}, {9, 4}, {0, 7},
};

int actor_pause_mask;
actor_level actor_levels[9];

extern int GM_CurrentMap;

void actor_init_levels(void)
{
    actor_level *lv;
    int i;

    lv = actor_levels;
    for (i = 0; i < 9; i++) {
        lv->head.prev = 0;
        lv->head.next = &lv->tail;
        lv->tail.prev = &lv->head;
        lv->tail.next = 0;
        lv->head.die = 0;
        lv->head.act = 0;
        lv->tail.die = 0;
        lv->tail.act = 0;
        lv->pause = actor_level_defaults[i].pause;
        lv->kill = actor_level_defaults[i].kill;
        lv++;
    }
    actor_pause_mask = 0;
}

void actor_set_level(int level, int pause, int kill)
{
    actor_level *lv;

    if (!(level >= 0 && level < 9)) {
        assertion_failed("actor.c", 208);
    }
    lv = &actor_levels[level];
    lv->pause = pause;
    lv->kill = kill;
}

// Prints through func_8008E63C, an empty stub: in this build it only resets the time counts.
void DumpActorSystem(void)
{
    actor_level *lv = actor_levels;
    actor *a, *next;
    int i, share;

    func_8008E63C("--DumpActorSystem--\n");
    for (i = 0; i < 9; lv++, i++) {
        func_8008E63C("Lv %d Pause %d Kill %d\n", i, lv->pause, lv->kill);
        for (a = &lv->head; ; a = next) {
            next = a->next;
            if (a->act) {
                if (a->count > 0) {
                    share = (a->time * 100) / a->count;
                } else {
                    share = 0;
                }
                func_8008E63C("Lv%d %04d.%02d %08X %s\n", i, share / 100, share % 100, a->act, a->name);
                a->count = 0;
                a->time = 0;
            }
            if (!next) {
                break;
            }
        }
    }
}

void actor_run_levels(void)
{
    actor_level *lv = actor_levels;
    actor *a, *next;
    void (*act)(actor *);
    int n, mask;

    for (n = 9; n > 0; n--, lv++) {
        mask = actor_pause_mask;
        if (lv->pause & mask) {
            continue;
        }
        a = &lv->head;
        do {
            act = a->act;
            next = a->next;
            if (act) {
                if (!((unsigned long)act & 0x80000000)) {
                    assertion_failed("actor.c", 301);
                }
                act(a);
            }
            GM_CurrentMap = 0;
        } while (a = next);
    }
    if (pads[1].press & 0x100) {
        DumpActorSystem();
    }
}

void actor_kill_levels(int kill)
{
    actor_level *lv = actor_levels;
    actor *a, *next;
    int n;

    for (n = 9; n > 0; n--, lv++) {
        if (kill < lv->kill) {
            continue;
        }
        a = &lv->head;
        do {
            next = a->next;
            if (a->act || a->die) {
                GV_DestroyActor(a);
            }
        } while (a = next);
    }
}

void actor_add(int level, actor *a, void (*free)(actor *))
{
    actor *tail, *prev;

    if (!(level >= 0 && level < 9)) {
        assertion_failed("actor.c", 377);
    }
    tail = &actor_levels[level].tail;
    prev = tail->prev;
    tail->prev = a;
    prev->next = a;
    a->next = tail;
    a->prev = prev;
    a->die = 0;
    a->act = 0;
    a->free = free;
}

void *actor_new(int level, int size)
{
    actor *a;

    a = mem_alloc_area2(size);
    if (a) {
        mem_clear((char *)a, size);
        actor_add(level, a, (actor_routine)mem_free_area2);
    }
    return a;
}

void actor_set_routines(actor *a, void (*act)(actor *), void (*die)(actor *), char *name)
{
    a->act = act;
    a->die = die;
    a->name = name;
    a->count = 0;
    a->time = 0;
}

void GV_DestroyActorQuick(actor *a)
{
    actor *next, *prev;
    void (*die)(actor *);

    if (!a) {
        assertion_failed("actor.c", 445);
    }
    next = a->next;
    prev = a->prev;
    if (!next || !prev) {
        assertion_failed("actor.c", 451);
    }
    next->prev = prev;
    prev->next = next;
    die = a->die;
    a->prev = 0;
    a->next = 0;
    if (die) {
        die(a);
    }
    if (a->free) {
        a->free(a);
    }
}

// Deferred: the actor destroys itself on its next run, so this is safe while the levels are
// being walked (actor_run_levels reads next before calling act).
void GV_DestroyActor(actor *a)
{
    if (!a) {
        assertion_failed("actor.c", 470);
    }
    a->act = GV_DestroyActorQuick;
}

void actor_destroy_listed(actor *a)
{
    actor_level *lv;
    actor *p, *next;
    int n;

    if (!a) {
        assertion_failed("actor.c", 485);
    }
    lv = actor_levels;
    for (n = 9; n > 0; n--, lv++) {
        p = &lv->head;
        do {
            next = p->next;
            if (p == a) {
                GV_DestroyActor(p);
                return;
            }
        } while (p = next);
    }
    printf("#");
}
