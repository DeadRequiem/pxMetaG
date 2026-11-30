// The Hind D (s11b, s11g, s11h): the helicopter's body, two missile pods on it and a missile, its targets, life bar
// and radar dot; kept inside the map's box by drawing it smaller where the view's line leaves the box.
#include "sdk.h"
#include "actor.h"
#include "pad.h"
#include "dg.h"
#include "prim.h"
#include "chanl.h"
#include "object.h"
#include "control.h"
#include "target.h"
#include "light.h"
#include "geom.h"
#include "camera.h"
#include "display.h"
#include "menuman.h"
#include "strctrl.h"
#include "amissile.h"
#include "gamed.h"
#include "gvd.h"
#include "gcl.h"
#include "util.h"
#include "smokeset.h"
#include "demoplay.h"
#include "hind.h"

#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))

typedef struct {
    char s[5];
} hind_text;

extern int GM_GameStatus;
extern int gamed_over_state;            // gamed.c's
extern SVECTOR gamed_player_pos;
extern SVECTOR zero_vector;
extern int radar_scale;
// In each stage's data:
extern char hind_file[];                // "hind.c"
extern unsigned char hind_model[];      // "hind"
extern unsigned char hind_pod_model[];  // "hindmsil"
extern hind_text hind_name;             // the bar's name, copied from hind_name_text
extern hind_text hind_name_text;        // "HIND"
extern unsigned char hind_bullet_off[];  // "bullet_off"
extern unsigned char hind_bullet_on[];  // "bullet_on"
extern unsigned char hind_destroy[];    // "destroy"
extern SVECTOR hind_size;               // 5000, 3000, 5000
extern SVECTOR hind_push;               // 100, 0, 0
extern TILE hind_dots[2];               // the radar dot, one per buffer

void hind_act(hind_work *work);
void hind_die(hind_work *work);

// The current option's numbers into out; opt is not read (parse_next goes on from GCL_GetOption).
void hind_parse_ints(unsigned char *opt, int *out)
{
    unsigned char *p;

    while ((p = parse_next())) {
        *out = parse_int(p);
        out++;
    }
}

