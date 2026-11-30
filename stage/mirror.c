// A mirror (s07a and s07c): the actors it is told of and the one-part objects in its maps are drawn again, turned over
// its plane ('p' a point of it, 'm' the axis across it). The player's image shows the camouflage, armour and bandana.
#include "sdk.h"
#include "actor.h"
#include "message.h"
#include "error.h"
#include "mem.h"
#include "dg.h"
#include "dgobj.h"
#include "pshade.h"
#include "chanl.h"
#include "control.h"
#include "object.h"
#include "geom.h"
#include "opack.h"
#include "gcl.h"
#include "stageutil.h"

// An actor's reflection, made when a message names its control.
typedef struct {
    int name;                           // the control's name
    control *ctrl;
    dg_obj *objs;
    dg_kmd *kmd;                        // the image's own copy of the actor's model
    MATRIX light[2];                    // the actor's lights, turned over
    MATRIX *light_from;
} mirror_image;

// A one-part object's reflection, copied each frame.
typedef struct {
    int flags;                          // the model's first part's flags before 0x400 (two-sided)
    dg_obj obj;
    MATRIX light[2];
} mirror_copy;

typedef struct {
    actor head;
    int map;
    int name;
    SVECTOR pos;
    int axis;                           // 0 x, 1 y, 2 z
    int ot_offset;                      // 'r' (-750), for the images' parts
    int count;
    mirror_image images[8];
    int n_copies;
    mirror_copy copies[8];
    int flags;                          // 1 camouflage on, 4 body armour worn, 8 bandana worn
    gm_object_full body;                // what NewKogaku2 covers: the player's image
    actor *kogaku;
} mirror_work;

// The controls in control_list are each followed by their actor's object.
typedef struct {
    control ctrl;
    gm_object body;
} mirror_owner;

// The heads of an object and of a model file, without their parts.
typedef struct {
    int words[18];
} mirror_obj_head;

typedef struct {
    int count;
    int n_parts;
    long box[6];
} mirror_kmd_head;

extern char mirror_file[];              // "mirror.c"

void *NewKogaku2(control *ctrl, gm_object *obj, int part);

void mirror_add(mirror_work *work, int name);
void mirror_free_image(mirror_image *image);
dg_kmd *mirror_copy_model(dg_kmd *kmd, int axis);
void mirror_set_textures(dg_obj *obj);

