// The demos' playback (0x8007C37C-0x80084428): the set-up, frame and end the demo thread runs (demothrd.c), the
// events' makers (demo_event_start), the models' motion, the tank's and the hind's parts, and a renderer of its own
// (demo_render, pose.c's with the camera's position taken off first). Also helpers stages call: anime presets,
// a box's walls and floors, a matrix's position and turn, lines and planes, the s05a tank's tracks.

#include "sdk.h"
#include "actor.h"
#include "control.h"
#include "object.h"
#include "camera.h"
#include "chanl.h"
#include "cache.h"
#include "mem.h"
#include "gcl.h"
#include "geom.h"
#include "light.h"
#include "matrix.h"
#include "gamed.h"
#include "gmchara.h"
#include "util.h"
#include "anime.h"
#include "floor.h"
#include "hzd.h"
#include "dg.h"
#include "display.h"
#include "gte.h"
#include "prim.h"
#include "gvd.h"
#include "sound.h"
#include "message.h"
#include "blast.h"
#include "demoplay.h"

// As the comparisons are made: a kept unless b is less (MIN), greater (MAX).
#define MIN(a, b) ((a) > (b) ? (b) : (a))
#define MAX(a, b) ((a) < (b) ? (b) : (a))

// A wall end or floor corner (x, z, y and a height or normal) copied as two words.
typedef struct {
    short a, b, c, d;
} __attribute__ ((aligned (4))) demo_corner;

// box_hzd_upright's scratchpad.
typedef struct {
    int f0[4];
    SVECTOR corner[8];
    SVECTOR xf[8];
    hzd_rec wall;
    SVECTOR up;
} demo_box_work;

// pose.c's scratchpad layout, with the camera's position after it.
typedef struct {
    MATRIX view;
    MATRIX world;
    MATRIX parts[24];
    MATRIX root;
    MATRIX saved;
    VECTOR eye;
} demo_pose_work;

#define DEMO_POSE ((demo_pose_work *)getScratchAddr(0))

typedef struct {
    int f0[2];
    SVECTOR pos;
} demo_tank_point;                      // what the s05a tank's dust pointers point at

// The s05a tank's work, as far as m1e1_tracks reads it.
typedef struct {
    actor head;
    control ctrl;
    char f9C[0x1C0 - 0x9C];
    gm_object_full lpart[3];
    gm_object_full rpart[3];
    demo_tank_point *dust[10];
    int first;
    char f744[0xD60 - 0x744];
    int fD60;
    int fD64;
    int fD68;
    char fD6C[0xD8C - 0xD6C];
    int fD8C;
    char fD90[0xE60 - 0xD90];
    int vol;
    char fE64[0xE74 - 0xE64];
    int lidx;
    int ridx;
    int ldir;
    int rdir;
    int threshold;
    int fE88;
    SVECTOR lpos;
    SVECTOR rpos;
    char fE9C[0xF60 - 0xE9C];
    int ltimer;
    int rtimer;
    int fF68[2];
    int snd_wait;
    int snd_alt;
} demo_m1_work;

// The makers GM_GetCharaID gives are called with what each takes; some through a void type.
typedef actor *(*demo_make)();
typedef void (*demo_call)();

// Two halfwords passed or copied as one word.
typedef struct {
    short x, y;
} demo_pair;

// An event's item, kept while the frames carry the event (by id).
typedef struct {
    demo_node node;
    int alive;
    actor *actor;
    actor *actor2;
    demo_event event;
    int f48;
    int f4C;
    SVECTOR v;
    MATRIX matrix;
} demo_item;

// A frame's model state (the joints' offset made an address by demo_model_frame).
typedef struct {
    int id;
    short visible;
    short rot[3];
    short pos[3];
    short n_joints;
    short *joints;
} demo_mstate;

// The tank's extra ("m1e1"): its tracks' three parts each side, one shown at a time.
typedef struct {
    gm_object_full lpart[3];
    gm_object_full rpart[3];
    int left;
    int right;
    int threshold;
    SVECTOR left_pos;
    SVECTOR right_pos;
} demo_m1e1;

// The hind's extra: its two rotors.
typedef struct {
    int speed[2];
    int angle[2];
} demo_hind;

typedef struct {
    int id;
    void *data;
    int size;
} demo_cache_entry;                     // 0 id ends the table

extern int demo_cache_read;
extern int demo_cache_write;
extern demo_cache_entry *demo_cache_next;
extern char *demo_cache_data;
extern int GM_GameStatus;
// chanl_channels[1] by a label of its own: as &chanl_channels[1], demo_frame_play comes out an instruction
// shorter (tried).
extern dg_chanl D_800B416C;

void demo_pose_joints(dg_obj *obj, int n);
void demo_render(dg_chanl *chanl, int buffer);
void demo_list_init(demo_node *n);
void demo_list_add(demo_node *list, demo_node *n);
void demo_list_remove(demo_node *list, demo_node *n);
int demo_event_start(demothrd_work *work, demo_event *ev, demo_item *it);
void demo_kill_kind(demothrd_work *work, int kind);
int demo_item_frame(demothrd_work *work, demo_frame *f, demo_item *it);
int demo_drop_kind28(demothrd_work *work, demo_frame *f);
int demo_model_frame(demothrd_work *work, demo_mstate *ms);
void demo_m1e1_tracks(demothrd_work *work, demo_mstate *ms, demo_model *m, demo_object *obj);
void demo_hind_rotors(demothrd_work *work, demo_mstate *ms, demo_model *m, demo_object *obj);
void demo_track_dust(SVECTOR *pos);
void m1e1_track_points(gm_object_full *left, gm_object_full *right, SVECTOR *out, int n);
extern int gamed_motor_on;             // gamed.c's
extern int gamed_motor_level;
extern SVECTOR demo_box_up;               // box_hzd_upright's up
extern anime_def demo_def_track_dust;
extern anime_def demo_def_track_spray;
extern anime_def demo_def_smoke;
extern anime_def demo_def_cannon_flash;
extern SVECTOR zero_vector;

// Reading on or off; writing on empties the cache.
void demo_cache_init(int read, int write)
{
    demo_cache_read = read;
    demo_cache_write = write;
    if (write) {
        printf("Cache Buffer Cleared\n");
        demo_cache_data = (char *)0x80700C00;
        ((demo_cache_entry *)0x80700000)->id = 0;
        demo_cache_next = (demo_cache_entry *)0x80700000;
    }
    if (read) {
        printf("Cache Read Enable\n");
    }
}

void demo_cache_clear(void)
{
    ((demo_cache_entry *)0x80700000)->id = 0;
}

// Room under id for size bytes, made the next multiple of 16 above; 0 when writing is off or the cache is
// full (256 entries, data to 0x807FFFFF).
int demo_cache_add(int id, void **out, int size)
{
    demo_cache_entry *e;
    char *data, *end;

    *out = 0;
    if (!demo_cache_write) {
        return 0;
    }
    e = demo_cache_next;
    data = demo_cache_data;
    size = (size + 16) / 16 * 16;
    end = data + size;
    if ((unsigned int)end > 0x807FFFFF) {
        return 0;
    }
    if (e - (demo_cache_entry *)0x80700000 >= 256) {
        return 0;
    }
    e->id = id;
    e->data = data;
    e->size = size;
    *out = data;
    demo_cache_next = e + 1;
    e[1].id = 0;
    demo_cache_data = end;
    return 1;
}

// The size of id's data (and *out), or 0; only while reading is on.
int demo_cache_find(int id, void **out)
{
    demo_cache_entry *e;

    *out = 0;
    if (demo_cache_read) {
        for (e = (demo_cache_entry *)0x80700000; e->id; e++) {
            if (e->id == id) {
                *out = e->data;
                return e->size;
            }
        }
    }
    return 0;
}

// Channel 0's renderer swapped for the demo's, the game's state, camera, item and weapon kept; the header,
// resources and models copied; each model's object made (by name: lights, the tank's track parts, the hind's
// rotors) and the camera's null object. 0 when something is not loaded or not made.
int demo_setup(demothrd_work *work, demo_header *data)
{
    demo_resource *res;
    demo_model *m;
    demo_object *obj;
    int i;

    work->old_renderer = chanl_set_renderer(0, demo_render);
    work->old_status = GM_GameStatus;
    work->camera = *(demo_camera *)&camera_cam;
    work->item = D_800B7534.item;
    work->weapon = D_800B7534.weapon;
    data->resources = (demo_resource *)((char *)data + (int)data->resources);
    data->models = (demo_model *)((char *)data + (int)data->models);
    demo_list_init(&work->list);
    work->header = mem_alloc_area2(sizeof(demo_header));
    if (!work->header) {
        return 0;
    }
    *work->header = *data;
    work->header->resources = 0;
    work->header->models = 0;
    if (!(work->header->resources = mem_alloc_area2(data->n_resources * sizeof(demo_resource) + 1))) {
        return 0;
    }
    if (!(work->header->models = mem_alloc_area2(data->n_models * sizeof(demo_model) + 1))) {
        return 0;
    }
    memcpy(work->header->resources, data->resources, work->header->n_resources * sizeof(demo_resource));
    memcpy(work->header->models, data->models, work->header->n_models * sizeof(demo_model));
    res = work->header->resources;
    for (i = 0; i < work->header->n_resources; i++, res++) {
        if (!GV_GetCache(res->id)) {
            printf("Noload model ( Stage )\n");
            return 0;
        }
    }
    if (!(work->objects = mem_alloc_area2(work->header->n_models * sizeof(demo_object) + 1))) {
        return 0;
    }
    memset(work->objects, 0, work->header->n_models * sizeof(demo_object));
    obj = work->objects;
    m = work->header->models;
    for (i = 0; i < work->header->n_models; i++, m++, obj++) {
        if (!GV_GetCache(m->cache_id)) {
            printf("Noload model ( Scene = No.%d )\n", i + 1);
            return 0;
        }
        if (InitControl(&obj->ctrl, m->ctrl_name, work->maps) < 0) {
            printf("Error init control ( Scene = No.%d )\n", i + 1);
            return 0;
        }
        obj->ctrl.radius = 0;
        obj->ctrl.interp = 0;
        if (m->flags & 1) {
            GM_InitObject(&obj->obj, m->name, 0x4F, 0);
            continue;
        }
        if (m->name == name_code("16d_o4a") || m->name == name_code("16d_o5a") ||
            m->name == name_code("16d_o6a") || m->name == name_code("16d_o7a") ||
            m->name == name_code("16d_o8a") || m->name == name_code("16d_o9a") ||
            m->name == name_code("16d_o10a") || m->name == name_code("16d_o4b") ||
            m->name == name_code("16d_o5b") || m->name == name_code("16d_o6b") ||
            m->name == name_code("16d_o7b") || m->name == name_code("16d_o8b") ||
            m->name == name_code("16d_o9b") || m->name == name_code("16d_o10b") ||
            m->name == name_code("16d_o4c") || m->name == name_code("16d_o5c") ||
            m->name == name_code("16d_o6c") || m->name == name_code("16d_o7c") ||
            m->name == name_code("16d_o8c") || m->name == name_code("16d_o9c") ||
            m->name == name_code("16d_o10c")) {
            GM_InitObject(&obj->obj, m->name, 5, 0);
        } else if (m->name == name_code("02a_r8")) {
            obj->light[0].t[0] = 100;
            obj->light[0].t[1] = 110;
            obj->light[0].t[2] = 110;
            GM_InitObject(&obj->obj, m->name, 0x10D, 0);
        } else if (m->name == name_code("mgrexw") || m->name == name_code("mgrexll") ||
                   m->name == name_code("mgrexrl") || m->name == name_code("pit_t") ||
                   m->name == name_code("pit_u") || m->name == name_code("pit_liq") ||
                   m->name == name_code("radar_f1") || m->name == name_code("radar_f2") ||
                   m->name == name_code("radar_f3") || m->name == name_code("l_hatch1") ||
                   m->name == name_code("l_hatch2") || m->name == name_code("l_hatch3") ||
                   m->name == name_code("l_hatch4") || m->name == name_code("r_hatch1") ||
                   m->name == name_code("r_hatch2") || m->name == name_code("r_hatch3") ||
                   m->name == name_code("r_hatch4")) {
            obj->light[0].t[0] = 64;
            obj->light[0].t[1] = 64;
            obj->light[0].t[2] = 64;
            GM_InitObject(&obj->obj, m->name, 0x10D, 0);
        } else {
            GM_InitObject(&obj->obj, m->name, 0xD, 0);
        }
        GM_ConfigObjectJoint(&obj->obj.head);
        GM_ConfigObjectLight(&obj->obj.head, obj->light);
        obj->obj.head.objs->flags |= 0x80;
        if (m->name == name_code("m1e1") || m->name == name_code("m1e1demo")) {
            if (!(obj->extra = mem_alloc_area2(sizeof(demo_m1e1)))) {
                return 0;
            }
            memset(obj->extra, 0, sizeof(demo_m1e1));
            GM_InitObject(&((demo_m1e1 *)obj->extra)->lpart[0], name_code("m1e1cl1"), 0x12D, 0);
            GM_InitObject(&((demo_m1e1 *)obj->extra)->lpart[1], name_code("m1e1cl2"), 0x12D, 0);
            GM_InitObject(&((demo_m1e1 *)obj->extra)->lpart[2], name_code("m1e1cl3"), 0x12D, 0);
            GM_InitObject(&((demo_m1e1 *)obj->extra)->rpart[0], name_code("m1e1cr1"), 0x12D, 0);
            GM_InitObject(&((demo_m1e1 *)obj->extra)->rpart[1], name_code("m1e1cr2"), 0x12D, 0);
            GM_InitObject(&((demo_m1e1 *)obj->extra)->rpart[2], name_code("m1e1cr3"), 0x12D, 0);
            GM_ConfigObjectJoint(&((demo_m1e1 *)obj->extra)->lpart[0].head);
            GM_ConfigObjectJoint(&((demo_m1e1 *)obj->extra)->lpart[1].head);
            GM_ConfigObjectJoint(&((demo_m1e1 *)obj->extra)->lpart[2].head);
            GM_ConfigObjectJoint(&((demo_m1e1 *)obj->extra)->rpart[0].head);
            GM_ConfigObjectJoint(&((demo_m1e1 *)obj->extra)->rpart[1].head);
            GM_ConfigObjectJoint(&((demo_m1e1 *)obj->extra)->rpart[2].head);
            GM_ConfigObjectLight(&((demo_m1e1 *)obj->extra)->lpart[0].head, obj->light);
            GM_ConfigObjectLight(&((demo_m1e1 *)obj->extra)->lpart[1].head, obj->light);
            GM_ConfigObjectLight(&((demo_m1e1 *)obj->extra)->lpart[2].head, obj->light);
            GM_ConfigObjectLight(&((demo_m1e1 *)obj->extra)->rpart[0].head, obj->light);
            GM_ConfigObjectLight(&((demo_m1e1 *)obj->extra)->rpart[1].head, obj->light);
            GM_ConfigObjectLight(&((demo_m1e1 *)obj->extra)->rpart[2].head, obj->light);
            ((demo_m1e1 *)obj->extra)->threshold = 0x53;
        } else if (m->name == name_code("hind") || m->name == name_code("hinddemo")) {
            if (!(obj->extra = mem_alloc_area2(16))) {
                return 0;
            }
            memset(obj->extra, 0, 16);
        }
    }
    if (!GV_GetCache(cache_name_id("null", 'k'))) {
        printf("Noload model ( null.kmd )\n");
        return 0;
    }
    if (InitControl(&work->null_ctrl, 0, work->maps) < 0) {
        printf("Error init control ( null.kmd )\n");
        return 0;
    }
    work->null_ctrl.radius = 0;
    work->null_ctrl.interp = 0;
    GM_InitObject(&work->null_obj, name_code("null"), 0xD, 0);
    GM_ConfigObjectJoint(&work->null_obj.head);
    GM_ConfigObjectLight(&work->null_obj.head, work->null_light);
    GM_GameStatus |= 0x80000000;
    work->null_obj.head.objs->flags |= 0x80;
    return 1;
}