// The planes are the box's sides. min and max: the map's box from its walls and floors; nothing found reads them.
void *hind_new(int name, int map)
{
    hind_work *work;
    gm_object_full *obj;
    unsigned char *p;
    SVECTOR v;
    VECTOR p0;
    VECTOR p1;
    VECTOR p2;
    hzd_rec *rec;
    hzd_floor *floor;
    int i;
    int r;
    int d;

    work = (hind_work *)actor_new(5, sizeof(hind_work));
    if (!work) {
        return 0;
    }
    actor_set_routines(&work->head, (actor_routine)hind_act, (actor_routine)hind_die, hind_file);
    if (InitControl(&work->ctrl, name, map) < 0) {
        GV_DestroyActor(&work->head);
        return 0;
    }
    work->name = name;
    work->body_light[0].t[0] = 16;
    work->body_light[0].t[1] = 16;
    work->body_light[0].t[2] = 16;
    if (GCL_GetOption('a')) {
        if ((p = parse_next())) {
            work->body_light[0].t[0] = parse_int(p);
        }
        if ((p = parse_next())) {
            work->body_light[0].t[1] = parse_int(p);
        }
        if ((p = parse_next())) {
            work->body_light[0].t[2] = parse_int(p);
        }
    }
    work->r[0] = 233;
    work->r[1] = 205;
    if (GCL_GetOption('r')) {
        if ((p = parse_next())) {
            work->r[0] = parse_int(p);
        }
        if ((p = parse_next())) {
            work->r[1] = parse_int(p);
        }
    }
    if (GCL_GetOption('e')) {
        if ((p = parse_next())) {
            work->e[0] = parse_int(p) * 1000000 / 108000 * 16;
        }
        if ((p = parse_next())) {
            work->e[1] = parse_int(p) * 16 / 30;
        }
        if ((p = parse_next())) {
            work->e[2] = parse_int(p) * 4096 / 360;
        }
    }
    work->d[5] = 1;
    if (GCL_GetOption('d')) {
        if ((p = parse_next())) {
            work->d[0] = work->d[1] = parse_int(p);
        }
        work->damage = 1024 / work->d[0] + 1;
        if ((p = parse_next())) {
            work->d[2] = parse_int(p) + 1;
        }
        if ((p = parse_next())) {
            work->d[3] = parse_int(p) * 1000000 / 108000 * 16;
        }
        if ((p = parse_next())) {
            work->d[4] = parse_int(p) * 16 / 30;
        }
        if ((p = parse_next())) {
            work->d[5] = parse_int(p);
        }
        if (work->d[5] <= 0) {
            work->d[5] = 1;
        }
    }
    if (GCL_GetOption('g')) {
        if ((p = parse_next())) {
            work->g[0] = parse_int(p) + 1;
        }
        if ((p = parse_next())) {
            work->g[1] = parse_int(p) * 4096 / 360;
        }
        if ((p = parse_next())) {
            work->g[2] = parse_int(p) * 4096 / 360;
        }
        if ((p = parse_next())) {
            work->g[3] = parse_int(p) * 4096 / 360;
        }
        if ((p = parse_next())) {
            work->g[4] = parse_int(p) * 4096 / 360;
        }
        if ((p = parse_next())) {
            work->g[5] = parse_int(p);
        }
        if ((p = parse_next())) {
            work->g[6] = parse_int(p);
        }
        if ((p = parse_next())) {
            work->g[7] = parse_int(p) * 1000;
        }
        if ((p = parse_next())) {
            work->g[8] = parse_int(p) * 1000000 / 108000;
        }
    }
    if (GCL_GetOption('m')) {
        if ((p = parse_next())) {
            work->m[0] = parse_int(p);
        }
        if ((p = parse_next())) {
            work->m[1] = parse_int(p);
        }
        if ((p = parse_next())) {
            work->m[2] = parse_int(p) + 1;
        }
        if ((p = parse_next())) {
            work->m[3] = parse_int(p) * 4096 / 360;
        }
        if ((p = parse_next())) {
            work->m[4] = parse_int(p) * 4096 / 360;
        }
        if ((p = parse_next())) {
            work->m[5] = parse_int(p);
        }
        if ((p = parse_next())) {
            work->m[6] = parse_int(p);
        }
        if ((p = parse_next())) {
            work->m[7] = parse_int(p) * 1000;
        }
        if ((p = parse_next())) {
            work->m[8] = parse_int(p) * 1000000 / 108000;
        }
        if ((p = parse_next())) {
            if (parse_int(p) == 1) {
                work->m_target = &gamed_player_pos;
            }
        }
    }
    if (GCL_GetOption('p')) {
        if ((p = parse_next())) {
            work->pos.vx = parse_int(p) * 1000;
        }
        if ((p = parse_next())) {
            work->pos.vy = parse_int(p) * 1000;
        }
        if ((p = parse_next())) {
            work->pos.vz = parse_int(p) * 1000;
        }
        work->pos2 = work->pos;
        work->pos3 = work->pos;
        if ((p = parse_next())) {
            work->ctrl.turn.vx = parse_int(p) * 4096 / 360;
        }
        if ((p = parse_next())) {
            work->ctrl.turn.vy = parse_int(p) * 4096 / 360;
        }
        if ((p = parse_next())) {
            work->ctrl.turn.vz = parse_int(p) * 4096 / 360;
        }
        if ((p = parse_next())) {
            v.vx = 0;
            v.vy = 0;
            v.vz = 0;
            geom_place(&v, &work->ctrl.turn);
            v.vz = parse_int(p) * 1000000 / 108000 * 16;
            geom_transform(&v, &v, 1);
            work->speed.vx = v.vx;
            work->speed.vy = v.vy;
            work->speed.vz = v.vz;
        }
        if ((p = parse_next())) {
            work->p_wait = parse_int(p);
        }
        if ((p = parse_next())) {
            work->p_far[0] = parse_int(p) * 1000;
        }
        if ((p = parse_next())) {
            work->p_far[1] = parse_int(p) * 1000;
        }
        if ((p = parse_next())) {
            work->p_far[2] = parse_int(p) * 1000;
        }
        if ((p = parse_next())) {
            work->p_rot.pad = parse_int(p);
        }
        if ((p = parse_next())) {
            work->p_rot.vx = parse_int(p) * 4096 / 360;
        }
        if ((p = parse_next())) {
            work->p_rot.vy = parse_int(p) * 4096 / 360;
        }
        if ((p = parse_next())) {
            work->p_rot.vz = parse_int(p) * 4096 / 360;
        }
    }
    if (GCL_GetOption('b')) {
        if ((p = parse_next())) {
            work->b = parse_int(p);
        }
    }
    if (GCL_GetOption('w')) {
        if ((p = parse_next())) {
            work->w = parse_int(p) * 1000;
        }
    }
    work->proc = -1;
    if (GCL_GetOption('z')) {
        if ((p = parse_next())) {
            work->proc = parse_int(p);
        }
    }
    work->ctrl.radius = -2;
    work->ctrl.interp = 0;
    GM_ConfigControlAttribute(&work->ctrl, 4);
    obj = &work->body;
    GM_InitObject(obj, name_code(hind_model), 301, 0);
    GM_ConfigObjectJoint(&obj->head);
    GM_ConfigObjectLight(&obj->head, work->body_light);
    GM_InitObject(&work->pods[0], name_code(hind_pod_model), 301, 0);
    GM_ConfigObjectLight(&work->pods[0].head, work->pod_light[0]);
    GM_ConfigObjectJoint(&work->pods[0].head);
    GM_InitObject(&work->pods[1], name_code(hind_pod_model), 301, 0);
    GM_ConfigObjectLight(&work->pods[1].head, work->pod_light[1]);
    GM_ConfigObjectJoint(&work->pods[1].head);
    work->f414 = 1;
    work->ctrl.rot.vx = work->ctrl.turn.vx;
    work->ctrl.rot.vy = work->ctrl.turn.vy;
    work->ctrl.rot.vz = work->ctrl.turn.vz;
    work->g_half = work->g[0] / 2;
    work->m_half = work->m[2] / 2;
    work->targets[0] = target_alloc();
    work->targets[1] = target_alloc();
    work->targets[2] = target_alloc();
    work->targets[0]->damaged &= ~4;
    work->targets[1]->damaged &= ~4;
    work->targets[2]->damaged &= ~4;
    v.vx = work->body.head.objs->parts[0].model->box[3] / 2;
    v.vy = -work->body.head.objs->parts[0].model->box[1] / 4;
    v.vz = work->body.head.objs->parts[0].model->box[5] / 2;
    if (work->b != 2) {
        switch (var_link[1]) {
        case 0:
            target_set(work->targets[0], 20, 2, &v);
            target_set(work->targets[1], 20, 2, &v);
            target_set(work->targets[2], 20, 2, &v);
            break;
        case 1:
            v.vx /= 2;
            v.vy /= 2;
            v.vz /= 2;
            target_set(work->targets[0], 20, 2, &v);
            target_set(work->targets[1], 20, 2, &v);
            target_set(work->targets[2], 20, 2, &v);
            break;
        case 2:
            v.vx /= 2;
            v.vy /= 2;
            v.vz /= 2;
            target_set(work->targets[0], 20, 2, &v);
            target_set(work->targets[1], 20, 2, &v);
            target_set(work->targets[2], 20, 2, &v);
            break;
        default:
            v.vx /= 2;
            v.vy /= 2;
            v.vz /= 2;
            target_set(work->targets[0], 20, 2, &v);
            target_set(work->targets[1], 20, 2, &zero_vector);
            target_set(work->targets[2], 20, 2, &zero_vector);
            work->targets[1]->class &= ~0x14;
            work->targets[1]->class |= 1;
            work->targets[2]->class &= ~0x14;
            work->targets[2]->class |= 1;
            break;
        }
    } else {
        target_set(work->targets[0], 0, 2, &v);
        target_set(work->targets[1], 0, 2, &v);
        target_set(work->targets[2], 0, 2, &v);
        work->targets[0]->damaged |= 4;
        work->targets[1]->damaged |= 4;
        work->targets[2]->damaged |= 4;
    }
    work->r_turn[0] = work->r[0] * 4096 / 1800;
    work->r_turn[1] = work->r[1] * 4096 / 1800;
    work->bar_shown = work->life = 1024;
    work->box = MAX(work->body.head.objs->model->box[3] - work->body.head.objs->model->box[0],
                    work->body.head.objs->model->box[4] - work->body.head.objs->model->box[1]);
    r = work->box;
    d = work->body.head.objs->model->box[5] - work->body.head.objs->model->box[2];
    if (r < d) {
        r = d;
    }
    work->box = 33200 - r / 3;
    p0.vx = -work->box;
    p0.vy = 0;
    p0.vz = 0;
    p1.vx = -work->box;
    p1.vy = 1;
    p1.vz = 0;
    p2.vx = -work->box;
    p2.vy = 0;
    p2.vz = 1;
    plane_through(&work->planes[0], &p0, &p1, &p2);
    p0.vx = work->box;
    p0.vy = 0;
    p0.vz = 0;
    p1.vx = work->box;
    p1.vy = 1;
    p1.vz = 0;
    p2.vx = work->box;
    p2.vy = 0;
    p2.vz = 1;
    plane_through(&work->planes[1], &p0, &p1, &p2);
    p0.vx = 0;
    p0.vy = 0;
    p0.vz = -work->box;
    p1.vx = 0;
    p1.vy = 1;
    p1.vz = -work->box;
    p2.vx = 1;
    p2.vy = 0;
    p2.vz = -work->box;
    plane_through(&work->planes[2], &p0, &p1, &p2);
    p0.vx = 0;
    p0.vy = 0;
    p0.vz = work->box;
    p1.vx = 0;
    p1.vy = 1;
    p1.vz = work->box;
    p2.vx = 1;
    p2.vy = 0;
    p2.vz = work->box;
    plane_through(&work->planes[3], &p0, &p1, &p2);
    work->min.vx = 26200;
    work->min.vy = 26200;
    work->min.vz = 26200;
    work->max.vx = -26200;
    work->max.vy = -26200;
    work->max.vz = -26200;
    rec = work->ctrl.map->hzd->area->walls;
    for (i = 0; i < work->ctrl.map->hzd->area->n_walls; i++, rec++) {
        work->min.vx = MIN(work->min.vx, rec->x0);
        work->min.vy = MIN(work->min.vy, rec->y0);
        work->min.vz = MIN(work->min.vz, rec->z0);
        work->min.vx = MIN(work->min.vx, rec->x1);
        work->min.vy = MIN(work->min.vy, rec->y1);
        work->min.vz = MIN(work->min.vz, rec->z1);
        work->max.vx = MAX(work->max.vx, rec->x0);
        work->max.vy = MAX(work->max.vy, rec->y0);
        work->max.vz = MAX(work->max.vz, rec->z0 + rec->h0); // the height added to z, not y
        work->max.vx = MAX(work->max.vx, rec->x1);
        work->max.vy = MAX(work->max.vy, rec->y1);
        work->max.vz = MAX(work->max.vz, rec->z1 + rec->h1);
    }
    floor = work->ctrl.map->hzd->area->floors;
    for (i = 0; i < work->ctrl.map->hzd->area->n_floors; i++, floor++) {
        work->min.vx = MIN(work->min.vx, floor->box.x0);
        work->min.vy = MIN(work->min.vy, floor->box.y0);
        work->min.vz = MIN(work->min.vz, floor->box.z0);
        work->min.vx = MIN(work->min.vx, floor->box.x1);
        work->min.vy = MIN(work->min.vy, floor->box.y1);
        work->min.vz = MIN(work->min.vz, floor->box.z1);
        work->max.vx = MAX(work->max.vx, floor->box.x0);
        work->max.vy = MAX(work->max.vy, floor->box.y0);
        work->max.vz = MAX(work->max.vz, floor->box.z0);
        work->max.vx = MAX(work->max.vx, floor->box.x1);
        work->max.vy = MAX(work->max.vy, floor->box.y1);
        work->max.vz = MAX(work->max.vz, floor->box.z1);
    }
    for (i = 0; i < 11; i++) {
        work->body.head.objs->parts[i].world = prim_identity;
    }
    p = GCL_GetOption('v');
    if (p) {
        hind_parse_ints(p, work->voices);
    }
    p = GCL_GetOption('c');
    if (p) {
        work->f8EC = parse_int(p);
    } else {
        work->f8EC = -1;
    }
    p = GCL_GetOption('s');
    if (p) {
        work->exec = parse_int(p);
    } else {
        work->exec = -1;
    }
    work->f8C0 = 0;
    work->f8C4 = 0;
    work->mode = 0;
    work->step = 0;
    work->sway_time = 0;
    work->step_time = 0;
    work->count = 0;
    work->wait = 0;
    work->f5F0 = 0;
    work->angle = 1536;
    work->way = 0;
    work->firing = 0;
    work->f5D8 = 0;
    work->clipped = 0;
    work->bar_state = 0;
    work->phase = 0;
    work->f644 = zero_vector;
    work->missile_time = 5400;
    work->hit_time = 0;
    work->pods_shown = 0;
    work->view = HIND_VIEW_PLAY;
    work->cinema = 0;
    work->f8CC[0] = 0;
    work->f8CC[1] = 0;
    work->f8CC[2] = 0;
    work->f900 = 0;
    if (work->b == 2) {
        work->guns_off = 1;
    } else {
        work->guns_off = 0;
    }
    work->f8D8 = 0;
    work->f8DC = 0;
    work->destroyed = 0;
    work->blur = 0;
    work->f93C = 0;
    work->f940 = -1;
    work->over = 0;
    work->frames = 0;
    work->f954 = rand_below(8) + 8;
    work->f958 = 0;
    work->sound_wait = 0;
    work->sound_se = 0;
    GM_InitObject(&work->missile, name_code(hind_pod_model), 605, 0);
    GM_ConfigObjectJoint(&work->missile.head);
    GM_ConfigObjectLight(&work->missile.head, work->missile_light);
    target_set(&work->target, 4, 2, &hind_size);
    switch (var_link[1]) {
    case 0:
        target_set_weapon(&work->target, 7, 2, 256, 0, &hind_push);
        break;
    case 1:
        target_set_weapon(&work->target, 7, 2, 512, 0, &hind_push);
        break;
    case 2:
        target_set_weapon(&work->target, 7, 2, 1024, 0, &hind_push);
        break;
    default:
        target_set_weapon(&work->target, 7, 2, 2048, 0, &hind_push);
        break;
    }
    VoxStream(work->voices[0], 0x40000000);
    for (i = 0; i < 32; i++) {
        work->f970[i] = zero_vector;
    }
    work->fA74 = 0;
    return work;
}

