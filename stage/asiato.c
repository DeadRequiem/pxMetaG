// Footprints: while the player walks on ground of the named area "asiato", each step leaves a print under that
// foot, fading over 391 frames; the last 48 places make a trail, which the queries here search.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "prim.h"
#include "chanl.h"
#include "geom.h"
#include "control.h"
#include "line.h"
#include "object.h"
#include "gamed.h"
#include "util.h"

typedef struct {
    actor head;
    dg_prim *prim;
    dg_texture *tex;
    SVECTOR verts[4];
    int time;                           // its age in frames; it ends at 391
    int slot;                           // its place in asiato_marks
    int unknown_50;
} asiato_print;

// The layer, following the player.
typedef struct {
    actor head;
    int age;                            // a new print's starting time: 0, or higher just after area 0xCA85
    int after;                          // frames left after leaving area 0xCA85
} asiato_work;

// The prints' places, newest at next - 1; each pad 1 while its print lasts.
typedef struct {
    SVECTOR at[48];
    short next;
    short count;                        // prints shown
} asiato_list;

extern int GM_CurrentMap;
extern int player_action_frame;
extern SVECTOR gamed_player_pos;
extern gm_object *player_object;
// In each stage's data:
extern int asiato_found;                // the place asiato_nearest found, or -1
extern asiato_list asiato_marks;        // emptied by asiato_init
extern char asiato_file[];              // "asiato.c"

void asiato_shade(dg_prim *prim, dg_texture *tex, int r, int g, int b)
{
    POLY_FT4 *pack;

    pack = (POLY_FT4 *)prim->packs[0];
    pack->r0 = r;
    pack->g0 = g;
    pack->b0 = b;
    pack = (POLY_FT4 *)prim->packs[1];
    pack->r0 = r;
    pack->g0 = g;
    pack->b0 = b;
}

void asiato_vector(SVECTOR *v, short x, short y, short z)
{
    v->vx = x;
    v->vy = y;
    v->vz = z;
}

void asiato_print_act(asiato_print *work)
{
    int shade;

    if (++work->time >= 391) {
        GV_DestroyActor(&work->head);
    }
    shade = 48 - work->time * 48 / 690;
    asiato_shade(work->prim, work->tex, shade, shade, shade);
}

// abr 0 to 3 the blending; 4 or more none.
// Not built: kept as assembly until it matches (open-items.md).
void asiato_quad(POLY_FT4 *p, dg_texture *tex, int abr, int r, int g, int b)
{
    int u;
    int v;
    int w;
    int h;

    setlen(p, 9);
    setcode(p, 0x2C);
    p->r0 = r;
    p->g0 = g;
    p->b0 = b;
    if (abr < 4) {
        setSemiTrans(p, 1);
        u = tex->u;
        w = tex->w;
        v = tex->v;
        h = tex->h;
        p->u0 = u;
        p->v0 = v;
        p->u1 = u + w;
        p->v1 = v;
        p->u2 = u;
        p->v2 = v + h;
        p->u3 = u + w;
        p->v3 = v + h;
        p->tpage = tex->tpage;
        p->clut = tex->clut;
        p->tpage = (p->tpage & ~0x60) | abr << 5;
    } else {
        u = tex->u;
        w = tex->w;
        v = tex->v;
        h = tex->h;
        p->u0 = u;
        p->v0 = v;
        p->u1 = u + w;
        p->v1 = v;
        p->u2 = u;
        p->v2 = v + h;
        p->u3 = u + w;
        p->v3 = v + h;
        p->tpage = tex->tpage;
        p->clut = tex->clut;
    }
}

