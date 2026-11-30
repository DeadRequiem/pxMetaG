// A bed (s03b and s03c): a model with a control, placed by the script; a "turn" message sets its turn, and that
// frame the player's model is given the GTE's matrix moved to the 'v' point in its own space (geom_move).
#include "sdk.h"
#include "actor.h"
#include "control.h"
#include "object.h"
#include "geom.h"
#include "light.h"
#include "gcl.h"
#include "util.h"

typedef struct {
    actor head;
    control control;
    gm_object object;
    MATRIX light[2];
    SVECTOR step;
} bed_work;

extern gm_object *player_object;
// In each stage's data:
extern unsigned char bed_model[];       // "03b_o1"
extern char bed_file[];                 // "bed.c"

// Newest last: "turn" (0xE2E9) its turn from the message, 0x1A19 (word not found) its height to 500. Returns 1 after
// a "turn".
static __inline__ int bed_messages(bed_work *work)
{
    message *msg;
    int n;
    int turned;
    int i;

    turned = 0;
    n = (signed char)work->control.n_messages;
    if (n == 0) {
        return 0;
    }
    msg = work->control.messages + n - 1;
    for (i = n; i > 0; i--, msg--) {
        if (msg->data[0] == 0xE2E9) {
            work->control.turn.vx = msg->data[1];
            turned = 1;
        } else if (msg->data[0] == 0x1A19) {
            work->control.pos.vy = 500;
        }
    }
    return turned;
}

void bed_act(bed_work *work)
{
    int turned;

    turned = bed_messages(work);
    GM_ActControl(&work->control);
    object_act(&work->object);
    light_get_matrix(&work->control.pos, work->light);
    if (turned) {
        geom_move(&work->step);
        if (player_object) {
            geom_read_matrix(&player_object->objs->world);
        }
    }
}

void bed_die(bed_work *work)
{
    control_free(&work->control);
    GM_FreeObject(&work->object);
}

// 'p' and 'd' the place and turn, 'm' the model ("03b_o1"), 'v' the step (needed).
int bed_init(bed_work *work, int name, int map)
{
    control *ctrl;
    gm_object *obj;
    unsigned char *pos;
    int model;

    ctrl = &work->control;
    if (InitControl(ctrl, name, map) < 0) {
        return -1;
    }
    pos = GCL_GetOption('p');
    GM_ConfigControlString(ctrl, pos, GCL_GetOption('d'));
    GM_ConfigControlHazard(ctrl, 0, -2, -2);
    obj = &work->object;
    if (GCL_GetOption('m')) {
        model = parse_int(parse_next());
    } else {
        model = name_code(bed_model);
    }
    object_init(obj, model & 0xFFFF, 0x6D, 0);
    GM_ConfigObjectLight(obj, work->light);
    if (!GCL_GetOption('v')) {
        return -1;
    }
    parse_vector(parse_next(), (short *)&work->step);
    return 0;
}

void *bed_new(int name, int map)
{
    bed_work *work;

    work = actor_new(5, sizeof(bed_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)bed_act, (actor_routine)bed_die, bed_file);
        if (bed_init(work, name, map) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}
