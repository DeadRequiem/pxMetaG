// The bandana (0x80063F00-0x800640AC): the player's face textures change places with the bandana's, and while it
// is worn the weapon's ammunition and magazine never go down from the player's last frame.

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
    int f24;
    int f28;
} bandana_work;

char *bandana_face[3] = {"sna_face", "sna_face2", "sna_face3"};
char *bandana_worn[3] = {"sna_mf1", "sna_mf2", "sna_mf3"};

extern short gamed_mag_rounds;
extern short player_last_rounds;        // as the player's last frame left them (snakestate.c's snake_frame)
extern short player_last_weapon;
extern short player_last_ammo;

// Part 6's packets are freed, to be made again with the textures.
void bandana_swap(gm_object *body)
{
    int i;

    for (i = 0; i < 2; i++) {
        opack_free(&body->objs->parts[6], i);
    }
    for (i = 0; i < 3; i++) {
        itemutil_swap_textures(bandana_face[i], bandana_worn[i]);
    }
}

// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
void bandana_act(bandana_work *work)
{
    link_view *v;
    short *ammo;

    if (player_last_weapon >= 0) {
        v = &D_800B7534;
        ammo = v->ammo;
        if (ammo[v->weapon] < player_last_ammo) {
            ammo[player_last_weapon] = player_last_ammo;
        }
        if (gamed_mag_rounds < player_last_rounds) {
            gamed_mag_rounds = player_last_rounds;
        }
    }
}

void bandana_die(bandana_work *work)
{
    bandana_swap(work->body);
}

// Level 7. Item 11 of the items' table.
void *bandana_new(control *ctrl, gm_object *body)
{
    bandana_work *work;

    work = actor_new(7, sizeof(bandana_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)bandana_act, (actor_routine)bandana_die, "bandana.c");
        work->body = body;
        bandana_swap(body);
    }
    return work;
}
