// Camera shake: for 'l' frames the camera's height shaken at random, by up to 's' scaled down as the frames run out
// and with the player's distance from 'p', none beyond 'r'.
#include "sdk.h"
#include "actor.h"
#include "control.h"
#include "stageutil.h"

typedef struct {
    actor head;
    int map;
    int name;
    SVECTOR pos;
    int radius;
    int strength;
    int length;
    int t;                              // never read
    int time;
    int unknown_44;
} camshake_work;

extern SVECTOR gamed_player_pos;        // gamed.c's
extern int camera_shake_y;              // camera.c's
// In each stage's data:
extern char camshake_file[];            // "camshake.c"


void camshake_act(camshake_work *work)
{
    SVECTOR diff;
    int len = 0;
    int s;

    GM_CurrentMap = work->map;
    if (--work->time < 0) {
        GV_DestroyActor(&work->head);
        return;
    }
    diff.vx = (gamed_player_pos.vx - work->pos.vx) >> 2;
    len += diff.vx * diff.vx;
    diff.vy = (gamed_player_pos.vy - work->pos.vy) >> 2;
    len += diff.vy * diff.vy;
    diff.vz = (gamed_player_pos.vz - work->pos.vz) >> 2;
    len += diff.vz * diff.vz;
    len = SquareRoot0(len) * 4;
    if (len <= work->radius) {
        s = work->time * work->strength / work->length;
        s = (work->radius - len) * s / work->radius;
        camera_shake_y += (rand() * s) >> 15;
    }
}

void camshake_die(camshake_work *work)
{
}

int camshake_init(camshake_work *work, int name, int map)
{
    work->name = name;
    work->map = map;
    option_vector0('p', &work->pos);
    work->radius = option_int0('r');
    work->strength = option_int0('s');
    work->length = option_int0('l');
    work->t = option_int0('t');
    work->time = work->length;
    return 0;
}

void *camshake_new(int name, int map)
{
    camshake_work *work;

    work = actor_new(5, sizeof(camshake_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)camshake_act, (actor_routine)camshake_die, camshake_file);
        if (camshake_init(work, name, map) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}