// Points the view from eye to at.
void hind_look(SVECTOR *eye, SVECTOR *at)
{
    display_look_at(&chanl_channels[1], eye, at, 320);
    camera_cam.shake = 0;
    camera_final.v.eye = *eye;
    camera_final.v.target = *at;
}

// Its dot on the radar: red, or magenta held at the radar's edge.
void hind_radar(hind_work *work)
{
    TILE *tile;
    unsigned long *ot;
    int x;
    int z;
    int edge;
    int px;
    int pz;

    if (GM_GameStatus & 0x400001) {
        return;
    }
    if (var_link[2] & 0x800) {
        return;
    }
    if (var_link[15] == 12) {
        return;
    }
    ot = chanl_channels[2].ot[gv_buffer];
    tile = &hind_dots[gv_buffer];
    SetTile(tile);
    px = gamed_player_pos.vx;
    pz = gamed_player_pos.vz;
    x = (work->pos.vx - px) * radar_scale / 4096;
    z = (work->pos.vz - pz) * radar_scale / 4096;
    edge = 0;
    if (x < -34) {
        z = -(z * 34) / x;
        x = -34;
        edge = 1;
    }
    if (x > 32) {
        z = z * 32 / x;
        x = 32;
        edge = 1;
    }
    if (z < -26) {
        x = -(x * 26) / z;
        z = -26;
        edge = 1;
    }
    if (z > 24) {
        x = x * 24 / z;
        z = 24;
        edge = 1;
    }
    tile->x0 = x + 270;
    tile->y0 = z + 42;
    tile->w = 2;
    tile->h = 2;
    if (!edge) {
        setRGB0(tile, 255, 0, 0);
    } else {
        setRGB0(tile, 255, 0, 255);
    }
    addPrim(ot, tile);
}

