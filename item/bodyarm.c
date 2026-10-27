// Body armour (0x800629F0-0x80062B4C): worn, the player's chest and hip textures change places with the armour's,
// and change back when it is taken off; not while var_link[2] has 0x20.

#include "sdk.h"
#include "actor.h"
#include "control.h"
#include "object.h"
#include "dg.h"
#include "opack.h"
#include "gcl.h"
#include "itemutil.h"

typedef struct {
    actor head;
    gm_object *body;
} bodyarm_work;

char *bodyarm_body[4] = {"sna_chest1", "sna_chest2", "sna_chest3", "sna_hip1"};
char *bodyarm_armour[4] = {"sna_armer1", "sna_armer2", "sna_armer3", "sna_armer4"};

// The first two parts' packets are freed, to be made again with the textures.
void bodyarm_swap(gm_object *body)
{
    int i;

    for (i = 0; i < 2; i++) {
        opack_free(&body->objs->parts[0], i);
        opack_free(&body->objs->parts[1], i);
    }
    for (i = 0; i < 4; i++) {
        itemutil_swap_textures(bodyarm_body[i], bodyarm_armour[i]);
    }
}

void bodyarm_die(bodyarm_work *work)
{
    if (!(var_link[2] & 0x20)) {
        bodyarm_swap(work->body);
    }
}

// Level 6, no frame routine.
void *bodyarm_new(control *ctrl, gm_object *body)
{
    bodyarm_work *work;

    work = actor_new(6, sizeof(bodyarm_work));
    if (work) {
        actor_set_routines(&work->head, 0, (actor_routine)bodyarm_die, "bodyarm.c");
        work->body = body;
        if (!(var_link[2] & 0x20)) {
            bodyarm_swap(body);
        }
    }
    return work;
}