// Everything the set-up and the events made freed, and what it kept put back. The control freed is the
// one after the last object's (the loop's end). The GM_GameStatus changes here (flag 2's 0x1000000, the
// set-up's 0x80000000 cleared) are overwritten by the kept value.
int demo_end(demothrd_work *work)
{
    demo_item *it;
    demo_object *obj;
    demo_model *m;
    int i;

    if (work->flags & 2) {
        GM_GameStatus |= 0x1000000;
    }
    for (it = (demo_item *)work->list.next; (demo_node *)it != &work->list; it = (demo_item *)work->list.next) {
        if (it->actor) {
            actor_destroy_listed(it->actor);
        }
        if (it->actor2) {
            actor_destroy_listed(it->actor2);
        }
        demo_list_remove(&work->list, &it->node);
        mem_free_area2((char *)it);
    }
    if (work->objects) {
        obj = work->objects;
        m = work->header->models;
        for (i = 0; i < work->header->n_models; i++, m++, obj++) {
            GM_FreeObject(&obj->obj.head);
            if (obj->extra) {
                if (m->name == name_code("m1e1") || m->name == name_code("m1e1demo")) {
                    GM_FreeObject(&((demo_m1e1 *)obj->extra)->lpart[0].head);
                    GM_FreeObject(&((demo_m1e1 *)obj->extra)->lpart[1].head);
                    GM_FreeObject(&((demo_m1e1 *)obj->extra)->lpart[2].head);
                    GM_FreeObject(&((demo_m1e1 *)obj->extra)->rpart[0].head);
                    GM_FreeObject(&((demo_m1e1 *)obj->extra)->rpart[1].head);
                    GM_FreeObject(&((demo_m1e1 *)obj->extra)->rpart[2].head);
                }
                mem_free_area2(obj->extra);
            }
        }
        control_free(&obj->ctrl);
        mem_free_area2((char *)work->objects);
    }
    GM_FreeObject(&work->null_obj.head);
    control_free(&work->null_ctrl);
    if (work->header) {
        if (work->header->resources) {
            mem_free_area2((char *)work->header->resources);
        }
        if (work->header->models) {
            mem_free_area2((char *)work->header->models);
        }
        mem_free_area2((char *)work->header);
    }
    GM_GameStatus &= 0x7FFFFFFF;
    chanl_set_renderer(0, work->old_renderer);
    GM_GameStatus = work->old_status;
    *(demo_camera *)&camera_cam = work->camera;
    D_800B7534.item = work->item;
    D_800B7534.weapon = work->weapon;
    return 1;
}

// A frame: the null object to the camera, the items the frame's events still carry kept and new ones made
// (demo_event_start), the others freed once their actors are gone; the models moved and the camera set.
// v.vx is written three times where the null object's turn is worked out; vy and vz are whatever the stack
// holds. When an item cannot be had, 1 at once: the frame's other events, the models and the camera are
// left as they were.
int demo_frame_play(demothrd_work *work, demo_frame *f)
{
    SVECTOR v, rot;
    VECTOR t;
    demo_event *ev;
    demo_item *it, *next;
    demo_mstate *m;
    int i;
    dg_chanl *ch;

    f->events = (demo_event *)((char *)f + (int)f->events);
    f->models = (char *)f + (int)f->models;
    work->null_ctrl.pos.vx = f->eye[0];
    work->null_ctrl.pos.vy = f->eye[1];
    work->null_ctrl.pos.vz = f->eye[2];
    v.vx = (f->target[0] - f->eye[0]) >> 2;
    v.vx = (f->target[1] - f->eye[1]) >> 2;
    v.vx = (f->target[2] - f->eye[2]) >> 2;
    work->null_ctrl.rot.vx = ratan2(v.vy, SquareRoot0(v.vx * v.vx + v.vz * v.vz));
    work->null_ctrl.rot.vy = ratan2(v.vx, v.vz);
    work->null_ctrl.rot.vz = f->roll;
    GM_ActControl(&work->null_ctrl);
    object_act(&work->null_obj.head);
    light_get_matrix(&work->null_ctrl.pos, work->null_light);
    work->f268 = 0;
    work->f26C = 0;
    for (it = (demo_item *)work->list.next; (demo_node *)it != &work->list; it = (demo_item *)it->node.next) {
        it->alive = 0;
    }
    ev = f->events;
    for (i = 0; i < f->n_events; i++, ev++) {
        it = (demo_item *)work->list.next;
        if ((demo_node *)it != &work->list) {
            do {
                if (it->event.id == ev->id) {
                    it->alive = 1;
                    break;
                }
                it = (demo_item *)it->node.next;
            } while ((demo_node *)it != &work->list);
            if (it->event.id == ev->id) {
                continue;
            }
        }
        it = mem_alloc_area2(sizeof(demo_item));
        if (!it) {
            return 1;
        }
        memset(it, 0, sizeof(demo_item));
        demo_list_add(&work->list, &it->node);
        it->alive = 1;
        it->event = *ev;
        if (!demo_event_start(work, ev, it)) {
            return 0;
        }
    }
    next = (demo_item *)work->list.next;
    while ((demo_node *)next != &work->list) {
        it = next;
        next = (demo_item *)it->node.next;
        if (it->alive != 1 && !it->actor) {
            demo_list_remove(&work->list, &it->node);
            mem_free_area2((char *)it);
        }
    }
    for (it = (demo_item *)work->list.next; (demo_node *)it != &work->list; it = (demo_item *)it->node.next) {
        if (!demo_item_frame(work, f, it)) {
            return 0;
        }
    }
    demo_drop_kind28(work, f);
    m = f->models;
    for (i = 0; i < f->n_models; i++, m++) {
        if (!demo_model_frame(work, m)) {
            return 0;
        }
    }
    camera_final.v.eye.vx = f->eye[0];
    camera_final.v.eye.vy = f->eye[1];
    camera_final.v.eye.vz = f->eye[2];
    camera_final.v.target.vx = f->target[0];
    camera_final.v.target.vy = f->target[1];
    camera_final.v.target.vz = f->target[2];
    chanl_channels[1].screen_dist = f->dist;
    v.vx = f->target[0] - f->eye[0];
    v.vy = f->target[1] - f->eye[1];
    v.vz = f->target[2] - f->eye[2];
    rot.vx = -ratan2(v.vy, SquareRoot0(v.vx * v.vx + v.vz * v.vz));
    rot.vy = ratan2(v.vx, v.vz);
    rot.vz = 0x800;
    v.vx = f->eye[0];
    v.vy = f->eye[1];
    v.vz = f->eye[2];
    geom_place(&v, &rot);
    memset(&rot, 0, sizeof(SVECTOR));
    rot.vz = f->roll;
    geom_turn(&rot);
    ch = &D_800B416C;
    ReadRotMatrix(&ch->eye);
    matrix_transpose(&ch->eye, &ch->view);
    t.vx = -chanl_channels[1].eye.t[0];
    t.vy = -chanl_channels[1].eye.t[1];
    t.vz = -chanl_channels[1].eye.t[2];
    ApplyMatrixLV(&ch->view, &t, (VECTOR *)ch->view.t);
    return 1;
}