// The missile kept inside the box: moved to where the line from the player leaves it, scaled by the distances.
void hind_fit(hind_work *work)
{
    demo_line line;
    VECTOR v;
    VECTOR pos;
    demo_plane *plane;
    int d;
    int s;

    v.vx = gamed_player_pos.vx;
    v.vy = gamed_player_pos.vy;
    v.vz = gamed_player_pos.vz;
    pos = work->missile_pos;
    line_through(&line, &v, &pos);
    plane = 0;
    if (pos.vx < -work->box) {
        plane = &work->planes[0];
        pos = line_cross_plane(&line, plane);
    } else if (work->box < pos.vx) {
        plane = &work->planes[1];
        pos = line_cross_plane(&line, plane);
    }
    if (pos.vz < -work->box) {
        plane = &work->planes[2];
        pos = line_cross_plane(&line, plane);
    } else if (work->box < pos.vz) {
        plane = &work->planes[3];
        pos = line_cross_plane(&line, plane);
    }
    if (!plane) {
        v.vx = 4096;
        v.vy = 4096;
        v.vz = 4096;
        ScaleMatrix(&work->missile.head.objs->world, &v);
        work->missile_scale = 4096;
        work->missile_shown.vx = work->missile_pos.vx;
        work->missile_shown.vy = work->missile_pos.vy;
        work->missile_shown.vz = work->missile_pos.vz;
        return;
    }
    v.vx = (work->missile_pos.vx - camera_final.v.eye.vx) >> 2;
    v.vy = (work->missile_pos.vy - camera_final.v.eye.vy) >> 2;
    v.vz = (work->missile_pos.vz - camera_final.v.eye.vz) >> 2;
    d = SquareRoot0(v.vx * v.vx + v.vy * v.vy + v.vz * v.vz) << 2;
    pos = line_cross_plane(&line, plane);
    work->missile_shown.vx = pos.vx;
    work->missile_shown.vy = pos.vy;
    work->missile_shown.vz = pos.vz;
    v.vx = pos.vx - camera_final.v.eye.vx;
    v.vy = pos.vy - camera_final.v.eye.vy;
    v.vz = pos.vz - camera_final.v.eye.vz;
    s = SquareRoot0(v.vx * v.vx + v.vy * v.vy + v.vz * v.vz);
    if (d == 0) {
        d = s << 12;
    } else {
        d = (s << 12) / d;
    }
    v.vx = d;
    v.vy = d;
    v.vz = d;
    ScaleMatrix(&work->missile.head.objs->world, &v);
    work->missile_scale = d;
}