// foot 1 or 2: which way the print is turned; floor its height.
int asiato_print_init(asiato_print *work, MATRIX *m, int foot, int floor)
{
    SVECTOR rot;
    SVECTOR pos;
    dg_prim *prim;
    dg_texture *tex;

    asiato_vector(&rot, 0, control_list[0]->rot.vy, 0);
    if (foot == 1) {
        asiato_vector(&work->verts[1], -70, 0, -140);
        asiato_vector(&work->verts[0], 70, 0, -140);
        asiato_vector(&work->verts[3], -70, 0, 140);
        asiato_vector(&work->verts[2], 70, 0, 140);
    } else {
        asiato_vector(&work->verts[0], -70, 0, -140);
        asiato_vector(&work->verts[1], 70, 0, -140);
        asiato_vector(&work->verts[2], -70, 0, 140);
        asiato_vector(&work->verts[3], 70, 0, 140);
    }
    prim = prim_make(0x12, 1, 0, work->verts, 0);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    work->prim = prim;
    if (!prim) {
        return -1;
    }
    pos.vx = m->t[0];
    pos.vy = m->t[1];
    pos.vz = m->t[2];
    pos.vy = floor;
    tex = text_get(0xDC55);             // "asiato"
    work->tex = tex;
    if (!tex) {
        return -1;
    }
    asiato_quad((POLY_FT4 *)prim->packs[0], tex, 2, 48, 48, 48);
    asiato_quad((POLY_FT4 *)prim->packs[1], tex, 2, 48, 48, 48);
    geom_place(&pos, &rot);
    geom_read_matrix_2(&work->prim->world);
    return 0;
}

void asiato_print_die(asiato_print *work)
{
    dg_prim *prim;

    prim = work->prim;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
    asiato_marks.at[work->slot].pad = 0;
    asiato_marks.count--;
}

void *asiato_print_new(MATRIX *m, int foot, int floor, int slot, int time)
{
    asiato_print *work;

    work = actor_new(4, sizeof(asiato_print));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)asiato_print_act, (actor_routine)asiato_print_die,
                           asiato_file);
        work->slot = slot;
        if (asiato_print_init(work, m, foot, floor) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        work->time = time;
    }
    return work;
}

void asiato_place(int i, SVECTOR *out)
{
    *out = asiato_marks.at[i];
}

// The place after last on the trail, if it is within 5,000 of pos, in sight of it and its print still shown; or -1.
int asiato_follow(hzd_handler *hzd, int last, SVECTOR *pos)
{
    SVECTOR *mark;
    int i;

    i = last + 1;
    if (i >= 48) {
        i = 0;
    }
    mark = &asiato_marks.at[i];
    if (vec_distance(pos, mark) < 5000 && line_test(hzd, pos, mark, 15, 2) == 0 && asiato_marks.at[i].pad == 1) {
        return i;
    }
    return -1;
}

void asiato_clear(void)
{
    int i;

    for (i = 47; i >= 0; i--) {
        asiato_marks.at[i].pad = 0;
    }
}

int asiato_last(void)
{
    return asiato_found;
}

// The nearest place with its print shown, nearer than dist across the ground, within angle of dir and in sight;
// asiato_found is set to it, or to -1 when none is; that is returned too.
int asiato_nearest(hzd_handler *hzd, SVECTOR *pos, int dir, int angle, int dist)
{
    SVECTOR d;
    SVECTOR *mark;
    int best_d;
    int best;
    int len;
    int i;

    best_d = 100000000;
    best = 0;
    for (i = 0; i < 48; i++) {
        if (asiato_marks.at[i].pad == 1) {
            mark = &asiato_marks.at[i];
            vec_sub(mark, pos, &d);
            d.vy = 0;
            len = vec_length(&d);
            if (len < best_d && len < dist && angle_dist(dir, vec_dir(&d)) < angle &&
                line_test(hzd, pos, mark, 15, 2) == 0) {
                best_d = len;
                best = i;
            }
        }
    }
    if (best_d == 100000000) {
        asiato_found = -1;
        return -1;
    }
    asiato_found = best;
    return best;
}

// Whether pos is inside one of the map's named areas with this code.
// Not built: kept as assembly until it matches (open-items.md).
int asiato_in_area(hzd_handler *hzd, SVECTOR *pos, int code)
{
    hzd_area *area;
    hzd_named *p;
    int i;

    area = hzd->area;
    p = area->named;
    for (i = 0; i < area->n_named; p++, i++) {
        if (p->code == code && p->box.x0 <= pos->vx && p->box.x1 >= pos->vx &&
            p->box.z0 <= pos->vz && p->box.z1 >= pos->vz && p->box.y0 <= pos->vy && p->box.y1 >= pos->vy) {
            return 1;
        }
    }
    return 0;
}