// An event's start, by kind: mostly a character's maker (GM_GetCharaID) called with the event's position,
// turn, matrices or arguments, its actor kept in the item where the event lasts. Kind 60 also passes the
// halfword after the event (the next event's id). Always 1.
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
int demo_event_start(demothrd_work *work, demo_event *ev, demo_item *it)
{
    int heights[2];
    message msg;
    SVECTOR pos, rot, v1, v2;
    MATRIX world, m;
    demo_make f;
    demo_model *model;
    demo_object *obj;
    demo_item *it2;
    int i, type, n;

    pos.vx = ev->b[0];
    pos.vy = ev->b[1];
    pos.vz = ev->b[2];
    rot.vx = ev->a[0];
    rot.vy = ev->a[1];
    rot.vz = ev->a[2];
    geom_place(&pos, &zero_vector);
    ReadRotMatrix(&world);
    geom_place(&pos, &rot);
    ReadRotMatrix(&m);
    switch (ev->kind) {
    case 1:
        f = (demo_make)GM_GetCharaID(1);
        if (f) {
            f(&world, blast_settings[3]);
        }
        break;
    case 2:
        f = (demo_make)GM_GetCharaID(2);
        if (f) {
            f(&pos);
        }
        break;
    case 3:
    case 4:
        demo_kill_kind(work, 4);
        switch (ev->kind) {
        case 3:
            f = (demo_make)GM_GetCharaID(3);
            if (f) {
                if (ev->arg.s[2] == 0) {
                    f(1, ev->arg.i[0]);
                } else {
                    f(3, ev->arg.i[0]);
                }
            }
            break;
        case 4:
            f = (demo_make)GM_GetCharaID(4);
            if (f) {
                if (ev->arg.s[2] == 0) {
                    it->actor = f(0, ev->arg.i[0]);
                } else {
                    it->actor = f(2, ev->arg.i[0]);
                }
            }
            break;
        }
        break;
    case 5:
        f = (demo_make)GM_GetCharaID(5);
        if (f) {
            f(ev->arg.s[2], ev->arg.s[3], 0, ev->arg.i[0], ev->arg.i[2]);
        }
        break;
    case 6:
        f = (demo_make)GM_GetCharaID(6);
        if (f) {
            if (ev->arg.s[0] == 0) {
                ((demo_call)f)(&world, 2);
            } else {
                ((demo_call)f)(&world, 0);
            }
        }
        break;
    case 7:
        f = (demo_make)GM_GetCharaID(7);
        if (f) {
            if (ev->arg.s[0] == 0) {
                ((demo_call)f)(&world, 3);
            } else {
                ((demo_call)f)(&world, 1);
            }
        }
        break;
    case 8:
        f = (demo_make)GM_GetCharaID(8);
        if (f) {
            f(&pos);
        }
        break;
    case 9:
        if (ev->arg.s[0] != 4) {
            f = (demo_make)GM_GetCharaID(9);
            if (f) {
                f(&m, ev->arg.s[0]);
            }
        } else {
            f = (demo_make)GM_GetCharaID(10);
            if (f) {
                f(&m, 0xFF);
            }
        }
        break;
    case 10:
        f = (demo_make)GM_GetCharaID(11);
        if (f) {
            f(ev->arg.i[0], &m, ev->arg.s[2], ev->arg.s[3], ev->arg.s[4], ev->arg.s[5], ev->arg.s[6], ev->arg.s[7],
              ev->arg.s[8]);
        }
        break;
    case 11:
        f = (demo_make)GM_GetCharaID(12);
        if (f) {
            f(&m);
        }
        break;
    case 12:
        f = (demo_make)GM_GetCharaID(13);
        if (f) {
            if (ev->arg.s[0] == 4 || ev->arg.s[0] == 5 || ev->arg.s[0] == 6 || ev->arg.s[0] == 7) {
                f(&pos, ev->arg.s[0], ev->arg.i[1], ev->arg.i[2]);
            } else {
                it->actor = f(&pos, ev->arg.s[0], ev->arg.i[1], ev->arg.i[2]);
            }
        }
        break;
    case 13:
        f = (demo_make)GM_GetCharaID(14);
        if (f) {
            f(&m);
        }
        break;
    case 14:
        obj = work->objects;
        model = work->header->models;
        for (i = 0; i < work->header->n_models; i++, model++, obj++) {
            if (model->f0 == ev->arg.i[0]) {
                break;
            }
        }
        if (i < work->header->n_models) {
            for (it2 = (demo_item *)work->list.next; (demo_node *)it2 != &work->list;
                 it2 = (demo_item *)it2->node.next) {
                if (it2->event.kind == 14 && it2->event.arg.i[0] == ev->arg.i[0] && it2->actor) {
                    actor_destroy_listed(it2->actor);
                    it2->actor = 0;
                }
            }
            if (ev->arg.s[6] != 1) {
                f = (demo_make)GM_GetCharaID(15);
                if (f) {
                    it->actor = f(&obj->obj, *(demo_pair *)&ev->arg.s[2], *(demo_pair *)&ev->arg.s[4], &it->f48,
                                  &it->f4C, ev->arg.c[14], ev->arg.c[16], ev->arg.c[18]);
                }
            }
        }
        break;
    case 15:
        pos.vy += 100;
        i = floor_find(work->null_ctrl.map->hzd, &pos, 1);
        floor_hit_heights(heights);
        if (i & 1) {
            pos.vy = heights[0];
        } else if (i & 2) {
            pos.vy = heights[1];
        } else {
            pos.vy = ev->b[1];
        }
        f = (demo_make)GM_GetCharaID(16);
        if (f) {
            it->actor = f(&m, ev->arg.s[0], pos.vy);
        }
        break;
    case 16:
        memset(&msg, 0, sizeof(message));
        msg.address = ev->arg.i[0];
        msg.data[0] = ev->arg.i[1];
        msg.data[1] = ev->arg.i[2];
        msg.data[2] = ev->arg.i[3];
        msg.data[3] = ev->arg.i[4];
        msg.data[4] = ev->arg.i[5];
        msg.data[5] = ev->arg.i[6];
        msg.data[6] = ev->arg.i[7];
        msg.n = 7;
        message_send(&msg);
        break;
    case 17:
        f = (demo_make)GM_GetCharaID(17);
        if (f) {
            ((demo_call)f)(&m);
        }
        break;
    case 18:
        if (ev->arg.s[0] == 0) {
            f = (demo_make)GM_GetCharaID(18);
            if (f) {
                f(&pos, ev->arg.i[3], ev->arg.s[8], &work->f26C, ev->arg.s[9], ev->arg.s[10], ev->arg.s[11]);
            }
        } else if (ev->arg.s[0] == 1) {
            v1.vx = ev->arg.s[1];
            v1.vy = ev->arg.s[2];
            v1.vz = ev->arg.s[3];
            f = (demo_make)GM_GetCharaID(19);
            if (f) {
                f(&pos, &v1, ev->arg.i[2], &work->f26C, ev->arg.s[9], ev->arg.s[10], ev->arg.s[11]);
            }
        } else {
            work->f26C = 1;
        }
        break;
    case 19:
    case 20:
    case 21:
    case 30:
        for (it2 = (demo_item *)work->list.next; (demo_node *)it2 != &work->list; it2 = (demo_item *)it2->node.next) {
            if ((it2->event.kind == 19 || it2->event.kind == 20 || it2->event.kind == 21 || it2->event.kind == 30) &&
                it2->actor) {
                actor_destroy_listed(it2->actor);
                if (it2->actor2) {
                    actor_destroy_listed(it2->actor2);
                }
                it2->actor = 0;
                it2->actor2 = 0;
            }
        }
        switch (ev->kind) {
        case 19:
            if (ev->arg.s[0] != 1) {
                f = (demo_make)GM_GetCharaID(20);
                if (f) {
                    it->actor = f(&work->null_ctrl, &work->null_obj, 0);
                }
            }
            break;
        case 20:
            if (ev->arg.s[0] != 1) {
                f = (demo_make)GM_GetCharaID(21);
                if (f) {
                    it->actor = f(&work->null_ctrl, &work->null_obj, 0);
                    if (ev->arg.s[1]) {
                        f = (demo_make)GM_GetCharaID(22);
                        if (f) {
                            it->actor2 = f(5);
                        }
                    }
                }
            }
            break;
        case 21:
            if (ev->arg.s[0] != 1) {
                f = (demo_make)GM_GetCharaID(23);
                if (f) {
                    it->actor = f(&work->null_ctrl, &work->null_obj, 0);
                    if (ev->arg.s[1]) {
                        f = (demo_make)GM_GetCharaID(24);
                        if (f) {
                            it->actor2 = f(6);
                        }
                    }
                }
            }
            break;
        case 30:
            if (ev->arg.s[0] != 1) {
                f = (demo_make)GM_GetCharaID(34);
                if (f) {
                    it->actor = f();
                }
            }
            break;
        }
        break;
    case 22:
        f = (demo_make)GM_GetCharaID(25);
        if (f) {
            f(&pos);
        }
        break;
    case 23:
        obj = work->objects;
        model = work->header->models;
        for (i = 0; i < work->header->n_models; i++, model++, obj++) {
            if (model->f0 == ev->arg.i[1]) {
                break;
            }
        }
        if (i < work->header->n_models) {
            for (it2 = (demo_item *)work->list.next; (demo_node *)it2 != &work->list;
                 it2 = (demo_item *)it2->node.next) {
                if (it2->event.kind == 23 && it2->event.arg.i[1] == ev->arg.i[1] && it2->actor) {
                    actor_destroy_listed(it2->actor);
                    it2->actor = 0;
                }
            }
            if (ev->arg.s[0] != 1 && ev->kind == 23) {
                if (ev->arg.s[4] == 0) {
                    f = (demo_make)GM_GetCharaID(26);
                    if (f) {
                        it->actor = f(&work->null_ctrl, &obj->obj, 0);
                    }
                } else {
                    f = (demo_make)GM_GetCharaID(27);
                    if (f) {
                        it->actor = f(&work->null_ctrl, &obj->obj, 0);
                    }
                }
            }
        }
        break;
    case 24:
        obj = work->objects;
        model = work->header->models;
        for (i = 0; i < work->header->n_models; i++, model++, obj++) {
            if (model->f0 == ev->arg.i[1]) {
                break;
            }
        }
        if (i < work->header->n_models) {
            for (it2 = (demo_item *)work->list.next; (demo_node *)it2 != &work->list;
                 it2 = (demo_item *)it2->node.next) {
                if (it2->event.kind == 24 && it2->event.arg.i[1] == ev->arg.i[1] && it2->actor) {
                    actor_destroy_listed(it2->actor);
                    it2->actor = 0;
                }
            }
            if (ev->arg.s[0] == 0) {
                f = (demo_make)GM_GetCharaID(28);
                if (f) {
                    it->actor = f(&obj->obj, ev->arg.i[2]);
                }
            }
        }
        break;
    case 25:
        obj = work->objects;
        model = work->header->models;
        for (i = 0; i < work->header->n_models; i++, model++, obj++) {
            if (model->f0 == ev->arg.i[0]) {
                break;
            }
        }
        if (i < work->header->n_models) {
            f = (demo_make)GM_GetCharaID(29);
            if (f) {
                f(&obj->obj, ev->arg.s[2], ev->arg.s[3], ev->arg.i[2], ev->arg.s[6]);
            }
        }
        break;
    case 26:
        f = (demo_make)GM_GetCharaID(30);
        if (f) {
            f(&m, ev->arg.i[0]);
        }
        break;
    case 27:
        demo_kill_kind(work, 27);
        if (ev->arg.s[0] == 0) {
            f = (demo_make)GM_GetCharaID(31);
            if (f) {
                it->actor = f(ev->arg.s[1], ev->arg.s[2], ev->arg.s[3]);
            }
        }
        break;
    case 28:
        it2 = (demo_item *)work->list.next;
        while ((demo_node *)it2 != &work->list && (it2->event.kind != 28 || !it2->actor)) {
            it2 = (demo_item *)it2->node.next;
        }
        pos.vx = ev->arg.s[0];
        pos.vy = ev->arg.s[1];
        pos.vz = ev->arg.s[2];
        rot.vx = ev->arg.s[3];
        rot.vy = ev->arg.s[4];
        rot.vz = ev->arg.s[5];
        if ((demo_node *)it2 == &work->list) {
            f = (demo_make)GM_GetCharaID(32);
            if (!f) {
                break;
            }
            it->actor = f(&it->matrix);
            it2 = it;
        }
        geom_place(&pos, &rot);
        ReadRotMatrix(&it2->matrix);
        break;
    case 29:
        demo_kill_kind(work, 29);
        if (ev->arg.s[0] == 0) {
            f = (demo_make)GM_GetCharaID(33);
            if (f) {
                it->actor = f(ev->arg.i[1], ev->arg.i[2]);
            }
        }
        break;
    case 31:
        work->f268 = 1;
        work->f26C = 1;
        for (it2 = (demo_item *)work->list.next; (demo_node *)it2 != &work->list; it2 = (demo_item *)it2->node.next) {
            if (it2->actor) {
                actor_destroy_listed(it2->actor);
                if (it2->actor2) {
                    actor_destroy_listed(it2->actor2);
                }
                it2->actor = 0;
                it2->actor2 = 0;
            }
        }
        break;
    case 32:
        if (ev->arg.s[6] == 1) {
            for (it2 = (demo_item *)work->list.next; (demo_node *)it2 != &work->list;
                 it2 = (demo_item *)it2->node.next) {
                if (it2->event.kind == 32 && it2->actor) {
                    actor_destroy_listed(it2->actor);
                    it2->actor = 0;
                }
            }
        } else {
            f = (demo_make)GM_GetCharaID(35);
            if (f) {
                type = ev->arg.s[0];
                n = type + 2;
                if (type == 2 || type == 3 || type == 4 || type == 5) {
                    f(&pos, n, ev->arg.i[1], ev->arg.i[2]);
                } else {
                    it->actor = f(&pos, n, ev->arg.i[1], ev->arg.i[2]);
                }
            }
        }
        break;
    case 33:
        v1.vx = ev->arg.s[0];
        v1.vy = ev->arg.s[1];
        v1.vz = ev->arg.s[2];
        f = (demo_make)GM_GetCharaID(36);
        if (f) {
            f(&pos, &v1, ev->arg.i[2]);
        }
        break;
    case 34:
        demo_kill_kind(work, 34);
        if (ev->arg.s[0] == 0) {
            f = (demo_make)GM_GetCharaID(37);
            if (f) {
                it->actor = f(ev->arg.s[1], ev->arg.s[2], ev->arg.s[3]);
            }
        }
        break;
    case 35:
        v1.vx = ev->arg.s[0];
        v1.vy = ev->arg.s[1];
        v1.vz = ev->arg.s[2];
        if (ev->arg.s[3] != 4) {
            f = (demo_make)GM_GetCharaID(38);
            if (f) {
                ((demo_call)f)(&pos, &v1, ev->arg.s[3]);
            }
        } else {
            f = (demo_make)GM_GetCharaID(39);
            if (f) {
                ((demo_call)f)(&pos, &v1, ev->arg.c[8], ev->arg.c[10], ev->arg.c[12]);
            }
        }
        break;
    case 36:
        demo_kill_kind(work, 36);
        if (ev->arg.s[0] == 0) {
            f = (demo_make)GM_GetCharaID(40);
            if (f) {
                it->actor = f();
            }
        }
        break;
    case 37:
        demo_kill_kind(work, 37);
        if (ev->arg.s[0] == 0) {
            f = (demo_make)GM_GetCharaID(41);
            if (f) {
                it->actor = f();
            }
        }
        break;
    case 38:
        obj = work->objects;
        model = work->header->models;
        for (i = 0; i < work->header->n_models; i++, model++, obj++) {
            if (model->name == name_code("hind") || model->name == name_code("hinddemo")) {
                break;
            }
        }
        if (i < work->header->n_models) {
            ((demo_hind *)obj->extra)->speed[0] = ev->arg.i[0];
            ((demo_hind *)obj->extra)->speed[1] = ev->arg.i[1];
        }
        break;
    case 39:
        f = (demo_make)GM_GetCharaID(42);
        if (f) {
            f(&pos);
        }
        break;
    case 40:
        f = (demo_make)GM_GetCharaID(43);
        if (f) {
            type = ev->arg.s[0];
            n = type + 4;
            if (type == 0 || type == 1 || type == 2 || type == 3) {
                f(&pos, n, ev->arg.i[1], ev->arg.i[2]);
            } else {
                it->actor = f(&pos, n, ev->arg.i[1], ev->arg.i[2]);
            }
        }
        break;
    case 41:
        it2 = (demo_item *)work->list.next;
        while ((demo_node *)it2 != &work->list && (it2->event.kind != 41 || !it2->actor)) {
            it2 = (demo_item *)it2->node.next;
        }
        if ((demo_node *)it2 == &work->list) {
            if (ev->arg.s[0] != 1) {
                f = (demo_make)GM_GetCharaID(44);
                if (f) {
                    it->actor = f(ev->arg.i[2], &ev->arg.s[1]);
                }
            }
        } else if (ev->arg.s[0] == 0) {
            actor_destroy_listed(it2->actor);
            it2->actor = 0;
        } else if (it2->event.arg.i[2] != ev->arg.i[2]) {
            actor_destroy_listed(it2->actor);
            it2->actor = 0;
            f = (demo_make)GM_GetCharaID(44);
            if (f) {
                it->actor = f(ev->arg.i[2], &ev->arg.s[1]);
            }
        } else {
            *(demo_pair *)&it2->event.arg.s[1] = *(demo_pair *)&ev->arg.s[1];
        }
        break;
    case 42:
        obj = work->objects;
        model = work->header->models;
        for (i = 0; i < work->header->n_models; i++, model++, obj++) {
            if (model->f0 == ev->arg.i[0]) {
                break;
            }
        }
        if (i < work->header->n_models) {
            for (it2 = (demo_item *)work->list.next; (demo_node *)it2 != &work->list;
                 it2 = (demo_item *)it2->node.next) {
                if (it2->event.kind == 42 && it2->event.arg.i[0] == ev->arg.i[0] && it2->actor) {
                    actor_destroy_listed(it2->actor);
                    it2->actor = 0;
                }
            }
            if (ev->arg.s[2] != 1) {
                f = (demo_make)GM_GetCharaID(45);
                if (f) {
                    it->actor = f(&obj->obj.head.objs->parts[4]);
                }
            }
        }
        break;
    case 43:
        for (it2 = (demo_item *)work->list.next; (demo_node *)it2 != &work->list; it2 = (demo_item *)it2->node.next) {
            if (it2->event.kind == 43 && it2->actor) {
                actor_destroy_listed(it2->actor);
                it2->actor = 0;
            }
        }
        if (ev->arg.s[0] == 0) {
            f = (demo_make)GM_GetCharaID(46);
            if (f) {
                it->actor = f();
            }
        }
        break;
    case 44:
        v1.vx = ev->arg.s[0];
        v1.vy = ev->arg.s[1];
        v1.vz = ev->arg.s[2];
        f = (demo_make)GM_GetCharaID(47);
        if (f) {
            f(&pos, &v1, ev->arg.s[3], ev->arg.s[4]);
        }
        break;
    case 45:
        v1.vx = ev->arg.s[0];
        v1.vy = ev->arg.s[1];
        v1.vz = ev->arg.s[2];
        f = (demo_make)GM_GetCharaID(48);
        if (f) {
            f(ev->arg.s[7], ev->arg.i[2], ev->arg.s[6], &pos, &v1);
        }
        break;
    case 46:
        v1.vx = ev->arg.s[0];
        v1.vy = ev->arg.s[1];
        v1.vz = ev->arg.s[2];
        v2.vx = ev->arg.s[3];
        v2.vy = ev->arg.s[4];
        v2.vz = ev->arg.s[5];
        f = (demo_make)GM_GetCharaID(49);
        if (f) {
            f(ev->arg.s[9], ev->arg.i[3], ev->arg.s[8], &pos, &v1, &v2, ev->arg.c[20], ev->arg.c[22], ev->arg.c[24]);
        }
        break;
    case 47:
        f = (demo_make)GM_GetCharaID(50);
        if (f) {
            f(ev->arg.s[0], &pos, &rot);
        }
        break;
    case 48:
        f = (demo_make)GM_GetCharaID(51);
        if (f) {
            f(&rot, &pos);
        }
        break;
    case 49:
        f = (demo_make)GM_GetCharaID(52);
        if (f) {
            f(&pos);
        }
        break;
    case 50:
        f = (demo_make)GM_GetCharaID(53);
        if (f) {
            f(&m);
        }
        break;
    case 51:
        f = (demo_make)GM_GetCharaID(54);
        if (f) {
            f(&pos);
        }
        break;
    case 52:
        v1.vx = ev->arg.s[8];
        v1.vy = ev->arg.s[9];
        v1.vz = ev->arg.s[10];
        v2.vx = ev->arg.s[11];
        v2.vy = ev->arg.s[12];
        v2.vz = ev->arg.s[13];
        if (ev->arg.s[14] == 0) {
            f = (demo_make)GM_GetCharaID(55);
            if (f) {
                f(ev->arg.i[0], ev->arg.i[1], &v1, &v2, ev->arg.s[4], ev->arg.i[3]);
            }
        } else {
            memset(&msg, 0, sizeof(message));
            msg.address = ev->arg.i[0];
            msg.data[0] = 0x3223;
            msg.n = 1;
            message_send(&msg);
        }
        break;
    case 53:
        f = (demo_make)GM_GetCharaID(57);
        if (f) {
            f(&pos, &rot, ev->arg.i[1], ev->arg.s[4], ev->arg.s[5], ev->arg.s[6], ev->arg.c[14], ev->arg.c[16],
              ev->arg.c[18]);
        }
        break;
    case 55:
        f = (demo_make)GM_GetCharaID(58);
        if (f) {
            f(ev->arg.s[0], ev->arg.i[1], ev->arg.s[4], ev->arg.s[5], ev->arg.s[6], ev->arg.s[7], &ev->arg.s[8],
              &ev->arg.s[10], ev->arg.s[12], ev->arg.s[13], ev->arg.s[14], ev->arg.s[15]);
        }
        break;
    case 56:
        f = (demo_make)GM_GetCharaID(59);
        if (f) {
            ((demo_call)f)(&pos);
        }
        break;
    case 57:
        switch (ev->arg.s[0]) {
        case 0:
            f = (demo_make)GM_GetCharaID(60);
            if (f) {
                ((demo_call)f)(&m);
            }
            break;
        case 1:
            f = (demo_make)GM_GetCharaID(61);
            if (f) {
                ((demo_call)f)(&m, 0);
            }
            break;
        case 2:
            f = (demo_make)GM_GetCharaID(61);
            if (f) {
                ((demo_call)f)(&m, 1);
            }
            break;
        }
        break;
    case 58:
        v1.vx = ev->arg.s[0];
        v1.vy = ev->arg.s[1];
        v1.vz = ev->arg.s[2];
        f = (demo_make)GM_GetCharaID(62);
        if (f) {
            f(&pos, &v1);
        }
        break;
    case 59:
        f = (demo_make)GM_GetCharaID(63);
        if (f) {
            f(&pos, ev->arg.i[0], ev->arg.i[1], ev->arg.i[2], ev->arg.s[6], ev->arg.s[7], ev->arg.s[8], ev->arg.s[9],
              ev->arg.s[10]);
        }
        break;
    case 60:
        f = (demo_make)GM_GetCharaID(64);
        if (f) {
            f(ev->arg.s[0], ev->arg.i[1], ev->arg.s[4], ev->arg.s[5], ev->arg.s[6], ev->arg.s[7], ev->arg.s[8],
              &ev->arg.s[9], &ev->arg.s[11], ev->arg.s[13], ev->arg.s[14], ev->arg.s[15], ev->arg.s[16]);
        }
        break;
    case 61:
        obj = work->objects;
        model = work->header->models;
        for (i = 0; i < work->header->n_models; i++, model++, obj++) {
            if (model->f0 == ev->arg.i[1]) {
                break;
            }
        }
        if (i < work->header->n_models) {
            f = (demo_make)GM_GetCharaID(65);
            if (f) {
                f(&obj->obj.head.objs->parts[4], ev->arg.s[0], ev->arg.s[1]);
            }
        }
        break;
    case 62:
        it2 = (demo_item *)work->list.next;
        while ((demo_node *)it2 != &work->list && (it2->event.kind != 62 || !it2->actor)) {
            it2 = (demo_item *)it2->node.next;
        }
        if (ev->arg.s[0] == 0) {
            if ((demo_node *)it2 != &work->list) {
                actor_destroy_listed(it2->actor);
                it2->actor = 0;
            }
            f = (demo_make)GM_GetCharaID(66);
            if (f) {
                v1.vx = ev->arg.s[1];
                v1.vy = ev->arg.s[2];
                v1.vz = ev->arg.s[3];
                it->actor = f(&v1, ev->arg.s[5], ev->arg.s[4] + 1);
            }
        } else if (ev->arg.s[0] == 1) {
            if ((demo_node *)it2 != &work->list) {
                actor_destroy_listed(it2->actor);
                it2->actor = 0;
            }
        } else if (ev->arg.s[0] == 2) {
            if ((demo_node *)it2 != &work->list) {
                memset(&msg, 0, sizeof(message));
                msg.address = 0x3B8E;
                if (ev->arg.s[6] == 0) {
                    msg.data[0] = 0xD182;
                } else {
                    msg.data[0] = 0x6B;
                }
                msg.data[1] = ev->arg.s[7];
                msg.n = 2;
                message_send(&msg);
            }
        }
        break;
    case 63:
        obj = work->objects;
        model = work->header->models;
        for (i = 0; i < work->header->n_models; i++, model++, obj++) {
            if (model->f0 == ev->arg.i[1]) {
                break;
            }
        }
        if (i < work->header->n_models) {
            for (it2 = (demo_item *)work->list.next; (demo_node *)it2 != &work->list;
                 it2 = (demo_item *)it2->node.next) {
                if (it2->event.kind == 63 && it2->event.arg.i[1] == ev->arg.i[1] && it2->actor) {
                    actor_destroy_listed(it2->actor);
                    it2->actor = 0;
                }
            }
            if (ev->arg.s[0] != 1) {
                f = (demo_make)GM_GetCharaID(67);
                if (f) {
                    it->actor = f(&obj->obj, &obj->ctrl.rot);
                }
            }
        }
        break;
    case 54:
    case 64:
        if (ev->arg.s[0]) {
            gamed_motor_on = 1;
        }
        if (ev->arg.s[1]) {
            gamed_motor_level = ev->arg.i[1];
        }
        break;
    case 65:
        demo_kill_kind(work, 65);
        if (ev->arg.s[0] == 0) {
            f = (demo_make)GM_GetCharaID(68);
            if (f) {
                it->actor = f();
            }
        }
        break;
    case 66:
        light_add(&pos, ev->arg.s[0], ev->arg.s[1]);
        break;
    case 67:
        obj = work->objects;
        model = work->header->models;
        for (i = 0; i < work->header->n_models; i++, model++, obj++) {
            if (model->f0 == ev->arg.i[0]) {
                break;
            }
        }
        if (i < work->header->n_models) {
            for (it2 = (demo_item *)work->list.next; (demo_node *)it2 != &work->list;
                 it2 = (demo_item *)it2->node.next) {
                if (it2->event.kind == 67 && it2->event.arg.i[0] == ev->arg.i[0] && it2->actor) {
                    actor_destroy_listed(it2->actor);
                    it2->actor = 0;
                }
            }
            if (ev->arg.s[2] != 1) {
                f = (demo_make)GM_GetCharaID(69);
                if (f) {
                    it->actor = f(&obj->obj.head.objs->parts[0]);
                }
            }
        }
        break;
    case 68:
        obj = work->objects;
        model = work->header->models;
        for (i = 0; i < work->header->n_models; i++, model++, obj++) {
            if (model->f0 == ev->arg.i[1]) {
                break;
            }
        }
        if (i < work->header->n_models) {
            it2 = (demo_item *)work->list.next;
            while ((demo_node *)it2 != &work->list && (it2->event.kind != 68 || !it2->actor)) {
                it2 = (demo_item *)it2->node.next;
            }
            if ((demo_node *)it2 == &work->list) {
                if (ev->arg.s[0] != 1) {
                    f = (demo_make)GM_GetCharaID(70);
                    if (f) {
                        it->v.vx = ev->arg.s[5];
                        it->v.vy = ev->arg.s[6];
                        it->v.vz = ev->arg.s[7];
                        if (ev->arg.s[4] == 0) {
                            it->v.pad = 0;
                        } else {
                            it->v.pad = -1;
                        }
                        it->actor = f(obj, &obj->obj, &it->v, model->cache_id);
                    }
                }
            } else if (ev->arg.s[0] == 1) {
                actor_destroy_listed(it2->actor);
                it2->actor = 0;
            } else {
                it2->v.vx = ev->arg.s[5];
                it2->v.vy = ev->arg.s[6];
                it2->v.vz = ev->arg.s[7];
            }
        }
        break;
    case 69:
        f = (demo_make)GM_GetCharaID(71);
        if (f) {
            it->actor = f(&m, ev->arg.s[0], ev->arg.s[1], ev->arg.s[2], ev->arg.s[3]);
        }
        break;
    case 70:
        f = (demo_make)GM_GetCharaID(72);
        if (f) {
            f(&pos, ev->arg.s[0], ev->arg.s[1]);
        }
        break;
    case 71:
        f = (demo_make)GM_GetCharaID(73);
        if (f) {
            f(&m, 400, 400, 400, 10);
        }
        break;
    case 72:
        f = (demo_make)GM_GetCharaID(74);
        if (f) {
            ((demo_call)f)(&pos);
        }
        break;
    case 73:
        for (it2 = (demo_item *)work->list.next; (demo_node *)it2 != &work->list; it2 = (demo_item *)it2->node.next) {
            if (it2->event.kind == 73 && it2->actor) {
                actor_destroy_listed(it2->actor);
                it2->actor = 0;
            }
        }
        if (ev->arg.s[0] == 0) {
            f = (demo_make)GM_GetCharaID(75);
            if (f) {
                it->actor = f();
            }
        }
        break;
    case 74:
        f = (demo_make)GM_GetCharaID(76);
        if (f) {
            f(ev->arg.s[2], ev->arg.s[3], 0, ev->arg.i[0], ev->arg.i[2], ev->arg.i[3]);
        }
        break;
    }
    return 1;
}

