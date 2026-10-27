#ifndef ACTOR_H
#define ACTOR_H

// Common head of every actor; an actor's own fields follow it.
typedef struct actor {
    struct actor *prev;
    struct actor *next;
    void (*act)(struct actor *);        // every frame
    void (*die)(struct actor *);        // on removal
    void (*free)(struct actor *);       // after die, frees the actor's memory (mem_free_area2 for actor_new's)
    char *name;
    int time;                           // run time totals, for DumpActorSystem
    int count;
} actor;

typedef void (*actor_routine)(actor *);

extern int actor_pause_mask;            // levels whose pause shares a bit with it are not run

void actor_init_levels(void);
void actor_set_level(int level, int pause, int kill);
void DumpActorSystem(void);
void actor_run_levels(void);
void actor_kill_levels(int kill);
void actor_add(int level, actor *a, actor_routine free);
void *actor_new(int level, int size);
void actor_set_routines(actor *a, actor_routine act, actor_routine die, char *name);
void GV_DestroyActorQuick(actor *a);
void GV_DestroyActor(actor *a);         // deferred: die and free run on the actor's next turn
void actor_destroy_listed(actor *a);

#endif