// The same for the areas "asiato" and 0x7833 (word not found).
// Not built: kept as assembly until it matches (open-items.md).
int asiato_in_print_area(hzd_handler *hzd, SVECTOR *pos)
{
    hzd_area *area;
    hzd_named *p;
    int i;

    area = hzd->area;
    p = area->named;
    for (i = 0; i < area->n_named; p++, i++) {
        if ((p->code == 0xDC55 || p->code == 0x7833) && p->box.x0 <= pos->vx && p->box.x1 >= pos->vx &&
            p->box.z0 <= pos->vz && p->box.z1 >= pos->vz && p->box.y0 <= pos->vy && p->box.y1 >= pos->vy) {
            return 1;
        }
    }
    return 0;
}

// Whether pos is in such an area while any print is shown.
int asiato_trail_at(hzd_handler *hzd, SVECTOR *pos)
{
    if (asiato_marks.count <= 0) {
        return 0;
    }
    return asiato_in_print_area(hzd, pos);
}

// Whether the ground at pos takes prints: none inside area 0xCA85 (word not found), and for 60 frames after it, prints
// starting older; otherwise in "asiato".
int asiato_ground(asiato_work *work, hzd_handler *hzd, SVECTOR *pos)
{
    work->age = 0;
    if (asiato_in_area(hzd, pos, 0xCA85)) {
        work->after = 60;
        return 0;
    }
    if (work->after > 0) {
        work->age = 360 - work->after * 2;
        work->after--;
        return 1;
    }
    return asiato_in_area(hzd, pos, 0xDC55);
}

int asiato_step_ok(void)
{
    return (gamed_flags & 0x10050) == 0x10;
}

// The foot that steps on this frame of the player's action (1 at frame 2, 2 at 10), or 0.
int asiato_foot(asiato_work *work)
{
    hzd_handler *hzd;

    hzd = control_list[0]->map->hzd;
    if (!asiato_step_ok() || !asiato_ground(work, hzd, &gamed_player_pos)) {
        return 0;
    }
    if (player_action_frame == 2) {
        return 1;
    }
    return player_action_frame == 10 ? 2 : 0;
}

void asiato_add(void)
{
    asiato_marks.at[asiato_marks.next] = gamed_player_pos;
    asiato_marks.at[asiato_marks.next].pad = 1;
    asiato_marks.count++;
    if (++asiato_marks.next >= 48) {
        asiato_marks.next = 0;
    }
}

void asiato_act(asiato_work *work)
{
    MATRIX *m;
    int foot;

    foot = asiato_foot(work);
    if (foot && asiato_marks.count < 48) {
        if (foot == 1) {
            m = &player_object->objs->parts[12].world;
        } else {
            m = &player_object->objs->parts[15].world;
        }
        asiato_add();
        GM_CurrentMap = control_list[0]->map->bits;
        asiato_print_new(m, foot, control_list[0]->floor, asiato_marks.next - 1, work->age);
    }
}

void asiato_die(asiato_work *work)
{
}

void asiato_init(asiato_work *work)
{
    int i;

    for (i = 0; i < 48; i++) {
        asiato_vector(&asiato_marks.at[i], 0, 0, 0);
        asiato_marks.at[i].pad = 0;
    }
    asiato_marks.next = 0;
    asiato_marks.count = 0;
    work->after = 0;
}

void *asiato_new(void)
{
    asiato_work *work;

    work = actor_new(4, sizeof(asiato_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)asiato_act, (actor_routine)asiato_die, asiato_file);
        asiato_init(work);
    }
    return work;
}

// The same; nothing refers to it.
void *asiato_new_2(void)
{
    asiato_work *work;

    work = actor_new(4, sizeof(asiato_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)asiato_act, (actor_routine)asiato_die, asiato_file);
        asiato_init(work);
    }
    return work;
}