// Every item of kind kind loses its actors.
void demo_kill_kind(demothrd_work *work, int kind)
{
    demo_item *it;

    for (it = (demo_item *)work->list.next; (demo_node *)it != &work->list; it = (demo_item *)it->node.next) {
        if (it->event.kind == kind && it->actor) {
            actor_destroy_listed(it->actor);
            if (it->actor2) {
                actor_destroy_listed(it->actor2);
            }
            it->actor = 0;
            it->actor2 = 0;
        }
    }
}

// Kind 14's item: its model's turn and the floor's height under it (50 above) for its actor.
int demo_item_frame(demothrd_work *work, demo_frame *f, demo_item *it)
{
    SVECTOR h, pos;
    demo_mstate *ms;
    int i;

    if (it->event.kind == 14) {
        ms = f->models;
        for (i = 0; i < f->n_models; i++, ms++) {
            if (ms->id == it->event.arg.i[0]) {
                break;
            }
        }
        if (i < f->n_models) {
            pos.vx = ms->pos[0];
            pos.vy = ms->pos[1];
            pos.vz = ms->pos[2];
            i = floor_find(work->null_ctrl.map->hzd, &pos, 1);
            floor_hit_heights((int *)&h);
            it->f48 = ms->rot[1];
            if (i & 1) {
                it->f4C = h.vx + 50;
            } else if (i & 2) {
                it->f4C = h.vz + 50;
            } else {
                it->f4C = ms->pos[1] + 50;
            }
        }
    }
    return 1;
}

