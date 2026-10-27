// The cardboard boxes (0x80063B3C-0x80063F00): the box's model on the player, its textures changed to the box's
// own (items 2 to 4), hidden in the first-person view (where sight.c's view is made) or when a message asks.

#include "sdk.h"
#include "actor.h"
#include "control.h"
#include "object.h"
#include "dg.h"
#include "message.h"
#include "bound.h"
#include "camera.h"
#include "gcl.h"
#include "util.h"
#include "itemutil.h"
#include "sight.h"

typedef struct {
    actor head;
    gm_object obj;                      // the box
    control *ctrl;
    gm_object *body;
    int off;                            // set by the message: hidden
    char **names;                       // this box's pair of box_textures
    int f54;
} box_work;

// Each box's two texture names, by item - 2: row 0 (box A) is the cb_box model's own, which the others change places
// with; row 3 repeats row 1.
char *box_textures[4][2] = {
    {"cb_box11", "cb_box12"}, {"cb_box41", "cb_box42"}, {"cb_box21", "cb_box22"}, {"cb_box41", "cb_box42"},
};

// The messages to the control: one with the name of the box and 1 hides it. Returns whether one did.
int box_check_messages(box_work *work)
{
    control *ctrl;
    message *m;
    int n;

    ctrl = work->ctrl;
    n = (signed char)(ctrl->n_messages = message_receive(ctrl->name, &ctrl->messages));
    m = ctrl->messages;
    for (; n > 0; n--, m++) {
        if (name_code("\xC3\xCA\xA5\xDC\xA1\xBC\xA5\xEB") == m->data[0] && m->data[1] == 1) {
            work->off = m->data[1];
            return 1;
        }
    }
    return 0;
}

void box_act(box_work *work)
{
    GM_CurrentMap = work->ctrl->map->bits;
    work->obj.objs->groups = dg_shown_groups;
    box_check_messages(work);
    if (work->off) {
        work->obj.objs->flags |= 0x80;
    } else if (camera_cam.mode != 0 && (work->body->objs->flags & 0x80)) {
        work->obj.objs->flags |= 0x80;
        if (sight_view != 0xE2A9) {
            sight_new(0xE2A9, 0xE2A9, &camera_cam.mode, 1, 0);
        }
    } else {
        work->obj.objs->flags &= ~0x80;
    }
}

void box_die(box_work *work)
{
    char **names;
    int i;

    GM_FreeObject(&work->obj);
    names = work->names;
    for (i = 0; i < 2; i++) {
        itemutil_swap_textures(names[i], box_textures[0][i]);
    }
}

int box_init(box_work *work, gm_object *body)
{
    gm_object *obj;
    char **names;
    char **base;
    int i;

    obj = &work->obj;
    object_init(obj, name_code("cb_box"), 109, 0);
    if (!work->obj.objs) {
        return -1;
    }
    work->obj.objs->parts[0].ot_offset = 250;
    GM_ConfigObjectRoot(obj, body, 0);
    base = box_textures[0];
    names = base + (var_link[15] - 2) * 2;
    work->names = names;
    for (i = 0; i < 2; i++) {
        itemutil_swap_textures(base[i], names[i]);
    }
    return 0;
}

// Level 6. Items 2 to 4 of the items' table (made on part 0).
void *box_new(control *ctrl, gm_object *body)
{
    box_work *work;

    work = actor_new(6, sizeof(box_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)box_act, (actor_routine)box_die, "box.c");
        if (box_init(work, body) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        work->ctrl = ctrl;
        work->body = body;
    }
    return work;
}