// Messages: 0xD182 with a control's name adds its image, any other word with it removes it.
void mirror_act(mirror_work *work)
{
    message *msg;
    mirror_image *image;
    mirror_image *found;
    mirror_copy *copy;
    dg_chanl *ch;
    dg_obj *obj;
    void **q;
    void **to;
    void **from;
    short *m;
    long *t;
    dg_part *part;
    int n;
    int i;
    int is;
    int code;
    int name;
    int flags;

    GM_CurrentMap = work->map;
    n = message_receive(work->name, &msg);
    for (; n > 0; n--, msg++) {
        is = 0;
        found = 0;
        image = work->images;
        code = msg->data[0];
        name = msg->data[1];
        for (i = 0; i < work->count; i++, image++) {
            if (image->name == name) {
                found = image;
                is = 1;
                break;
            }
        }
        if (code == 0xD182) {
            if (!is) {
                mirror_add(work, name);
            }
        } else if (is) {
            if (name == 0x21CA && (work->flags & 1)) {          // Snake
                work->flags &= ~1;
                GV_DestroyActorQuick(work->kogaku);
            }
            mirror_free_image(found);
            work->count--;
            *found = work->images[work->count];
        }
    }
    image = work->images;
    for (i = 0; i < work->count; i++, image++) {
        SVECTOR pos;

        pos = image->ctrl->pos;
        m = (short *)&pos + work->axis;
        *m = ((short *)&work->pos)[work->axis] * 2 - *m;
        geom_place(&pos, &image->ctrl->rot);
        geom_read_matrix(&image->objs->world);
        image->light[0] = image->light_from[0];
        image->light[1] = image->light_from[1];
        m = image->objs->world.m[work->axis];
        m[0] = -m[0];
        m[1] = -m[1];
        m[2] = -m[2];
        m = &image->light[0].m[0][work->axis];
        m[0] = -m[0];
        m[3] = -m[3];
        m[6] = -m[6];
    }
    image = work->images;
    for (i = 0; i < work->count; image++, i++) {
        if (image->name != 0x21CA) {
            continue;
        }
        if (var_link[15] == 10) {                               // the stealth camouflage
            if (!(work->flags & 1)) {
                work->body.head.objs = image->objs;
                work->kogaku = NewKogaku2(image->ctrl, &work->body.head, 0);
                work->flags |= 1;
            }
        } else if (work->flags & 1) {
            GV_DestroyActorQuick(work->kogaku);
            work->flags &= ~1;
        }
        flags = work->flags;
        if (var_link[15] == 8) {                                // the body armour
            work->flags |= 4;
        } else {
            work->flags &= ~4;
        }
        if (var_link[15] == 11) {                               // the bandana
            work->flags |= 8;
        } else {
            work->flags &= ~8;
        }
        if (flags != work->flags) {
            mirror_set_textures(image->objs);                   // both swap the player's textures
        }
    }
    // last frame's copies out of channel 1's queue
    ch = &chanl_channels[1];
    obj = &work->copies[0].obj;
    q = ch->queue;
    i = ch->objs;
    for (; i > 0; i--, q++) {
        if (*q == obj) {
            to = q;
            from = q + work->n_copies;
            i -= work->n_copies;
            for (; i > 0; i--) {
                *to++ = *from++;
            }
            ch->objs -= work->n_copies;
            copy = &work->copies[work->n_copies];
            for (i = work->n_copies; i > 0; i--) {
                copy--;
                ((dg_kmd *)copy->obj.model)->parts[0].flags = copy->flags;
                opack_free(copy->obj.parts, 0);
                opack_free(copy->obj.parts, 1);
            }
            work->n_copies = 0;
            break;
        }
    }
    if (work->count != 0) {
        q = ch->queue;
        i = ch->objs;
        copy = work->copies;
        for (; i > 0; i--) {
            obj = *q++;
            if (obj->n_parts != 1 || !(obj->groups & work->map)) {
                continue;
            }
            *(mirror_obj_head *)&copy->obj = *(mirror_obj_head *)obj;
            copy->flags = ((dg_kmd *)obj->model)->parts[0].flags;
            ((dg_kmd *)obj->model)->parts[0].flags |= 0x400;    // the shared model, put back next frame
            part = copy->obj.parts;
            *part = obj->parts[0];
            part->packs[0] = 0;
            part->packs[1] = 0;
            part->ot_offset = work->ot_offset;
            copy->light[0] = obj->light[0];
            copy->light[1] = obj->light[1];
            obj = &copy->obj;
            if (obj->follow) {
                obj->world = *obj->follow;
                obj->follow = 0;
            }
            obj->flags &= ~0x80;
            obj->light = copy->light;
            t = &obj->world.t[work->axis];
            *t = ((short *)&work->pos)[work->axis] * 2 - *t;
            m = copy->obj.world.m[work->axis];
            m[0] = -m[0];
            m[1] = -m[1];
            m[2] = -m[2];
            m = &copy->light[0].m[0][work->axis];
            m[0] = -m[0];
            m[3] = -m[3];
            m[6] = -m[6];
            copy++;
            if (++work->n_copies == 8) {
                break;
            }
        }
        copy = work->copies;
        if (ch->objs + work->n_copies > ch->prims) {
            work->n_copies = ch->prims - ch->objs;
        }
        q = ch->queue + ch->objs;
        for (i = work->n_copies; i > 0; i--, copy++) {
            *q++ = &copy->obj;
        }
        ch->objs += work->n_copies;
    }
}