// The life bar; the part lost shrinks 8 a frame.
void hind_bar(hind_work *work)
{
    int life;
    int shown;
    int drawn;

    if (GM_GameStatus & 0x20000) {
        return;
    }
    life = work->life;
    if (life < 0) {
        life = 0;
    }
    shown = work->bar_shown;
    drawn = shown;
    if (shown < life) {
        drawn = life;
        shown = life;
    }
    menu_bar_below_at(16, 28, drawn, life, &work->bar);
    if (life < shown) {
        work->bar_shown -= 8;
        if (work->bar_shown < life) {
            work->bar_shown = life;
        }
    }
}

void hind_bar_init(hind_work *work)
{
    hind_name = hind_name_text;
    work->bar.name = hind_name.s;
    work->bar.left[0] = 16;
    work->bar.left[1] = 111;
    work->bar.left[2] = 159;
    work->bar.right[0] = 31;
    work->bar.right[1] = 223;
    work->bar.right[2] = 127;
}

int hind_message_which(unsigned short name, int n, unsigned short *codes)
{
    message *msg;
    int count;
    int found;
    int code;
    int i;

    count = message_receive(name, &msg);
    found = -1;
    for (; count > 0; count--, msg++) {
        code = msg->data[0];
        for (i = 0; i < n; i++) {
            if (code == codes[i]) {
                found = i;
            }
        }
    }
    return found;
}

