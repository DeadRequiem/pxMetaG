// Fog: the renderers of channels 1, 2, 3 and 6 swapped for the fog's (bound2.c's and shade2.c's), the fog from depth
// 's' over 'e' (50 and 50 unless given); zooming the view in pushes its start back.
#include "sdk.h"
#include "actor.h"
#include "chanl.h"
#include "camera.h"
#include "stageutil.h"
#include "fogset.h"

typedef struct {
    actor head;
    int map;
    int name;
    int start;                          // 's'
    int m;                              // 'm' (not read)
    dg_renderer old[4];                 // channels 1, 2, 3 and 6's before
    int on;                             // 1 (not read)
} fog_work;

extern int GM_CurrentMap;
// In each stage's data:
extern char fog_file[];                 // "fog.c"

void bound2_bound_render(dg_chanl *chanl, int buffer);  // bound2.c's
void bound2_render(dg_chanl *chanl, int buffer);
void bound2_order_render(dg_chanl *chanl, int buffer);
void shade2_render(dg_chanl *chanl, int buffer);        // shade2.c's

void fog_act(fog_work *work)
{
    GM_CurrentMap = work->map;
    fog_move(work->start + (255 - work->start) * (camera_cam.screen_dist - 360) / 3640);
}

void fog_die(fog_work *work)
{
    chanl_set_renderer(1, work->old[0]);
    chanl_set_renderer(2, work->old[1]);
    chanl_set_renderer(3, work->old[2]);
    chanl_set_renderer(6, work->old[3]);
}

int fog_init(fog_work *work, int name, int map)
{
    int start;
    int length;

    work->name = name;
    GM_CurrentMap = map;
    work->map = map;
    start = option_int('s', 50);
    length = option_int('e', 50);
    work->m = option_int0('m');
    fog_set(start, length);
    work->start = start;
    work->old[0] = chanl_set_renderer(1, bound2_bound_render);
    work->old[1] = chanl_set_renderer(2, bound2_render);
    work->old[2] = chanl_set_renderer(3, shade2_render);
    work->old[3] = chanl_set_renderer(6, bound2_order_render);
    work->on = 1;
    return 0;
}

void *fog_new(int name, int map)
{
    fog_work *work;

    work = actor_new(3, sizeof(fog_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)fog_act, (actor_routine)fog_die, fog_file);
        if (fog_init(work, name, map) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}
