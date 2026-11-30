// Water surface: up to 4 controls inside the 'p' box with their feet below the surface ('h') + 100 each get a
// ripple under them every 30 frames; controls with skip bit 1 (no trap check) are passed over.
#include "sdk.h"
#include "actor.h"
#include "control.h"
#include "gcl.h"
#include "prim.h"

typedef struct {
    unsigned short name;                // the control's name code, never read
    short time;                         // frames to its next ripple
    control *ctrl;
    SVECTOR last;                       // where it was the frame before
} rsurface_entry;

typedef struct {
    actor head;
    int map;
    int name;
    rsurface_entry entries[4];
    SVECTOR hi;                         // the 'p' option's first point: the box's corner it stays below
    SVECTOR lo;                         // its second: the corner it stays above
    SVECTOR unknown_78;                 // zero, never read
    short count;
    short unknown_82;                   // 8 when a control moves with over 8 frames to its ripple; never read
    short surface;                      // the 'h' option
    short scale;                        // the 's' option (4096): the ripples' size
} rsurface_work;

extern SVECTOR zero_vector;
// In each stage's data:
extern char rsurface_file[];            // "rsurface.c"

void *ripple_new(MATRIX *place, int size);
void rsurface_update(rsurface_work *work);

void rsurface_act(rsurface_work *work)
{
    MATRIX m;
    rsurface_entry *e;
    SVECTOR *pos;
    int i;

    GM_CurrentMap = work->map;
    rsurface_update(work);
    for (i = 0, e = work->entries; i < work->count; e++, i++) {
        pos = &e->ctrl->pos;
        if (e->time == 0) {
            m = prim_identity;
            m.t[0] = pos->vx;
            m.t[1] = work->surface;
            m.t[2] = pos->vz;
            ripple_new(&m, work->scale);
            e->time = 30;
        } else {
            if (e->time > 8 && (e->last.vx != pos->vx || e->last.vy != pos->vy || e->last.vz != pos->vz)) {
                work->unknown_82 = 8;
            }
            e->time--;
        }
        e->last = *pos;
    }
}

void rsurface_die(rsurface_work *work)
{
}

int rsurface_init(rsurface_work *work, int name, int map)
{
    GM_CurrentMap = map;
    if (GCL_GetOption('p')) {
        parse_vector(parse_next(), &work->hi.vx);
        parse_vector(parse_next(), &work->lo.vx);
    }
    work->scale = 4096;
    work->surface = (work->hi.vy + work->lo.vy) / 2;
    if (GCL_GetOption('h')) {
        work->surface = parse_int(parse_next());
    }
    if (GCL_GetOption('s')) {
        work->scale = parse_int(parse_next());
    }
    work->unknown_82 = 0;
    work->unknown_78 = zero_vector;
    return 0;
}

void *rsurface_new(int name, int map)
{
    rsurface_work *work;

    work = actor_new(5, sizeof(rsurface_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)rsurface_act, (actor_routine)rsurface_die, rsurface_file);
        if (rsurface_init(work, name, map) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        work->map = map;
        work->name = name;
    }
    return work;
}

// Whether pos is inside the box, and a control there with this height has its feet below the surface + 100.
static __inline__ int rsurface_in(rsurface_work *work, SVECTOR *pos, int height)
{
    if (pos->vx < work->hi.vx && work->lo.vx < pos->vx && pos->vy < work->hi.vy && work->lo.vy < pos->vy &&
        pos->vz < work->hi.vz && work->lo.vz < pos->vz) {
        return pos->vy - height < work->surface + 100;
    }
    return 0;
}

// Drops the controls that have left; adds those that have come in, while there is room.
void rsurface_update(rsurface_work *work)
{
    rsurface_entry *e;
    rsurface_entry *f;
    control **list;
    int i;
    int j;

    e = work->entries;
    for (i = 0; i < work->count; i++) {
        if (!rsurface_in(work, &e[i].ctrl->pos, e[i].ctrl->height)) {
            work->count--;
            e[i] = e[work->count];
            i--;
        }
    }
    if (work->count == 4) {
        return;
    }
    list = control_list;
    e = &work->entries[work->count];
    for (i = control_count; i > 0; i--, list++) {
        if ((*list)->skip & 2) {
            continue;
        }
        if (!rsurface_in(work, &(*list)->pos, (*list)->height)) {
            continue;
        }
        for (j = 0, f = work->entries; j < work->count; j++, f++) {
            if (f->ctrl == *list) {
                goto next;
            }
        }
        e->ctrl = *list;
        e->last = (*list)->pos;
        e->name = (*list)->name;
        e->time = 0;
        e++;
        if (++work->count == 4) {
            return;
        }
    next:;
    }
}