// Kind 28's item freed once the frame has no kind 28 event.
int demo_drop_kind28(demothrd_work *work, demo_frame *f)
{
    demo_event *ev;
    demo_item *it;
    demo_node *n;
    int i;

    ev = f->events;
    for (i = 0; i < f->n_events; i++, ev++) {
        if (ev->kind == 28) {
            return 1;
        }
    }
    n = work->list.next;
    if (n != &work->list) {
        do {
            if (((demo_item *)n)->event.kind == 28) {
                break;
            }
            n = n->next;
        } while (n != &work->list);
    }
    it = (demo_item *)n;
    if ((demo_node *)it != &work->list) {
        actor_destroy_listed(it->actor);
        it->actor = 0;
        demo_list_remove(&work->list, &it->node);
        mem_free_area2((char *)it);
    }
    return 1;
}

// A frame's model state: shown or hidden (the tank's track parts too), placed and turned, its joints, the
// tank's tracks or the hind's rotors. 0 when the model is not the demo's.
int demo_model_frame(demothrd_work *work, demo_mstate *ms)
{
    demo_object *obj;
    demo_model *m;
    short *j;
    int i;

    ms->joints = (short *)((char *)ms + (int)ms->joints);
    obj = work->objects;
    m = work->header->models;
    for (i = 0; i < work->header->n_models; i++, m++, obj++) {
        if (m->f0 == ms->id) {
            break;
        }
    }
    if (i >= work->header->n_models) {
        return 0;
    }
    if (!ms->visible) {
        obj->obj.head.objs->flags |= 0x80;
        if (m->name == name_code("m1e1") || m->name == name_code("m1e1demo")) {
            ((demo_m1e1 *)obj->extra)->lpart[0].head.objs->flags |= 0x80;
            ((demo_m1e1 *)obj->extra)->lpart[1].head.objs->flags |= 0x80;
            ((demo_m1e1 *)obj->extra)->lpart[2].head.objs->flags |= 0x80;
            ((demo_m1e1 *)obj->extra)->rpart[0].head.objs->flags |= 0x80;
            ((demo_m1e1 *)obj->extra)->rpart[1].head.objs->flags |= 0x80;
            ((demo_m1e1 *)obj->extra)->rpart[2].head.objs->flags |= 0x80;
        }
        return 1;
    }
    obj->obj.head.objs->flags &= ~0x80;
    if (m->name == name_code("m1e1") || m->name == name_code("m1e1demo")) {
        ((demo_m1e1 *)obj->extra)->lpart[((demo_m1e1 *)obj->extra)->left].head.objs->flags &= ~0x80;
        ((demo_m1e1 *)obj->extra)->rpart[((demo_m1e1 *)obj->extra)->right].head.objs->flags &= ~0x80;
    }
    obj->ctrl.pos.vx = ms->pos[0];
    obj->ctrl.pos.vy = ms->pos[1];
    obj->ctrl.pos.vz = ms->pos[2];
    obj->ctrl.rot.vx = ms->rot[0];
    obj->ctrl.rot.vy = ms->rot[1];
    obj->ctrl.rot.vz = ms->rot[2];
    if (m->flags & 1) {
        GM_ActControl(&obj->ctrl);
        object_act(&obj->obj.head);
        return 1;
    }
    j = ms->joints;
    for (i = 0; i < ms->n_joints; i++, j += 3) {
        obj->obj.rots[i].vx = j[0];
        obj->obj.rots[i].vy = j[1];
        obj->obj.rots[i].vz = j[2];
    }
    if (m->name == name_code("m1e1") || m->name == name_code("m1e1demo")) {
        demo_m1e1_tracks(work, ms, m, obj);
    } else if (m->name == name_code("hind") || m->name == name_code("hinddemo")) {
        demo_hind_rotors(work, ms, m, obj);
    }
    object_act_motion(&obj->obj.head);
    GM_ActControl(&obj->ctrl);
    object_place(&obj->obj.head);
    light_get_matrix(&obj->ctrl.pos, obj->light);
    return 1;
}

// The tank's tracks: each side's part changes as the track moves along its length (by threshold), with dust.
void demo_m1e1_tracks(demothrd_work *work, demo_mstate *ms, demo_model *m, demo_object *obj)
{
    SVECTOR pos, d;
    SVECTOR pts[10];
    demo_m1e1 *tank;
    dg_model *model;
    int i, dist;

    tank = obj->extra;
    for (i = 0; i < 3; i++) {
        object_act_motion(&tank->lpart[i].head);
        object_act_motion(&tank->rpart[i].head);
    }
    geom_place(&obj->ctrl.pos, &obj->ctrl.rot);
    geom_turn(&obj->obj.rots[0]);
    m1e1_track_points(&((demo_m1e1 *)obj->extra)->lpart[0], &((demo_m1e1 *)obj->extra)->rpart[0], pts, 1);
    for (i = 0; i < 10; i++) {
        pts[i].vy += 300;
    }
    geom_transform(pts, pts, 10);
    memset(&pos, 0, sizeof(SVECTOR));
    model = tank->rpart[0].head.objs->parts[0].model;
    pos.vx = model->box[0] + (model->box[3] - model->box[0]) / 2;
    geom_transform(&pos, &pos, 1);
    d.vx = pos.vx - tank->left_pos.vx;
    d.vy = pos.vy - tank->left_pos.vy;
    d.vz = pos.vz - tank->left_pos.vz;
    dist = SquareRoot0(d.vx * d.vx + d.vy * d.vy + d.vz * d.vz);
    dist = dist * (0x400 - abs(ratan2(d.vx, d.vz) - (obj->ctrl.rot.vy + obj->obj.rots[0].vy))) / 1024;
    if (abs(dist) >= tank->threshold) {
        demo_track_dust(&pts[rand() % 5]);
        tank->lpart[tank->left].head.objs->flags |= 0x80;
        if (dist > 0) {
            tank->left++;
        } else {
            tank->left--;
        }
        if (tank->left < 0) {
            tank->left = 2;
        }
        if (tank->left >= 3) {
            tank->left = 0;
        }
        tank->lpart[tank->left].head.objs->flags &= ~0x80;
        tank->left_pos = pos;
    }
    memset(&pos, 0, sizeof(SVECTOR));
    model = tank->rpart[0].head.objs->parts[0].model;
    pos.vx = model->box[0] + (model->box[3] - model->box[0]) / 2;
    geom_place(&obj->ctrl.pos, &obj->ctrl.rot);
    geom_transform(&pos, &pos, 1);
    d.vx = pos.vx - tank->right_pos.vx;
    d.vy = pos.vy - tank->right_pos.vy;
    d.vz = pos.vz - tank->right_pos.vz;
    dist = SquareRoot0(d.vx * d.vx + d.vy * d.vy + d.vz * d.vz);
    dist = dist * (0x400 - abs(ratan2(d.vx, d.vz) - (obj->ctrl.rot.vy + obj->obj.rots[0].vy))) / 1024;
    if (abs(dist) >= tank->threshold) {
        demo_track_dust(&pts[rand() % 5 + 5]);
        tank->rpart[tank->right].head.objs->flags |= 0x80;
        if (dist > 0) {
            tank->right++;
        } else {
            tank->right--;
        }
        if (tank->right < 0) {
            tank->right = 2;
        }
        if (tank->right >= 3) {
            tank->right = 0;
        }
        tank->rpart[tank->right].head.objs->flags &= ~0x80;
        tank->right_pos = pos;
    }
    geom_place(&obj->ctrl.pos, &obj->ctrl.rot);
    geom_turn(&obj->obj.rots[0]);
    for (i = 0; i < 3; i++) {
        object_place(&tank->lpart[i].head);
        object_place(&tank->rpart[i].head);
    }
}

// The hind's two rotors turned by their speeds (event 38 sets them).
void demo_hind_rotors(demothrd_work *work, demo_mstate *ms, demo_model *m, demo_object *obj)
{
    demo_hind *h;

    h = obj->extra;
    h->angle[0] -= h->speed[0];
    if (h->angle[0] < 0) {
        h->angle[0] += 0x1000;
    }
    h->angle[1] -= h->speed[1];
    if (h->angle[1] < 0) {
        h->angle[1] += 0x1000;
    }
    obj->obj.rots[1].vy = h->angle[0];
    obj->obj.rots[2].vx = h->angle[1];
}

// demo_def_track_dust's anime at pos.
void demo_track_dust(SVECTOR *pos)
{
    anime_part part;
    anime_def *def;

    memset(&part, 0, sizeof(anime_part));
    part.pos = *pos;
    def = &demo_def_track_dust;
    def->parts = &part;
    anime_new(0, 0, def);
}

// demo_def_track_spray's anime: two parts spread from rot's turn and one still, 400 above pos.
void demo_track_spray(SVECTOR *pos, SVECTOR *rot)
{
    anime_def *def;
    SVECTOR r, step;
    anime_part parts[3];
    int i;

    r.vx = 0;
    r.vy = rot->vy - 0x200;
    r.vz = 0;
    for (i = 0; i < 2; i++) {
        parts[i].pos = *pos;
        parts[i].pos.vy += 400;
        step.vx = 0;
        step.vy = 30;
        step.vz = 200;
        r.vy += 0x155;
        geom_place(&zero_vector, &r);
        geom_transform(&step, &step, 1);
        parts[i].step = step;
        parts[i].script = 0;
        parts[i].frame = 0;
    }
    def = &demo_def_track_spray;
    def->parts = parts;
    parts[2].pos = *pos;
    parts[2].pos.vy += 400;
    parts[2].step = zero_vector;
    parts[2].script = 1;
    parts[2].frame = 0;
    anime_new(0, 0, def);
}

// demo_def_smoke's anime: eight parts out in a circle, 500 above pos.
void demo_smoke_ring(SVECTOR *pos)
{
    anime_def *def;
    SVECTOR rot, v, out;
    anime_part parts[8];
    int i;

    rot = zero_vector;
    rot.vy += rand_below(512);
    v = zero_vector;
    for (i = 0; i < 8; i++) {
        parts[i].pos = *pos;
        parts[i].pos.vy += 500;
        v.vz = 100;
        rot.vy += 0x200;
        geom_place(&zero_vector, &rot);
        geom_transform(&v, &out, 1);
        parts[i].step = out;
        parts[i].script = 0;
    }
    def = &demo_def_smoke;
    def->parts = parts;
    anime_new(0, 0, def);
}

// demo_def_smoke's anime: eight parts in a fan about dir, 1000 below pos.
void demo_smoke_fan(int dir, SVECTOR *pos)
{
    anime_def *def;
    SVECTOR rot, rot2, v, out;
    anime_part parts[8];
    int i;

    rot = zero_vector;
    rot2 = zero_vector;
    rot.vy = dir - 0x200;
    v = zero_vector;
    for (i = 0; i < 8; i++) {
        parts[i].pos = *pos;
        parts[i].pos.vy -= 1000;
        v.vz = rand_below(64) + 100;
        rot.vy += 0x80;
        rot2.vy = rot.vy + rand_around(64);
        geom_place(&zero_vector, &rot2);
        geom_transform(&v, &out, 1);
        parts[i].step = out;
        parts[i].script = 0;
    }
    def = &demo_def_smoke;
    def->parts = parts;
    anime_new(0, 0, def);
}