// Runs the 's' procedure with arg.
void hind_exec(hind_work *work, int arg)
{
    script_args args;
    int argv;

    args.argc = 1;
    argv = arg;
    args.argv = &argv;
    GCL_ExecProc(work->exec, &args);
}

#define HIND_SHOW_MISSILE() \
    work->missile.head.objs->flags &= ~0x80; \
    geom_place(&work->missile_shown, &work->missile_rot); \
    object_act(&work->missile.head)

// Messages bullet_off, bullet_on and destroy; the body kept inside the box as hind_fit keeps the missile.
// Not built: kept as assembly until it matches (open-items.md).
void hind_act(hind_work *work)
{
    demo_line line;
    VECTOR eye;
    VECTOR pos;
    SVECTOR a;
    SVECTOR b;
    SVECTOR c[2];
    unsigned short codes[3];
    demo_plane *plane;
    gm_object_full *obj;
    int dist;
    int s;
    int t;
    int light;
    int d;

    if (work->frames < 4) {
        work->frames++;
    } else if (gamed_over_state && !work->over) {
        work->over = 1;
        GM_GameStatus &= ~0x40000000;
        GM_StreamPlayStop();
    }
    if (work->over == 1 && work->blur) {
        actor_destroy_listed(work->blur);
        work->blur = 0;
    }
    if (!work->over && strctrl_status() == 1) {
        GM_StreamPlayStop();
    }
    codes[0] = name_code(hind_bullet_off);
    codes[1] = name_code(hind_bullet_on);
    codes[2] = name_code(hind_destroy);
    switch (hind_message_which(work->name, 3, codes)) {
    case 0:
        work->guns_off = 1;
        break;
    case 1:
        work->guns_off = 0;
        break;
    case 2:
        work->destroyed = 1;
        return;
    }
    obj = &work->body;
    object_act_motion(&obj->head);
    GM_ActControl(&work->ctrl);
    object_place(&obj->head);
    DG_GetLightMatrix2(&work->ctrl.pos, work->body_light);
    work->pods[0].head.objs->follow = &work->body.head.objs->parts[7].world;
    object_act(&work->pods[0].head);
    work->pod_light[0][0] = work->body_light[0];
    work->pod_light[0][1] = work->body_light[1];
    work->pods[1].head.objs->follow = &work->body.head.objs->parts[8].world;
    object_act(&work->pods[1].head);
    work->pod_light[1][0] = work->body_light[0];
    work->pod_light[1][1] = work->body_light[1];
    switch (work->pods_shown) {
    case 0:
        work->pods[0].head.objs->flags |= 0x80;
        HIND_SHOW_MISSILE();
        work->missile.head.objs->light->t[0] = 128;
        work->missile.head.objs->light->t[1] = 128;
        work->missile.head.objs->light->t[2] = 128;
        work->missile.head.objs->flags |= 0x100;
        hind_fit(work);
        break;
    case 1:
        work->pods[0].head.objs->flags |= 0x80;
        work->missile.head.objs->flags |= 0x80;
        hind_fit(work);
        break;
    case 2:
        work->pods[0].head.objs->flags |= 0x80;
        work->pods[1].head.objs->flags |= 0x80;
        HIND_SHOW_MISSILE();
        work->missile.head.objs->light->t[0] = 128;
        work->missile.head.objs->light->t[1] = 128;
        work->missile.head.objs->light->t[2] = 128;
        work->missile.head.objs->flags |= 0x100;
        hind_fit(work);
        break;
    case 3:
        work->pods[0].head.objs->flags |= 0x80;
        work->pods[1].head.objs->flags |= 0x80;
    case 4:
        work->missile.head.objs->flags |= 0x80;
        break;
    }
    switch (work->view) {
    case HIND_VIEW_PLAY:
        GM_GameStatus &= ~0x40000000;
        break;
    case HIND_VIEW_MISSILE_1:
        GM_GameStatus |= 0x40000000;
        hind_fit(work);
        work->pods[0].head.objs->flags |= 0x80;
        HIND_SHOW_MISSILE();
        DG_GetLightMatrix2(&work->missile_shown, work->missile_light);
        a.vx = -14598;
        a.vy = 17975;
        a.vz = 300;
        b.vx = -6935;
        b.vy = 19318;
        b.vz = -1365;
        hind_look(&a, &b);
        break;
    case HIND_VIEW_MISSILE_2:
        GM_GameStatus |= 0x40000000;
        hind_fit(work);
        work->pods[0].head.objs->flags |= 0x80;
        work->pods[1].head.objs->flags |= 0x80;
        HIND_SHOW_MISSILE();
        DG_GetLightMatrix2(&work->missile_shown, work->missile_light);
        a.vx = -14598;
        a.vy = 17975;
        a.vz = 2311;
        b.vx = -6935;
        b.vy = 19318;
        b.vz = -1365;
        hind_look(&a, &b);
        break;
    }
    if (--work->g_half < 0) {
        work->g_half = 0;
    }
    if (--work->m_half < 0) {
        work->m_half = 0;
    }
    if (work->hit_time > 0 && --work->hit_time == 0) {
        work->targets[0]->damaged &= ~4;
        work->targets[1]->damaged &= ~4;
        work->targets[2]->damaged &= ~4;
        if (work->d[1] <= 0) {
            if (work->phase == 0) {
                work->phase = 1;
            }
            if (work->phase == 1) {
                work->phase = 2;
            }
            work->mode = 0;
            work->step = 0;
        }
    }
    switch (work->b) {
    case 2:
        hindfly_act(work);
        break;
    case 3:
        hindfight_act(work);
        break;
    }
    if (amissile_flying != 1) {
        work->eye = camera_final.v.eye;
    }
    eye.vx = work->eye.vx;
    eye.vy = work->eye.vy;
    eye.vz = work->eye.vz;
    pos = work->pos;
    line_through(&line, &eye, &pos);
    plane = 0;
    if (pos.vx < -work->box) {
        plane = &work->planes[0];
        pos = line_cross_plane(&line, plane);
    } else if (work->box < pos.vx) {
        plane = &work->planes[1];
        pos = line_cross_plane(&line, plane);
    }
    if (pos.vz < -work->box) {
        plane = &work->planes[2];
        pos = line_cross_plane(&line, plane);
    } else if (work->box < pos.vz) {
        plane = &work->planes[3];
        pos = line_cross_plane(&line, plane);
    }
    eye.vx = (work->pos.vx - work->eye.vx) / 8;
    eye.vy = (work->pos.vy - work->eye.vy) / 8;
    eye.vz = (work->pos.vz - work->eye.vz) / 8;
    dist = SquareRoot0(eye.vx * eye.vx + eye.vy * eye.vy + eye.vz * eye.vz) << 3;
    if (!plane) {
        work->clipped = 0;
        eye.vx = 4096;
        eye.vy = 4096;
        eye.vz = 4096;
        ScaleMatrix(&work->body.head.objs->world, &eye);
        work->scale = 4096;
        work->shown.vx = work->pos.vx;
        work->shown.vy = work->pos.vy;
        work->shown.vz = work->pos.vz;
    } else {
        work->clipped = 1;
        pos = line_cross_plane(&line, plane);
        work->shown.vx = pos.vx;
        work->shown.vy = pos.vy;
        work->shown.vz = pos.vz;
        eye.vx = pos.vx - work->eye.vx;
        eye.vy = pos.vy - work->eye.vy;
        eye.vz = pos.vz - work->eye.vz;
        s = SquareRoot0(eye.vx * eye.vx + eye.vy * eye.vy + eye.vz * eye.vz);
        // From here dist is the scale: the light and the hit test below use it.
        if (dist == 0) {
            dist = s << 12;
        } else {
            dist = (s << 12) / dist;
        }
        eye.vx = dist;
        eye.vy = dist;
        eye.vz = dist;
        ScaleMatrix(&work->body.head.objs->world, &eye);
        work->scale = dist;
    }
    work->ctrl.pos.vx = pos.vx;
    work->ctrl.pos.vy = pos.vy;
    work->ctrl.pos.vz = pos.vz;
    a = work->ctrl.pos;
    a.vy -= -work->body.head.objs->parts[0].model->box[1] / 12;
    c[0] = zero_vector;
    c[0].vy = -2000 * work->scale / 4096;
    c[0].vz = 4000 * work->scale / 4096;
    c[1] = zero_vector;
    c[1].vz = -8000 * work->scale / 4096;
    geom_place(&a, &work->ctrl.rot);
    geom_transform(c, c, 2);
    b.vx = b.vy = b.vz = 5000 * work->scale / 4096;
    work->targets[0]->size = b;
    work->targets[1]->size = b;
    work->targets[2]->size = b;
    GM_MoveTarget(work->targets[0], &a);
    GM_MoveTarget(work->targets[1], &c[0]);
    GM_MoveTarget(work->targets[2], &c[1]);
    if (!work->f500) {
        hindgun_aim(work);
    }
    d = MIN(dist, 60000);
    t = 0;
    if (work->ctrl.pos.vy < 0) {
        t = abs(work->ctrl.pos.vy / 128);
    }
    light = (128 - d * 128 / 180000 - t) / 2;
    if (light < 0) {
        light = 0;
    }
    work->body.head.objs->light->t[0] = light;
    work->body.head.objs->light->t[1] = light;
    work->body.head.objs->light->t[2] = light * 2;
    work->body.head.objs->flags |= 0x100;
    work->hit = 0;
    if (!work->phase && !work->hit_time) {
        if (work->targets[0]->damaged || work->targets[1]->damaged || work->targets[2]->damaged) {
            if ((work->targets[0]->f44 == 4 || work->targets[1]->f44 == 4 || work->targets[2]->f44 == 4) &&
                work->ctrl.pos.vy > 0) {
                work->targets[0]->damaged |= 4;
                work->targets[1]->damaged |= 4;
                work->targets[2]->damaged |= 4;
                work->targets[0]->f44 = 0;
                work->targets[1]->f44 = 0;
                work->targets[2]->f44 = 0;
                work->hit = 1;
                if (dist < 10000) {
                    work->hit = 2;
                }
                work->d[1]--;
                work->life -= work->damage;
                work->hit_time = work->d[2];
            } else {
                work->targets[0]->damaged &= ~4;
                work->targets[1]->damaged &= ~4;
                work->targets[2]->damaged &= ~4;
            }
        }
    }
    if (work->hit_time > 0) {
        if (!(gv_frame_count & 3)) {
            smokeset_pair(&work->ctrl.pos);
        }
        if (!(work->hit_time & 1)) {
            work->body.head.objs->light->t[0] = 190;
            work->body.head.objs->light->t[1] = 190;
            work->body.head.objs->light->t[2] = 190;
            work->body.head.objs->flags |= 0x100;
        }
    }
    work->f414 = 0;
    if (work->b == 2 && work->f5F0 > 0 && work->over != 1) {
        if (work->exec != -1) {
            if (work->f5F0 == 90) {
                hind_exec(work, 1);
            } else if (work->f5F0 == 1) {
                hind_exec(work, 0);
            }
        }
        pad_fixed.pad[0] = 0;
        pad_fixed.pad[1] = 0;
        GM_GameStatus |= 0x4A0040;
        GM_GameStatus |= 0x40000000;
        if (--work->f5F0 == 0) {
            GM_GameStatus &= ~0x4A0040;
            GM_GameStatus &= ~0x40000000;
            ((dg_kmd *)work->body.head.objs->model)->parts[2].vertices = work->fA70;
            if (work->held_weapon == 9 || work->held_weapon == 4) {
                D_800B7534.weapon = work->held_weapon;
            }
            if (work->held_item == 1 || work->held_item == 12 || work->held_item == 5 || work->held_item == 6) {
                var_link[15] = work->held_item;
            }
            work->held_item = work->held_weapon = -1;
        }
        memset(&a, 0, 8);
        memset(&b, 0, 8);
        a.vx = work->f5D8 * 4000;
        a.vy = -1000;
        a.vz = -1500;
        geom_place(&work->ctrl.pos, &work->ctrl.rot);
        geom_transform(&a, &a, 1);
        b.vx = (gamed_player_pos.vx + work->ctrl.pos.vx) / 2;
        b.vy = (gamed_player_pos.vy + work->ctrl.pos.vy) / 2 + 1000;
        b.vz = (gamed_player_pos.vz + work->ctrl.pos.vz) / 2;
        hind_look(&a, &b);
    }
    hind_radar(work);
    if (work->b != 2) {
        if (work->bar_state == 0) {
            work->bar_state = 1;
        }
        if (work->bar_state == 2) {
            hind_bar(work);
        }
        if (work->bar_state == 1) {
            work->bar_state = 2;
            hind_bar_init(work);
            hind_bar(work);
        }
    }
}

void hind_die(hind_work *work)
{
    GM_GameStatus &= ~0x40000000;
    GM_GameStatus &= ~0x4A0000;
    if (work->proc >= 0 && work->over != 1 && work->fA74 == 1) {
        GCL_ForceExecProc(work->proc, 0);
    }
    if (work->fade) {
        actor_destroy_listed(work->fade);
        work->fade = 0;
    }
    if (work->blur) {
        actor_destroy_listed(work->blur);
        work->blur = 0;
    }
    control_free(&work->ctrl);
    GM_FreeObject(&work->body.head);
    GM_FreeObject(&work->pods[0].head);
    GM_FreeObject(&work->pods[1].head);
    GM_FreeObject(&work->missile.head);
    GM_FreeTarget(work->targets[0]);
    GM_FreeTarget(work->targets[1]);
    GM_FreeTarget(work->targets[2]);
}