void mirror_die(mirror_work *work)
{
    mirror_image *image;
    mirror_copy *copy;
    dg_chanl *ch;
    void **q;
    void **to;
    void **from;
    int i;
    int n;

    image = work->images;
    for (i = 0; i < work->count; i++) {
        if (image->name == 0x21CA && (work->flags & 1)) {
            GV_DestroyActorQuick(work->kogaku);
        }
        mirror_free_image(image++);
    }
    ch = &chanl_channels[1];
    q = ch->queue;
    n = ch->objs;
    for (; n > 0; n--, q++) {
        if (*q == &work->copies[0].obj) {
            to = q;
            from = q + work->n_copies;
            n -= work->n_copies;
            for (; n > 0; n--) {
                *to++ = *from++;
            }
            ch->objs -= work->n_copies;
            copy = &work->copies[work->n_copies];
            for (n = work->n_copies; n > 0; n--) {
                copy--;
                ((dg_kmd *)copy->obj.model)->parts[0].flags = copy->flags;
                opack_free(copy->obj.parts, 0);
                opack_free(copy->obj.parts, 1);
            }
            work->n_copies = 0;
            break;
        }
    }
}

int mirror_init(mirror_work *work, int name, int map)
{
    work->name = name;
    GM_CurrentMap = map;
    work->map = map;
    option_vector0('p', &work->pos);
    work->axis = option_int0('m');
    work->ot_offset = option_int('r', -750);
    work->count = 0;
    work->n_copies = 0;
    return 0;
}

void *mirror_new(int name, int map)
{
    mirror_work *work;

    work = actor_new(5, sizeof(mirror_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)mirror_act, (actor_routine)mirror_die, mirror_file);
        if (mirror_init(work, name, map) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}

void mirror_add(mirror_work *work, int name)
{
    control **list;
    mirror_owner *owner;
    mirror_image *image;
    dg_part *part;
    int n;

    if (work->count >= 8) {
        assertion_failed(mirror_file, 445);
    }
    n = control_count;
    for (list = control_list; n > 0; n--, list++) {
        if ((*list)->name == name) {
            break;
        }
    }
    if (n == 0) {
        return;
    }
    image = &work->images[work->count++];
    owner = (mirror_owner *)*list;
    image->ctrl = &owner->ctrl;
    image->kmd = mirror_copy_model((dg_kmd *)owner->body.objs->model, work->axis);
    image->objs = dgobj_make(image->kmd, owner->body.flags, 0);
    image->name = name;
    image->objs->rots = owner->body.objs->rots;
    image->objs->adjust = owner->body.objs->adjust;
    image->objs->root_rot = owner->body.objs->root_rot;
    image->objs->movs = owner->body.objs->movs;
    image->objs->light = image->light;
    image->light_from = owner->body.objs->light;
    for (n = image->objs->n_parts, part = image->objs->parts; n > 0; n--, part++) {
        part->ot_offset = work->ot_offset;
    }
    chanl_queue_obj(image->objs);
    image->objs->groups = GM_CurrentMap;
}

void mirror_free_image(mirror_image *image)
{
    chanl_dequeue_obj(image->objs);
    pshade_free(image->objs);
    dgobj_free(image->objs);
    mem_free_area2((char *)image->kmd);
}

// A copy of a model file with its parts two-sided (0x400), as the reflection turns their faces; axis is not used.
dg_kmd *mirror_copy_model(dg_kmd *kmd, int axis)
{
    dg_kmd *new;
    dg_model *from;
    dg_model *to;
    int n;
    int k;

    n = kmd->n_parts;
    new = mem_alloc_area2(n * sizeof(dg_model) + sizeof(mirror_kmd_head));
    if (!new) {
        assertion_failed(mirror_file, 503);
    }
    *(mirror_kmd_head *)new = *(mirror_kmd_head *)kmd;
    from = kmd->parts;
    to = new->parts;
    for (k = n; k > 0; k--, to++) {
        *to = *from++;
        to->flags |= 0x400;
    }
    return new;
}

void mirror_set_textures(dg_obj *obj)
{
    dg_part *part;
    int n;

    for (n = obj->n_parts, part = obj->parts; n > 0; n--, part++) {
        opack_set_textures(part, 0);
        opack_set_textures(part, 1);
    }
}