// demo_def_cannon_flash's anime: three parts 500, 2000 and 3000 ahead along rot from pos.
void demo_cannon_flash(SVECTOR *rot, SVECTOR *pos)
{
    anime_def *def;
    SVECTOR p[3], out[3];
    anime_part part;

    part.step = zero_vector;
    p[0] = zero_vector;
    p[0].vz = 500;
    p[1] = zero_vector;
    p[1].vz = 2000;
    p[2] = zero_vector;
    p[2].vz = 3000;
    geom_place(pos, rot);
    geom_transform(p, out, 3);
    part.pos = out[0];
    def = &demo_def_cannon_flash;
    def->parts = &part;
    part.script = 0;
    anime_new(0, 0, def);
    part.pos = out[1];
    part.script = 1;
    anime_new(0, 0, def);
    part.pos = out[2];
    part.script = 2;
    anime_new(0, 0, def);
}

// demo_def_smoke's anime: eight parts at pos, their steps random and turned by eighths about z, then dir.
void demo_smoke_wheel(int dir, SVECTOR *pos)
{
    anime_def *def;
    SVECTOR rot, v;
    anime_part parts[8];
    int i;

    rot.vx = 0;
    rot.vy = dir;
    rot.vz = 0;
    v = zero_vector;
    for (i = 0; i < 8; i++) {
        parts[i].pos = *pos;
        v.vx = rand_below(64);
        v.vz = rand_below(64);
        rot.vz += 0x200;
        geom_place(&zero_vector, &rot);
        geom_transform(&v, &parts[i].step, 1);
        parts[i].script = 0;
    }
    def = &demo_def_smoke;
    def->parts = parts;
    anime_new(0, 0, def);
}

// A box (min to max) turned by m as four walls (its sides, from its lowest x round) and two floors (bottom
// and top), with the bottom's normal. In the scratchpad.
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
void box_hzd(hzd_rec *walls, hzd_floor *floors, MATRIX *m, SVECTOR *min, SVECTOR *max)
{
    VECTOR n;
    SVECTOR *p, *q;
    short x0, y0, z0, x1, y1, z1;
    int i, k, len, y, Y;

    x0 = min->vx;
    y0 = min->vy;
    z0 = min->vz;
    z1 = max->vz;
    x1 = max->vx;
    y1 = max->vy;
    p = (SVECTOR *)0x1F800000;
    q = (SVECTOR *)0x1F800040;
    p[0].vx = x0;
    p[0].vy = y0;
    p[0].vz = z0;
    p[1].vx = x0;
    p[1].vy = y0;
    p[1].vz = z1;
    p[2].vx = x1;
    p[2].vy = y0;
    p[2].vz = z1;
    p[3].vx = x1;
    p[3].vy = y0;
    p[3].vz = z0;
    p[4].vx = x0;
    p[4].vy = y1;
    p[4].vz = z0;
    p[5].vx = x0;
    p[5].vy = y1;
    p[5].vz = z1;
    p[6].vx = x1;
    p[6].vy = y1;
    p[6].vz = z1;
    p[7].vx = x1;
    p[7].vy = y1;
    p[7].vz = z0;
    geom_set_matrix(m);
    geom_transform(p, p, 8);
    k = 0;
    q[0] = p[0];
    for (i = 0; i < 8; i++) {
        if (p[i].vx < q[0].vx || (p[i].vx == q[0].vx && p[i].vz < q[0].vz)) {
            k = i;
            q[0] = p[i];
        }
    }
    if (k >= 4) {
        k -= 4;
    }
    q[4] = q[0];
    q[0].vy = MIN(p[k].vy, p[k + 4].vy);
    q[4].vy = MAX(p[k].vy, p[k + 4].vy);
    if (++k >= 4) {
        k = 0;
    }
    if (p[k].vz >= p[k + 4].vz) {
        q[1] = p[k];
    } else {
        q[1] = p[k + 4];
    }
    q[5] = q[1];
    q[1].vy = MIN(p[k].vy, p[k + 4].vy);
    q[5].vy = MAX(p[k].vy, p[k + 4].vy);
    if (++k >= 4) {
        k = 0;
    }
    if (p[k].vx >= p[k + 4].vx) {
        q[2] = p[k];
    } else {
        q[2] = p[k + 4];
    }
    q[6] = q[2];
    q[2].vy = MIN(p[k].vy, p[k + 4].vy);
    q[6].vy = MAX(p[k].vy, p[k + 4].vy);
    if (++k >= 4) {
        k = 0;
    }
    if (p[k].vz <= p[k + 4].vz) {
        q[3] = p[k];
    } else {
        q[3] = p[k + 4];
    }
    q[7] = q[3];
    q[3].vy = MIN(p[k].vy, p[k + 4].vy);
    q[7].vy = MAX(p[k].vy, p[k + 4].vy);

    walls[0].x0 = q[0].vx;
    walls[0].z0 = q[0].vz;
    walls[0].y0 = q[0].vy;
    walls[0].h0 = q[4].vy - q[0].vy;
    walls[0].x1 = q[1].vx;
    walls[0].z1 = q[1].vz;
    walls[0].y1 = q[1].vy;
    walls[0].h1 = q[5].vy - q[1].vy;
    walls[1].x0 = q[1].vx;
    walls[1].z0 = q[1].vz;
    walls[1].y0 = q[1].vy;
    walls[1].h0 = q[5].vy - q[1].vy;
    walls[1].x1 = q[2].vx;
    walls[1].z1 = q[2].vz;
    walls[1].y1 = q[2].vy;
    walls[1].h1 = q[6].vy - q[2].vy;
    walls[2].x0 = q[3].vx;
    walls[2].z0 = q[3].vz;
    walls[2].y0 = q[3].vy;
    walls[2].h0 = q[7].vy - q[3].vy;
    walls[2].x1 = q[2].vx;
    walls[2].z1 = q[2].vz;
    walls[2].y1 = q[2].vy;
    walls[2].h1 = q[6].vy - q[2].vy;
    walls[3].x0 = q[0].vx;
    walls[3].z0 = q[0].vz;
    walls[3].y0 = q[0].vy;
    walls[3].h0 = q[4].vy - q[0].vy;
    walls[3].x1 = q[3].vx;
    walls[3].z1 = q[3].vz;
    walls[3].y1 = q[3].vy;
    walls[3].h1 = q[7].vy - q[3].vy;

    floors[0].v[0].x = q[0].vx;
    floors[0].v[0].z = q[0].vz;
    floors[0].v[0].y = q[0].vy;
    floors[0].v[1].x = q[3].vx;
    floors[0].v[1].z = q[3].vz;
    floors[0].v[1].y = q[3].vy;
    floors[0].v[2].x = q[2].vx;
    floors[0].v[2].z = q[2].vz;
    floors[0].v[2].y = q[2].vy;
    floors[0].v[3].x = q[1].vx;
    floors[0].v[3].z = q[1].vz;
    floors[0].v[3].y = q[1].vy;
    floors[0].v[3].n = 0;
    *(demo_corner *)&floors[0].box.x0 = *(demo_corner *)&floors[0].v[0];
    floors[0].box.h0 = 0;
    floors[0].box.x0 = MIN(floors[0].box.x0, floors[0].v[1].x);
    floors[0].box.x0 = MIN(floors[0].box.x0, floors[0].v[2].x);
    floors[0].box.x0 = MIN(floors[0].box.x0, floors[0].v[3].x);
    floors[0].box.z0 = MIN(floors[0].box.z0, floors[0].v[1].z);
    floors[0].box.z0 = MIN(floors[0].box.z0, floors[0].v[2].z);
    floors[0].box.z0 = MIN(floors[0].box.z0, floors[0].v[3].z);
    floors[0].box.y0 = MIN(floors[0].box.y0, floors[0].v[1].y);
    floors[0].box.y0 = MIN(floors[0].box.y0, floors[0].v[2].y);
    floors[0].box.y0 = MIN(floors[0].box.y0, floors[0].v[3].y);
    *(demo_corner *)&floors[0].box.x1 = *(demo_corner *)&floors[0].v[0];
    floors[0].box.h1 = 0;
    floors[0].box.x1 = MAX(floors[0].box.x1, floors[0].v[1].x);
    floors[0].box.x1 = MAX(floors[0].box.x1, floors[0].v[2].x);
    floors[0].box.x1 = MAX(floors[0].box.x1, floors[0].v[3].x);
    floors[0].box.z1 = MAX(floors[0].box.z1, floors[0].v[1].z);
    floors[0].box.z1 = MAX(floors[0].box.z1, floors[0].v[2].z);
    floors[0].box.z1 = MAX(floors[0].box.z1, floors[0].v[3].z);
    floors[0].box.y1 = MAX(floors[0].box.y1, floors[0].v[1].y);
    floors[0].box.y1 = MAX(floors[0].box.y1, floors[0].v[2].y);
    floors[0].box.y1 = MAX(floors[0].box.y1, floors[0].v[3].y);
    n.vx = ((floors[0].v[1].y - floors[0].v[0].y) * (floors[0].v[2].z - floors[0].v[1].z) -
            (floors[0].v[1].z - floors[0].v[0].z) * (floors[0].v[2].y - floors[0].v[1].y)) >> 16;
    n.vy = ((floors[0].v[1].z - floors[0].v[0].z) * (floors[0].v[2].x - floors[0].v[1].x) -
            (floors[0].v[1].x - floors[0].v[0].x) * (floors[0].v[2].z - floors[0].v[1].z)) >> 16;
    n.vz = ((floors[0].v[1].x - floors[0].v[0].x) * (floors[0].v[2].y - floors[0].v[1].y) -
            (floors[0].v[1].y - floors[0].v[0].y) * (floors[0].v[2].x - floors[0].v[1].x)) >> 16;
    len = SquareRoot0(n.vx * n.vx + n.vy * n.vy + n.vz * n.vz);
    if (len == 0) {
        len = 1;
    }
    floors[0].v[0].n = n.vx * 255 / len;
    floors[0].v[1].n = n.vz * 255 / len;
    floors[0].v[2].n = n.vy * 255 / len;
    if (floors[0].v[2].n == 0) {
        floors[0].v[2].n = 1;
    }

    floors[1].v[0].x = q[4].vx;
    floors[1].v[0].z = q[4].vz;
    floors[1].v[0].y = q[4].vy;
    floors[1].v[1].x = q[7].vx;
    floors[1].v[1].z = q[7].vz;
    floors[1].v[1].y = q[7].vy;
    floors[1].v[2].x = q[6].vx;
    floors[1].v[2].z = q[6].vz;
    floors[1].v[2].y = q[6].vy;
    floors[1].v[3].x = q[5].vx;
    floors[1].v[3].z = q[5].vz;
    floors[1].v[3].y = q[5].vy;
    floors[1].v[3].n = 0;
    floors[1].box.x0 = floors[0].box.x0;
    floors[1].box.z0 = floors[0].box.z0;
    floors[1].box.h0 = 0;
    y = (short)MIN(floors[1].v[0].y, floors[1].v[1].y);
    if (floors[1].v[2].y < y) {
        y = floors[1].v[2].y;
    }
    if (floors[1].v[3].y < y) {
        y = floors[1].v[3].y;
    }
    floors[1].box.y0 = y;
    floors[1].box.x1 = floors[0].box.x1;
    floors[1].box.z1 = floors[0].box.z1;
    floors[1].box.h1 = 0;
    Y = (short)MAX(floors[1].v[0].y, floors[1].v[1].y);
    if (floors[1].v[2].y > Y) {
        Y = floors[1].v[2].y;
    }
    if (floors[1].v[3].y > Y) {
        Y = floors[1].v[3].y;
    }
    floors[1].box.y1 = Y;
    floors[1].v[0].n = floors[0].v[0].n;
    floors[1].v[1].n = floors[0].v[1].n;
    floors[1].v[2].n = floors[0].v[2].n;
}

// m's translation as pos, and its z axis as a turn (x and y; z 0). The GTE's matrix kept.
void matrix_pos_rot(SVECTOR *pos, SVECTOR *rot, MATRIX *m)
{
    MATRIX save;
    SVECTOR from, to;

    ReadRotMatrix(&save);
    pos->vx = m->t[0];
    pos->vy = m->t[1];
    pos->vz = m->t[2];
    geom_set_matrix(m);
    from.vx = 0;
    from.vy = 0;
    from.vz = 0;
    to.vx = 0;
    to.vy = 0;
    to.vz = 100;
    geom_transform(&from, &from, 1);
    geom_transform(&to, &to, 1);
    to.vx -= from.vx;
    to.vy -= from.vy;
    to.vz -= from.vz;
    rot->vx = -ratan2(to.vy, SquareRoot0(to.vx * to.vx + to.vz * to.vz));
    rot->vy = ratan2(to.vx, to.vz);
    rot->vz = 0;
    geom_set_matrix(&save);
}

// The line from a towards b.
void line_through(demo_line *line, VECTOR *a, VECTOR *b)
{
    int x, y, z, dy, dz;

    x = a->vx;
    y = a->vy;
    z = a->vz;
    line->dx = b->vx - x;
    dy = b->vy;
    line->px = x;
    dz = b->vz;
    line->py = y;
    line->pz = z;
    line->dy = dy - y;
    line->dz = dz - z;
}

// The plane through three points (the normal unscaled).
void plane_through(demo_plane *plane, VECTOR *p0, VECTOR *p1, VECTOR *p2)
{
    int nx, ny, nz;
    int x, y, z;

    nx = (p1->vy - p0->vy) * (p2->vz - p1->vz) - (p1->vz - p0->vz) * (p2->vy - p1->vy);
    ny = (p1->vz - p0->vz) * (p2->vx - p1->vx) - (p1->vx - p0->vx) * (p2->vz - p1->vz);
    nz = (p1->vx - p0->vx) * (p2->vy - p1->vy) - (p1->vy - p0->vy) * (p2->vx - p1->vx);
    x = p0->vx;
    y = p0->vy;
    z = p0->vz;
    plane->nx = nx;
    plane->ny = ny;
    plane->nz = nz;
    plane->d = plane->nx * -x + plane->ny * -y + plane->nz * -z;
}

