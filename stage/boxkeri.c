// A cardboard box ("cb_box") kicked off the player: it hides the player's own (box.c), then from the given matrix
// moves away from pos and tumbles, one of four ways; it blinks from frame 19 and ends after frame 40.
#include "sdk.h"
#include "actor.h"
#include "object.h"
#include "message.h"
#include "geom.h"
#include "light.h"
#include "gamed.h"
#include "util.h"

typedef struct {
    actor head;
    gm_object obj;
    SVECTOR turn;
    SVECTOR move;
    MATRIX at;
    short time;
    short side;                         // 0 to 3: the way to pos from the player, against the player's turn
    short spin;
    short dist;
    MATRIX light[2];
} boxkeri_work;

extern int GM_CurrentMap;
extern int map_shown;
extern SVECTOR zero_vector;
extern SVECTOR gamed_player_pos;
// In each stage's data:
extern unsigned char boxkeri_snake[];       // "suneeku" (Snake) in katakana, EUC-JP: the player's control
extern unsigned char boxkeri_cardboard[];   // "danbooru" (cardboard) in kanji and katakana, EUC-JP
extern unsigned char boxkeri_model[];       // "cb_box"
extern char boxkeri_file[];                 // "boxkeri.c"

void boxkeri_act(boxkeri_work *work)
{
    int time;

    time = work->time;
    if (time > 40) {
        GV_DestroyActor(&work->head);
        return;
    }
    if (time < 9) {
        work->dist += 80;
        work->spin += 256;
    } else if (time < 12) {
        work->spin -= 128;
    } else if (time < 15) {
        work->spin += 64;
    } else if (time < 18) {
        work->spin -= 32;
    } else if (time < 19) {
        work->spin += 32;
    } else if (time & 1) {
        work->obj.objs->flags |= 0x80;
    } else {
        work->obj.objs->flags &= ~0x80;
    }
    switch (work->side) {
    case 0:
        if (time < 9) {
            work->dist += 5;
        }
        work->move.vz = -work->dist;
        work->turn.vx = -work->spin;
        break;
    case 1:
        work->move.vx = -work->dist;
        work->turn.vz = work->spin;
        break;
    case 2:
        if (time < 9) {
            work->dist += 100;
        }
        work->move.vz = work->dist;
        work->turn.vx = work->spin;
        break;
    case 3:
        work->move.vx = work->dist;
        work->turn.vz = -work->spin;
        break;
    }
    GM_CurrentMap = map_shown;
    geom_set_matrix(&work->at);
    geom_move(&work->move);
    geom_turn(&work->turn);
    geom_read_matrix(&work->obj.objs->world);
    DG_GetLightMatrix2(&gamed_player_pos, work->light);
    work->time++;
}

void boxkeri_die(boxkeri_work *work)
{
    GM_FreeObject(&work->obj);
}

// To the player's control: box.c's box hides on this.
void boxkeri_tell(void)
{
    message msg;

    msg.address = name_code(boxkeri_snake);
    msg.data[0] = name_code(boxkeri_cardboard);
    msg.data[1] = 1;
    msg.n = 2;
    message_send(&msg);
}

// From one point towards another, 0 to 4095.
int boxkeri_dir(SVECTOR *from, SVECTOR *to)
{
    SVECTOR d;

    vec_sub(to, from, &d);
    return vec_dir(&d);
}

int boxkeri_init(boxkeri_work *work, MATRIX *at, SVECTOR *pos)
{
    int diff;

    GM_CurrentMap = map_shown;
    object_init(&work->obj, name_code(boxkeri_model), 109, 0);
    GM_ConfigObjectLight(&work->obj, work->light);
    work->obj.objs->parts[0].ot_offset = 500;
    work->turn = zero_vector;
    work->move = zero_vector;
    work->spin = 0;
    work->dist = 0;
    diff = angle_diff(gamed_player_control->rot.vy, boxkeri_dir(&gamed_player_pos, pos));
    if (diff < 512 || diff > 3606) {
        work->side = 0;
    } else if (diff < 1536) {
        work->side = 1;
    } else if (diff < 2584) {
        work->side = 2;
    } else {
        work->side = 3;
    }
    work->at = *at;
    work->time = 0;
    boxkeri_tell();
    return 0;
}

void *boxkeri_new(MATRIX *at, SVECTOR *pos)
{
    boxkeri_work *work;

    work = actor_new(4, sizeof(boxkeri_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)boxkeri_act, (actor_routine)boxkeri_die, boxkeri_file);
        if (boxkeri_init(work, at, pos) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}