// Where the line meets the plane; 0x7FFFFFFF each way when it runs along it.
VECTOR line_cross_plane(demo_line *line, demo_plane *plane)
{
    VECTOR r;
    int d, t, x, y, z;

    d = plane->nx * line->dx + plane->ny * line->dy + plane->nz * line->dz;
    if (d == 0) {
        r.vx = 0x7FFFFFFF;
        r.vy = 0x7FFFFFFF;
        r.vz = 0x7FFFFFFF;
        return r;
    }
    t = ((-plane->nx * line->px - plane->ny * line->py - plane->nz * line->pz - plane->d) << 12) / d;
    x = line->px + (line->dx * t >> 12);
    y = line->py + (line->dy * t >> 12);
    z = line->pz + (line->dz * t >> 12);
    r.vx = x;
    r.vy = y;
    r.vz = z;
    return r;
}

// The items' list: a ring through the work's head.
void demo_list_init(demo_node *n)
{
    if (n) {
        n->prev = n;
        n->next = n;
    }
}

void demo_list_add(demo_node *list, demo_node *n)
{
    if (list && n) {
        n->prev = list->prev;
        n->next = list;
        if (list->prev == list) {
            list->next = n;
        } else {
            list->prev->next = n;
        }
        list->prev = n;
    }
}

void demo_list_remove(demo_node *list, demo_node *n)
{
    if (list && n) {
        if (n->prev == list) {
            list->next = n->next;
        } else {
            n->prev->next = n->next;
        }
        if (n->next == list) {
            list->prev = n->prev;
        } else {
            n->next->prev = n->prev;
        }
        demo_list_init(n);
    }
}

// As box_hzd, but the turned box made upright (its top and bottom corners' x and z averaged), the walls put
// in order (hzd_order_wall), and the floors' normal demo_box_up turned by m.
void box_hzd_upright(hzd_rec *walls, hzd_floor *floors, MATRIX *m, SVECTOR *min, SVECTOR *max)
{
    demo_box_work *w;
    SVECTOR *q;
    short x0, y0, z0, x1, y1, z1;
    short v;
    int i, h, lo, hi, x, z;

    w = (demo_box_work *)0x1F800000;
    geom_set_matrix(m);
    geom_rotate(&demo_box_up, &w->up, 1);
    x0 = min->vx;
    y0 = min->vy;
    z0 = min->vz;
    z1 = max->vz;
    x1 = max->vx;
    y1 = max->vy;
    w->corner[0].vx = x0;
    w->corner[0].vy = y0;
    w->corner[0].vz = z0;
    w->corner[1].vx = x0;
    w->corner[1].vy = y0;
    w->corner[1].vz = z1;
    w->corner[2].vx = x1;
    w->corner[2].vy = y0;
    w->corner[2].vz = z1;
    w->corner[3].vx = x1;
    w->corner[3].vy = y0;
    w->corner[3].vz = z0;
    w->corner[4].vx = x0;
    w->corner[4].vy = y1;
    w->corner[4].vz = z0;
    w->corner[5].vx = x0;
    w->corner[5].vy = y1;
    w->corner[5].vz = z1;
    w->corner[6].vx = x1;
    w->corner[6].vy = y1;
    w->corner[6].vz = z1;
    w->corner[7].vx = x1;
    w->corner[7].vy = y1;
    w->corner[7].vz = z0;
    geom_transform(w->corner, w->xf, 8);
    q = w->xf;
    for (i = 4; i > 0; i--, q++) {
        x = (q->vx + q[4].vx) / 2;
        z = (q->vz + q[4].vz) / 2;
        q->vx = q[4].vx = x;
        q->vz = q[4].vz = z;
    }

    h = w->xf[4].vy - w->xf[0].vy;
    w->wall.x0 = w->xf[0].vx;
    w->wall.z0 = w->xf[0].vz;
    w->wall.y0 = w->xf[0].vy;
    w->wall.h0 = h;
    w->wall.x1 = w->xf[1].vx;
    w->wall.z1 = w->xf[1].vz;
    w->wall.y1 = w->xf[1].vy;
    w->wall.h1 = h;
    hzd_order_wall(&w->wall, &walls[0]);
    w->wall.x0 = w->xf[1].vx;
    w->wall.z0 = w->xf[1].vz;
    w->wall.y0 = w->xf[1].vy;
    w->wall.h0 = h;
    w->wall.x1 = w->xf[2].vx;
    w->wall.z1 = w->xf[2].vz;
    w->wall.y1 = w->xf[2].vy;
    w->wall.h1 = h;
    hzd_order_wall(&w->wall, &walls[1]);
    w->wall.x0 = w->xf[3].vx;
    w->wall.z0 = w->xf[3].vz;
    w->wall.y0 = w->xf[3].vy;
    w->wall.h0 = h;
    w->wall.x1 = w->xf[2].vx;
    w->wall.z1 = w->xf[2].vz;
    w->wall.y1 = w->xf[2].vy;
    w->wall.h1 = h;
    hzd_order_wall(&w->wall, &walls[2]);
    w->wall.x0 = w->xf[0].vx;
    w->wall.z0 = w->xf[0].vz;
    w->wall.y0 = w->xf[0].vy;
    w->wall.h0 = h;
    w->wall.x1 = w->xf[3].vx;
    w->wall.z1 = w->xf[3].vz;
    w->wall.y1 = w->xf[3].vy;
    w->wall.h1 = h;
    hzd_order_wall(&w->wall, &walls[3]);

    floors[0].v[0].x = w->xf[0].vx;
    floors[0].v[0].z = w->xf[0].vz;
    floors[0].v[0].y = w->xf[0].vy;
    floors[0].v[1].x = w->xf[3].vx;
    floors[0].v[1].z = w->xf[3].vz;
    floors[0].v[1].y = w->xf[3].vy;
    floors[0].v[2].x = w->xf[2].vx;
    floors[0].v[2].z = w->xf[2].vz;
    floors[0].v[2].y = w->xf[2].vy;
    floors[0].v[3].x = w->xf[1].vx;
    floors[0].v[3].z = w->xf[1].vz;
    floors[0].v[3].y = w->xf[1].vy;
    floors[0].v[3].n = 0;
    floors[1].v[0].x = w->xf[4].vx;
    floors[1].v[0].z = w->xf[4].vz;
    floors[1].v[0].y = w->xf[4].vy;
    floors[1].v[1].x = w->xf[7].vx;
    floors[1].v[1].z = w->xf[7].vz;
    floors[1].v[1].y = w->xf[7].vy;
    floors[1].v[2].x = w->xf[6].vx;
    floors[1].v[2].z = w->xf[6].vz;
    floors[1].v[2].y = w->xf[6].vy;
    floors[1].v[3].x = w->xf[5].vx;
    floors[1].v[3].z = w->xf[5].vz;
    floors[1].v[3].y = w->xf[5].vy;
    floors[1].v[3].n = 0;
    floors[0].box.h0 = 0;
    floors[0].box.h1 = 0;
    floors[1].box.h0 = 0;
    floors[1].box.h1 = 0;

    v = w->xf[0].vx;
    lo = hi = v;
    v = w->xf[1].vx;
    if (v < lo) {
        lo = v;
    }
    if (v > hi) {
        hi = v;
    }
    v = w->xf[2].vx;
    if (v < lo) {
        lo = v;
    }
    if (v > hi) {
        hi = v;
    }
    v = w->xf[3].vx;
    if (v < lo) {
        lo = v;
    }
    if (v > hi) {
        hi = v;
    }
    floors[1].box.x0 = floors[0].box.x0 = lo;
    floors[1].box.x1 = floors[0].box.x1 = hi;
    v = w->xf[0].vy;
    lo = hi = v;
    v = w->xf[1].vy;
    if (v < lo) {
        lo = v;
    }
    if (v > hi) {
        hi = v;
    }
    v = w->xf[2].vy;
    if (v < lo) {
        lo = v;
    }
    if (v > hi) {
        hi = v;
    }
    v = w->xf[3].vy;
    if (v < lo) {
        lo = v;
    }
    if (v > hi) {
        hi = v;
    }
    floors[0].box.y0 = lo;
    floors[0].box.y1 = hi;
    v = w->xf[0].vz;
    lo = hi = v;
    v = w->xf[1].vz;
    if (v < lo) {
        lo = v;
    }
    if (v > hi) {
        hi = v;
    }
    v = w->xf[2].vz;
    if (v < lo) {
        lo = v;
    }
    if (v > hi) {
        hi = v;
    }
    v = w->xf[3].vz;
    if (v < lo) {
        lo = v;
    }
    if (v > hi) {
        hi = v;
    }
    floors[1].box.z0 = floors[0].box.z0 = lo;
    floors[1].box.z1 = floors[0].box.z1 = hi;
    v = w->xf[4].vy;
    lo = hi = v;
    v = w->xf[5].vy;
    if (v < lo) {
        lo = v;
    }
    if (v > hi) {
        hi = v;
    }
    v = w->xf[6].vy;
    if (v < lo) {
        lo = v;
    }
    if (v > hi) {
        hi = v;
    }
    v = w->xf[7].vy;
    if (v < lo) {
        lo = v;
    }
    if (v > hi) {
        hi = v;
    }
    floors[1].box.y0 = lo;
    floors[1].box.y1 = hi;

    if (w->up.vy == 0) {
        w->up.vy = 1;
    }
    floors[0].v[0].n = w->up.vx;
    floors[0].v[1].n = w->up.vz;
    floors[0].v[2].n = w->up.vy;
    floors[1].v[0].n = w->up.vx;
    floors[1].v[1].n = w->up.vz;
    floors[1].v[2].n = w->up.vy;
}

// pose.c's pose_rigid, the camera's position taken off the world matrix first.
void demo_pose_rigid(dg_obj *obj, int n)
{
    dg_part *part;

    DEMO_POSE->world.t[0] -= DEMO_POSE->eye.vx;
    DEMO_POSE->world.t[1] -= DEMO_POSE->eye.vy;
    DEMO_POSE->world.t[2] -= DEMO_POSE->eye.vz;
    gte_SetRotMatrix(&DEMO_POSE->view);
    gte_SetTransMatrix(&DEMO_POSE->view);
    ApplyRotMatrixLV((VECTOR *)DEMO_POSE->world.t, (VECTOR *)DEMO_POSE->parts[0].t);
    gte_ldclmv(&DEMO_POSE->world);
    gte_rtir();
    gte_stclmv(&DEMO_POSE->parts[0]);
    gte_ldclmv((char *)&DEMO_POSE->world + 2);
    gte_rtir();
    gte_stclmv((char *)&DEMO_POSE->parts[0] + 2);
    gte_ldclmv((char *)&DEMO_POSE->world + 4);
    gte_rtir();
    gte_stclmv((char *)&DEMO_POSE->parts[0] + 4);
    part = obj->parts;
    for (; n > 0; n--) {
        part->world = DEMO_POSE->world;
        part->screen = DEMO_POSE->parts[0];
        part++;
    }
}

// pose.c's pose_screen, the camera's position taken off each part's.
void demo_pose_screen(dg_obj *obj, int n)
{
    dg_part *part;
    MATRIX *m;
    int x, y, z;
    int i;

    gte_SetRotMatrix(&DEMO_POSE->view);
    gte_SetTransMatrix(&DEMO_POSE->view);
    m = DEMO_POSE->parts;
    x = DEMO_POSE->eye.vx;
    y = DEMO_POSE->eye.vy;
    z = DEMO_POSE->eye.vz;
    part = obj->parts;
    for (i = n; i > 0; i--) {
        m->t[0] -= x;
        m->t[1] -= y;
        m->t[2] -= z;
        ApplyRotMatrixLV((VECTOR *)m->t, (VECTOR *)part->screen.t);
        gte_ldclmv(m);
        gte_rtir();
        gte_stclmv(&part->screen);
        gte_ldclmv((char *)m + 2);
        gte_rtir();
        gte_stclmv((char *)&part->screen + 2);
        gte_ldclmv((char *)m + 4);
        gte_rtir();
        gte_stclmv((char *)&part->screen + 4);
        part++;
        m++;
    }
}

// pose.c's pose_slide.
void demo_pose_slide(dg_obj *obj, int n)
{
    SVECTOR *mov;
    dg_part *part;
    MATRIX *m;
    int i;

    mov = obj->movs;
    gte_SetRotMatrix(&DEMO_POSE->world);
    m = DEMO_POSE->parts;
    part = obj->parts;
    for (i = n; i > 0; i--) {
        gte_SetTransMatrix(&DEMO_POSE->parts[part->model->parent]);
        gte_ldv0(mov);
        gte_rt();
        gte_ReadRotMatrix(m);
        gte_stlvl(m->t);
        part->world = *m;
        mov++;
        part++;
        m++;
    }
}

// pose.c's pose_joints, the adjusted and plain cases in loops of their own.
void demo_pose_joints(dg_obj *obj, int n)
{
    MATRIX *root, *saved, *m, *parent;
    SVECTOR *rot, *adjust;
    dg_part *part;
    dg_model *model;
    int i;

    m = DEMO_POSE->parts;
    part = obj->parts;
    root = &DEMO_POSE->root;
    saved = &DEMO_POSE->saved;
    rot = obj->rots;
    adjust = obj->adjust;
    model = obj->parts[0].model;
    if (obj->root_rot) {
        RotMatrixZYX_gte(obj->root_rot, root);
    } else {
        RotMatrixZYX_gte(rot, root);
    }
    root->t[0] = model->pos[0];
    root->t[1] = model->pos[1];
    root->t[2] = model->pos[2];
    if (!adjust) {
        gte_SetRotMatrix(&DEMO_POSE->world);
        gte_ldclmv(root);
        gte_rtir();
        gte_stclmv(root);
        gte_ldclmv((char *)root + 2);
        gte_rtir();
        gte_stclmv((char *)root + 2);
        gte_ldclmv((char *)root + 4);
        gte_rtir();
        gte_stclmv((char *)root + 4);
        gte_SetTransMatrix(&DEMO_POSE->world);
        gte_ldlv0(root->t);
        gte_rt();
        gte_stlvl(root->t);
        for (i = n; i > 0; i--) {
            model = part->model;
            parent = &DEMO_POSE->parts[model->parent];
            RotMatrixZYX_gte(rot, m);
            m->t[0] = model->pos[0];
            m->t[1] = model->pos[1];
            m->t[2] = model->pos[2];
            if (i == n - 1) {
                gte_SetRotMatrix(root);
                gte_ldclmv(m);
                gte_rtir();
                gte_stclmv(m);
                gte_ldclmv((char *)m + 2);
                gte_rtir();
                gte_stclmv((char *)m + 2);
                gte_ldclmv((char *)m + 4);
                gte_rtir();
                gte_stclmv((char *)m + 4);
                gte_SetTransMatrix(root);
                gte_ldlv0(m->t);
                gte_rt();
                gte_stlvl(m->t);
            } else {
                gte_SetRotMatrix(parent);
                gte_ldclmv(m);
                gte_rtir();
                gte_stclmv(m);
                gte_ldclmv((char *)m + 2);
                gte_rtir();
                gte_stclmv((char *)m + 2);
                gte_ldclmv((char *)m + 4);
                gte_rtir();
                gte_stclmv((char *)m + 4);
                gte_SetTransMatrix(parent);
                gte_ldlv0(m->t);
                gte_rt();
                gte_stlvl(m->t);
            }
            part->world = *m;
            part++;
            m++;
            rot++;
        }
    } else {
        *saved = DEMO_POSE->world;
        DEMO_POSE->world = prim_identity;
        for (i = n; i > 0; i--) {
            model = part->model;
            parent = &DEMO_POSE->parts[model->parent];
            RotMatrixZYX_gte(rot, m);
            m->t[0] = model->pos[0];
            m->t[1] = model->pos[1];
            m->t[2] = model->pos[2];
            if (i == n - 1) {
                gte_SetRotMatrix(root);
                gte_ldclmv(m);
                gte_rtir();
                gte_stclmv(m);
                gte_ldclmv((char *)m + 2);
                gte_rtir();
                gte_stclmv((char *)m + 2);
                gte_ldclmv((char *)m + 4);
                gte_rtir();
                gte_stclmv((char *)m + 4);
                gte_SetTransMatrix(root);
                gte_ldlv0(m->t);
                gte_rt();
                gte_stlvl(m->t);
            } else {
                gte_SetRotMatrix(parent);
                gte_ldclmv(m);
                gte_rtir();
                gte_stclmv(m);
                gte_ldclmv((char *)m + 2);
                gte_rtir();
                gte_stclmv((char *)m + 2);
                gte_ldclmv((char *)m + 4);
                gte_rtir();
                gte_stclmv((char *)m + 4);
                gte_SetTransMatrix(parent);
                gte_ldlv0(m->t);
                gte_rt();
                gte_stlvl(m->t);
            }
            if (adjust->vz) {
                RotMatrixZ(adjust->vz, m);
            }
            if (adjust->vx) {
                RotMatrixX(adjust->vx, m);
            }
            if (adjust->vy) {
                RotMatrixY(adjust->vy, m);
            }
            part++;
            m++;
            rot++;
            adjust++;
        }
        DEMO_POSE->world = *saved;
        m = DEMO_POSE->parts;
        part = obj->parts;
        for (i = n; i > 0; i--) {
            gte_SetRotMatrix(&DEMO_POSE->world);
            gte_ldclmv(m);
            gte_rtir();
            gte_stclmv(m);
            gte_ldclmv((char *)m + 2);
            gte_rtir();
            gte_stclmv((char *)m + 2);
            gte_ldclmv((char *)m + 4);
            gte_rtir();
            gte_stclmv((char *)m + 4);
            gte_SetTransMatrix(&DEMO_POSE->world);
            gte_ldlv0(m->t);
            gte_rt();
            gte_stlvl(m->t);
            part->world = *m;
            part++;
            m++;
        }
    }
}

// pose.c's pose_obj.
void demo_pose_obj(dg_obj *obj)
{
    int n;

    n = obj->n_parts;
    if (obj->follow) {
        obj->world = *obj->follow;
    }
    DEMO_POSE->world = obj->world;
    if (obj->flags & 0x40) {
        demo_pose_rigid(obj, n);
    } else {
        if (obj->rots) {
            demo_pose_joints(obj, n);
        } else if (obj->movs) {
            demo_pose_slide(obj, n);
        }
        demo_pose_screen(obj, n);
    }
}

// pose.c's pose_render, the view's translation left out and the camera's position kept to take off.
void demo_render(dg_chanl *chanl, int buffer)
{
    dg_obj **q;
    int n;

    q = (dg_obj **)chanl->queue;
    DEMO_POSE->view = chanl->view;
    DEMO_POSE->view.t[0] = DEMO_POSE->view.t[1] = DEMO_POSE->view.t[2] = 0;
    DEMO_POSE->eye.vx = chanl->eye.t[0];
    DEMO_POSE->eye.vy = chanl->eye.t[1];
    DEMO_POSE->eye.vz = chanl->eye.t[2];
    display_squash(&DEMO_POSE->view);
    for (n = chanl->objs; n > 0; n--) {
        demo_pose_obj(*q++);
    }
}

// The s05a tank's tracks, the left on even frames and the right on odd ones: as demo_m1e1_tracks, with a
// spray when a side's direction changes and a sound by speed. The right side turns by rot without setting
// it (the even frames' value, if the stack keeps it), and steps its part by the left side's direction.
void m1e1_tracks(demo_m1_work *w)
{
    SVECTOR pos, d, rot;
    dg_model *model;
    int dist, vol, t;

    vol = 2;
    t = w->fD60 - w->fD8C;
    if (t > 0) {
        vol = (t - (w->fD68 - w->fD8C)) * 5 / t + 2;
    }
    if (!(gv_frame_count & 1)) {
        geom_place(&w->ctrl.pos, &w->ctrl.turn);
        rot = w->ctrl.turn;
        while (rot.vy < -0x800) {
            rot.vy += 0x1000;
        }
        while (rot.vy > 0x800) {
            rot.vy -= 0x1000;
        }
        memset(&pos, 0, sizeof(SVECTOR));
        model = w->lpart[0].head.objs->parts[0].model;
        pos.vx = model->box[0] + (model->box[3] - model->box[0]) / 2;
        geom_transform(&pos, &pos, 1);
        if (w->first == 1) {
            w->lpos = pos;
        }
        d.vx = pos.vx - w->lpos.vx;
        d.vy = pos.vy - w->lpos.vy;
        d.vz = pos.vz - w->lpos.vz;
        dist = SquareRoot0(d.vx * d.vx + d.vy * d.vy + d.vz * d.vz) * (0x400 - abs(ratan2(d.vx, d.vz) - rot.vy)) >> 10;
        if (abs(dist) >= w->threshold) {
            rot = w->ctrl.rot;
            rot.vy += 0x800;
            if (dist > 0) {
                if (w->ldir != 1 && w->ltimer == 0) {
                    w->ltimer = 6;
                    demo_track_spray(&w->dust[4]->pos, &rot);
                }
                w->ldir = 1;
            } else {
                if (w->ldir != -1 && w->ltimer == 0) {
                    w->ltimer = 6;
                    demo_track_spray(&w->dust[0]->pos, &w->ctrl.rot);
                }
                w->ldir = -1;
            }
            demo_track_dust(&w->dust[rand() % 5]->pos);
            w->lpart[w->lidx].head.objs->flags |= 0x80;
            w->lidx += w->ldir;
            if (w->lidx < 0) {
                w->lidx = 2;
            }
            if (w->lidx >= 3) {
                w->lidx = 0;
            }
            w->lpart[w->lidx].head.objs->flags &= ~0x80;
            w->lpos = pos;
            if (vol >= 3 && w->snd_wait <= 0) {
                if (!w->snd_alt) {
                    sound_play_at_vol(&w->ctrl.pos, 0xB6, w->vol);
                } else {
                    sound_play_at_vol(&w->ctrl.pos, 0xBE, w->vol);
                }
                w->snd_wait = vol;
                w->snd_alt = 30;
            }
        }
    } else {
        memset(&pos, 0, sizeof(SVECTOR));
        model = w->rpart[0].head.objs->parts[0].model;
        pos.vx = model->box[0] + (model->box[3] - model->box[0]) / 2;
        geom_place(&w->ctrl.pos, &w->ctrl.turn);
        geom_transform(&pos, &pos, 1);
        if (w->first == 1) {
            w->rpos = pos;
        }
        d.vx = pos.vx - w->rpos.vx;
        d.vy = pos.vy - w->rpos.vy;
        d.vz = pos.vz - w->rpos.vz;
        dist = SquareRoot0(d.vx * d.vx + d.vy * d.vy + d.vz * d.vz) * (0x400 - abs(ratan2(d.vx, d.vz) - rot.vy)) >> 10;
        if (abs(dist) >= w->threshold) {
            rot = w->ctrl.rot;
            rot.vy += 0x800;
            if (dist > 0) {
                if (w->rdir != 1 && w->rtimer == 0) {
                    w->rtimer = 6;
                    demo_track_spray(&w->dust[9]->pos, &rot);
                }
                w->rdir = 1;
            } else {
                if (w->rdir != -1 && w->rtimer == 0) {
                    w->rtimer = 6;
                    demo_track_spray(&w->dust[5]->pos, &w->ctrl.rot);
                }
                w->rdir = -1;
            }
            demo_track_dust(&w->dust[rand() % 5 + 5]->pos);
            w->rpart[w->ridx].head.objs->flags |= 0x80;
            w->ridx += w->ldir;
            if (w->ridx < 0) {
                w->ridx = 2;
            }
            if (w->ridx >= 3) {
                w->ridx = 0;
            }
            w->rpart[w->ridx].head.objs->flags &= ~0x80;
            w->rpos = pos;
            if (vol >= 3 && w->snd_wait <= 0) {
                if (!w->snd_alt) {
                    sound_play_at_vol(&w->ctrl.pos, 0xB6, w->vol);
                } else {
                    sound_play_at_vol(&w->ctrl.pos, 0xBE, w->vol);
                }
                w->snd_wait = vol;
                w->snd_alt = 30;
            }
        }
    }
}

// Ten points along the tracks' sides (five each), at the parts' edges or middles (n 1).
void m1e1_track_points(gm_object_full *left, gm_object_full *right, SVECTOR *out, int n)
{
    int x;

    x = left->head.objs->parts[0].model->box[0];
    if (n == 1) {
        x += (left->head.objs->parts[0].model->box[3] - left->head.objs->parts[0].model->box[0]) >> 1;
    }
    out[0].vx = x;
    out[0].vy = left->head.objs->parts[0].model->box[1];
    out[0].vz = left->head.objs->parts[0].model->box[5] * 2 / 3;
    out[1].vx = x;
    out[1].vy = left->head.objs->parts[0].model->box[1];
    out[1].vz = left->head.objs->parts[0].model->box[5] / 3;
    out[2].vx = x;
    out[2].vy = left->head.objs->parts[0].model->box[1];
    out[2].vz = 0;
    out[3].vx = x;
    out[3].vy = left->head.objs->parts[0].model->box[1];
    out[3].vz = left->head.objs->parts[0].model->box[2] / 3;
    out[4].vx = x;
    out[4].vy = left->head.objs->parts[0].model->box[1];
    out[4].vz = left->head.objs->parts[0].model->box[2] * 2 / 3;
    x = right->head.objs->parts[0].model->box[3];
    if (n == 1) {
        x += (right->head.objs->parts[0].model->box[0] - right->head.objs->parts[0].model->box[3]) >> 1;
    }
    out[5].vx = x;
    out[5].vy = right->head.objs->parts[0].model->box[1];
    out[5].vz = right->head.objs->parts[0].model->box[5] * 2 / 3;
    out[6].vx = x;
    out[6].vy = right->head.objs->parts[0].model->box[1];
    out[6].vz = right->head.objs->parts[0].model->box[5] / 3;
    out[7].vx = x;
    out[7].vy = right->head.objs->parts[0].model->box[1];
    out[7].vz = 0;
    out[8].vx = x;
    out[8].vy = right->head.objs->parts[0].model->box[1];
    out[8].vz = right->head.objs->parts[0].model->box[2] / 3;
    out[9].vx = x;
    out[9].vy = right->head.objs->parts[0].model->box[1];
    out[9].vz = right->head.objs->parts[0].model->box[2] * 2 / 3;
}
