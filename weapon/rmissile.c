// The Nikita's missile (0x8006DBC8-0x8006F5B0): steered with the pad, or seen through in first person with its
// sight, time bar and place; it blows up on what it meets, when its time runs out, or on Nik_Blast. While it flies
// the camera follows it; the camera's state is kept and given back at the end.

#include "sdk.h"
#include "actor.h"
#include "control.h"
#include "object.h"
#include "dg.h"
#include "chanl.h"
#include "camera.h"
#include "approach.h"
#include "geom.h"
#include "light.h"
#include "trapcmd.h"
#include "gamed.h"
#include "gcl.h"
#include "gvd.h"
#include "mem.h"
#include "menuman.h"
#include "message.h"
#include "pad.h"
#include "prim.h"
#include "radius.h"
#include "sound.h"
#include "target.h"
#include "util.h"
#include "rmissile.h"
#include "blast.h"
#include "sgtrect3.h"
#include "sight.h"
#include "ptsprite.h"

typedef struct {
    actor head;
    control ctrl;
    gm_object obj;
    MATRIX light[2];
    SVECTOR start;                      // the muzzle: the launch moves it there from the player
    SVECTOR prev;                       // its place last frame
    unsigned char launch;               // launch frames left (8)
    unsigned char turned;               // frames since a turn, from 30; slow while it runs
    unsigned char blown;
    unsigned char view;                 // 1 while seen through
    unsigned char view_frames;
    unsigned char hide;                 // frames before the model shows again after the view
    unsigned char shake;
    unsigned char lost;                 // 1 once no longer steered
    short frames;                       // flown; at 1000 it blows; after, to 30 for the end
    short speed;
    int trail;                          // < 0 none (-1 at first, -2 seen through), 0 slow, else fast
    target target;
    short enemy;                        // 'ENEMY''s blink
    short back;                         // frames for the camera's way back to the player
    SVECTOR eye;                        // the camera's way back
    POLY_F4 *bar[2];                    // the time bar, per buffer
    char cam[124];                      // camera_cam kept
    camera_subject_work subject;
    camera_entry entries[8];
    int len;
    SVECTOR rot;
    int traps;
    dg_prim *prim;                      // the trail
    dg_texture *tex;
    int f2E0;
    SVECTOR verts[8];                   // the trail's points; pad the size
    int hidden;                         // frames before the trail shows
} rmissile_work;

rmissile_state rmissile = {0, 0, 0, {0, 0, 0, 0}};
int Nik_Blast = 0;
short rmissile_sight_on = 0;            // watched by the sight and its box
SVECTOR rmissile_size = {100, 100, 100, 0};

extern int GM_GameStatus;
extern int camera_default_len;
extern SVECTOR camera_default_rot;
extern int camera_traps;
extern int rmissile_colors[2];          // the sight box's
extern SVECTOR gamed_player_pos;
extern SVECTOR noise_pos;
extern gm_object *player_object;
extern SVECTOR zero_vector;

void camera_clear_on(void);
void camera_set_shake(int shake, int frames);
void SetPolyF4(POLY_F4 *p);
void SetSemiTrans(void *p, int abe);

// A noise unless a louder or longer one is on.
static __inline__ void rmissile_noise(int level, int frames, SVECTOR *pos)
{
    if (level < gamed_noise_level) {
        return;
    }
    if (level == gamed_noise_level && frames < gamed_noise_frames) {
        return;
    }
    gamed_noise_level = level;
    gamed_noise_frames = frames;
    noise_pos = *pos;
}

// camera_cam (its first 124 bytes), camera_subject, camera_entries, the default turn and length and camera_traps,
// kept while the missile has the camera.
void rmissile_save_camera(rmissile_work *work)
{
    mem_copy((char *)&camera_cam, work->cam, 124);
    mem_copy((char *)&camera_subject, (char *)&work->subject, 48);
    mem_copy((char *)camera_entries, (char *)work->entries, 160);
    mem_copy((char *)&camera_default_rot, (char *)&work->rot, 8);
    work->len = camera_default_len;
    work->traps = camera_traps;
}

// The camera's state given back, with a shake (2, 30).
void rmissile_restore_camera(rmissile_work *work)
{
    mem_copy(work->cam, (char *)&camera_cam, 124);
    mem_copy((char *)&work->subject, (char *)&camera_subject, 48);
    mem_copy((char *)work->entries, (char *)camera_entries, 160);
    mem_copy((char *)&work->rot, (char *)&camera_default_rot, 8);
    camera_default_len = work->len;
    camera_traps = work->traps;
    camera_set_shake(2, 30);
    camera_clear_on();
}

// The camera back to the player: GM_GameStatus 0x40 cleared and the traps checked where the missile and the
// player are.
void rmissile_camera_back(rmissile_work *work)
{
    work->ctrl.skip |= 2;
    rmissile_restore_camera(work);
    GM_GameStatus &= ~0x40;
    trap_check_list_any(work->ctrl.map->hzd, &work->ctrl.event);
    if (gamed_player_control) {
        trap_check_flags(gamed_player_control->map->hzd, &gamed_player_control->event, 258);
    }
}

// The first-person view: sight.c's view 5545 and sgtrect3.c's box made once, sound 21.
void rmissile_sight(rmissile_work *work)
{
    rmissile_sight_on = 1;
    if (sight_view != 5545) {
        sight_new(5545, 5545, &rmissile_sight_on, 1, 0);
    }
    camera_cam.mode = 1;
    if (!work->view) {
        work->view = 1;
        rmissile_colors[0] = 0x5A875D;
        rmissile_colors[1] = 0xC1A80;
        sgtrect3_new(&rmissile_sight_on, 1, rmissile_colors, 0);
        sound_play_with(0, 63, 21);
    }
}

// 'ENEMY' blinking (16 frames each way) while sgtrect3_target is set, unless gamed_flags has 0x4000000.
void rmissile_enemy_text(rmissile_work *work)
{
    if (!sgtrect3_target) {
        work->enemy = 0;
        return;
    }
    if (++work->enemy > 16) {
        if (work->enemy == 32) {
            work->enemy = 0;
        }
        if (!(gamed_flags & 0x4000000)) {
            menu_text_color(158, 184, 138);
            menu_text_at(116, 98, 0);
            menu_printf("ENEMY\n");
            menu_text_reset();
        }
    }
}

// The time left as a bar on channel 2 (red under a quarter, with sound 116 each 15 frames), and the missile's
// place in numbers.
void rmissile_draw_bar(rmissile_work *work)
{
    control c;
    POLY_F4 *p;
    unsigned long *ot;
    int n;

    n = (1000 - work->frames) * 60 / 1000;
    ot = chanl_channels[2].ot[gv_buffer];
    p = work->bar[gv_buffer];
    if (n > 60) {
        n = 60;
    }
    p->x1 = p->x3 = n + 31;
    if (gamed_flags & 0x4000000) {
        return;
    }
    if (n < 15) {
        p->r0 = 212;
        p->g0 = 78;
        p->b0 = 78;
        if (work->frames % 15 == 0) {
            sound_play_with(0, 63, 116);
        }
    }
    addPrim(ot, p);
    c = work->ctrl;
    menu_text_at(8, 136, 0);
    menu_printf("%d", c.pos.vx);
    menu_text_at(8, 144, 0);
    menu_printf("%d", c.pos.vy);
    menu_text_at(8, 152, 0);
    menu_printf("%d", c.pos.vz);
    menu_text_reset();
}

// Held 0x10: seen through (the bar and 'ENEMY' after 16 frames), its model hidden. Let go: the model back 5 frames
// later.
void rmissile_view(rmissile_work *work, int held)
{
    if (work->blown || work->lost || work->launch) {
        return;
    }
    if (held & 0x10) {
        rmissile_sight(work);
        camera_subject.rot2.vx = 0;
        camera_subject.rot2.vy = work->ctrl.rot.vy;
        camera_subject.rot2.vz = 0;
        work->obj.objs->flags |= 0x80;
        work->trail = -2;
        if (work->view_frames < 16) {
            work->view_frames++;
            return;
        }
        rmissile_draw_bar(work);
        rmissile_enemy_text(work);
    } else {
        if (work->view) {
            work->hide = 5;
        }
        work->view_frames = 0;
        work->view = 0;
        camera_cam.mode = 0;
        rmissile_sight_on = 0;
        if (work->hide && --work->hide == 0) {
            work->obj.objs->flags &= ~0x80;
        }
    }
}

// Turned to the pad's direction; a turn slows it for 30 frames.
void rmissile_steer_dir(rmissile_work *work, int dir)
{
    if (!(gamed_flags & 0x20000000) && dir >= 0 && work->ctrl.turn.vy != dir) {
        work->turned = 30;
        work->ctrl.turn.vy = dir;
    }
}

// Seen through, left and right (0x8000, 0x2000) turn it by 64.
void rmissile_steer_buttons(rmissile_work *work, int held)
{
    if (gamed_flags & 0x20000000) {
        return;
    }
    if (held & 0x8000) {
        work->turned = 30;
        work->ctrl.turn.vy = (work->ctrl.turn.vy + 64) & 0xFFF;
    }
    if (held & 0x2000) {
        work->turned = 30;
        work->ctrl.turn.vy = (work->ctrl.turn.vy - 64) & 0xFFF;
    }
}

// Lost with gamed_flags 0x2100, rmissile.lose 1 or GM_GameStatus 0x800001: no longer steered, and the camera goes
// back to the player over 15 frames.
void rmissile_check_lost(rmissile_work *work)
{
    if (work->lost) {
        return;
    }
    if ((gamed_flags & 0x2100) || rmissile.lose == 1 || (GM_GameStatus & 0x800001)) {
        work->lost = 1;
        work->back = 15;
        work->eye = work->ctrl.pos;
        work->view = 0;
        camera_cam.mode = 0;
        rmissile_sight_on = 0;
        if (!work->blown) {
            work->obj.objs->flags &= ~0x80;
        }
        rmissile.lose = 0;
        rmissile_camera_back(work);
    }
}

// 50 while turning; when that runs out, sound 77 and 12 frames of shake; then 200.
void rmissile_speed(rmissile_work *work)
{
    if (work->turned) {
        if (--work->turned == 0) {
            sound_play_with(0, 63, 77);
            work->shake = 12;
        }
        work->speed = 50;
        if (!work->blown) {
            work->trail = 0;
        }
    } else {
        if (work->shake) {
            work->shake--;
            camera_subject.v.eye.vy += rand_around(512) * work->shake / 32;
        }
        work->speed = 200;
        if (!work->blown) {
            work->trail = 8;
        }
    }
}

// Whether a message 0x3223 came for the missile (5545).
int rmissile_message(void)
{
    message *m;
    int n;

    n = message_receive(5545, &m);
    if (n > 0) {
        for (n--; n >= 0; n--) {
            if (m->data[0] == 0x3223) {
                return 1;
            }
            m++;
        }
    }
    return 0;
}

// Blown by a wall or floor met, a rise of 200 in a frame, 1000 frames, a hit, Nik_Blast, the message, a wall
// within 250, or 30000 out; the blast too unless by the message.
void rmissile_check_blow(rmissile_work *work)
{
    MATRIX m;
    control *ctrl;
    int msg;
    int *blast;

    if (work->blown) {
        return;
    }
    ctrl = &work->ctrl;
    msg = rmissile_message();
    if (work->ctrl.touch > 0 || (work->ctrl.level_hit & 2) || work->ctrl.pos.vy - work->prev.vy >= 200 ||
        ++work->frames == 1000 || target_damage(&work->target) || Nik_Blast || msg ||
        radius_test(work->ctrl.map->hzd, &ctrl->pos, 250, 15, 8) || abs(work->ctrl.pos.vx) > 30000 ||
        abs(work->ctrl.pos.vy) > 30000 || abs(work->ctrl.pos.vz) > 30000) {
        if (camera_cam.mode && !work->lost) {
            camera_cam.mode = 0;
            rmissile_sight_on = 0;
        }
        work->view = 0;
        Nik_Blast = 0;
        work->blown = 1;
        if (msg) {
            work->frames = 28;
        } else {
            work->frames = 0;
        }
        work->ctrl.step = zero_vector;
        work->obj.objs->flags |= 0x80;
        work->obj.objs->groups = 0;
        work->trail = -2;
        if (!msg) {
            geom_place(&ctrl->pos, &work->ctrl.rot);
            ReadRotMatrix(&m);
            GM_CurrentMap = work->ctrl.map->bits;
            blast = blast_settings[4];
            if (GM_GameStatus & 0xD0000000) {
                blast += 15;
            }
            blast_new(&m, blast);
        }
    }
}

// The trail: 8 sprites behind it, smaller and darker each, from a random quarter of the texture.
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
void rmissile_trail(rmissile_work *work)
{
    SVECTOR v[8];
    POLY_FT4 *pk;
    int step, k, i, y0, y1, r, s, c;
    short u, w, tv, h;

    step = 64;
    if (work->trail > 0) {
        step = 80;
    }
    k = 120;
    i = 0;
    y1 = 250;
    pk = (POLY_FT4 *)work->prim->packs[gv_buffer];
    y0 = 150;
    for (; i < 8; i++) {
        if (work->trail && i == 0) {
            pk[i].tpage = (pk[i].tpage & 0xFF9F) | 0x20;
        } else {
            pk[i].tpage |= 0x60;
        }
        if (work->trail) {
            v[i].vy = y0;
        } else {
            v[i].vy = y1;
        }
        v[i].vz = 0;
        v[i].vx = 0;
        work->verts[i].pad = k;
        k = k * 15 / 16;
        r = rand_below(4) & 1;
        s = rand_below(4) / 2;
        u = work->tex->u;
        w = work->tex->w;
        pk[i].u0 = pk[i].u2 = u + (w + 1) * r / 2;
        pk[i].u1 = pk[i].u3 = u + ((w + 1) << r) / 2 - 1;
        tv = work->tex->v;
        h = work->tex->h;
        pk[i].v0 = pk[i].v1 = tv + (h + 1) * s / 2;
        pk[i].v2 = pk[i].v3 = tv + (h + 1) * (s + 1) / 2 - 1;
        c = 128 - i * 16;
        setRGB0(&pk[i], c, c, c);
        y1 += step;
        y0 += step;
    }
    geom_place(&work->ctrl.pos, &work->ctrl.rot);
    geom_transform(v, work->verts, 8);
}

// The launch (8 frames), then steered while the Nikita is in hand; put away, it blows at once. A noise of 5; the
// last 100 frames it wobbles.
void rmissile_act(rmissile_work *work)
{
    SVECTOR eye;                        // a copy never read: the original's code makes it
    SVECTOR pos;
    MATRIX m;
    pad_state *pad;

    pad = &pads[0];
    if (gamed_flags & 0x8000000) {
        pad = &pads[1];
    }
    if (work->hidden-- > 0) {
        work->prim->flags |= 0x100;
    } else if (work->trail < 0) {
        if (work->trail >= -2) {
            work->prim->flags |= 0x100;
        } else {
            work->prim->flags &= ~0x100;
            rmissile_trail(work);
        }
    } else {
        work->prim->flags &= ~0x100;
        rmissile_trail(work);
    }
    if (work->launch && !work->blown) {
        if (--work->launch) {
            if (work->frames) {
                pos = work->ctrl.pos;
                approach_half_v(&pos.vx, &work->start.vx, 3);
                vec_sub(&pos, &work->ctrl.pos, &work->ctrl.step);
            }
        } else {
            work->obj.objs->flags &= ~0x80;
            work->target.side = 0;
            vec_sub(&work->start, &work->ctrl.pos, &work->ctrl.step);
        }
    }
    if (D_800B7534.weapon != 3) {
        if (!work->blown) {
            GM_CurrentMap = work->ctrl.map->bits;
            geom_place(&work->ctrl.pos, &work->ctrl.rot);
            ReadRotMatrix(&m);
            blast_new(&m, blast_settings[4]);
        }
        Nik_Blast = 0;
        if (camera_cam.mode && player_object) {
            player_object->objs->flags |= 0x80;
        }
        work->trail = -1;
        GV_DestroyActor(&work->head);
        return;
    }
    rmissile_check_lost(work);
    rmissile_check_blow(work);
    if (!work->lost) {
        camera_subject.v.eye = work->ctrl.pos;
    } else {
        eye = work->eye;
        approach_frames_v(&work->eye.vx, &gamed_player_pos.vx, work->back, 3);
        camera_subject.v.eye = work->eye;
        if (work->back > 0) {
            work->back--;
        }
    }
    rmissile.guided = !work->lost;
    if (work->blown) {
        if (++work->frames == 30) {
            GV_DestroyActor(&work->head);
        }
        return;
    }
    rmissile_noise(5, 2, &work->ctrl.pos);
    work->prev = work->ctrl.pos;
    GM_ActControl(&work->ctrl);
    pos = work->ctrl.pos;
    rmissile.pos = pos;
    object_act(&work->obj);
    DG_GetLightMatrix2(&pos, work->light);
    if (!work->lost && !work->launch) {
        if (player_object) {
            player_object->objs->flags &= ~0x80;
        }
        if (!work->view) {
            rmissile_steer_dir(work, pad->dir);
        } else {
            rmissile_steer_buttons(work, pad->status);
        }
    }
    rmissile_speed(work);
    if (1000 - work->frames < 100) {
        work->ctrl.rot.vy += rand_around(32) * (work->frames - 900) / 32;
        work->trail = rand_below(2);
    }
    if (work->lost == 1) {
        work->ctrl.rot.vy += rand_around(128);
    }
    vec_from_dir(work->ctrl.rot.vy, work->speed, &work->ctrl.step);
    rmissile_view(work, pad->status);
    GM_MoveTarget(&work->target, &pos);
}

// The camera given back unless it was lost already.
void rmissile_die(rmissile_work *work)
{
    dg_prim *prim;

    control_free(&work->ctrl);
    GM_FreeObject(&work->obj);
    if (work->bar[0]) {
        mem_void_area2((char *)work->bar[0]);
    }
    rmissile.guided = 0;
    prim = work->prim;
    rmissile.on = 0;
    rmissile_sight_on = 0;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
    if (!work->lost) {
        rmissile_camera_back(work);
    }
}

// Its target: class 4, the side given; a weapon.
int rmissile_init_target(rmissile_work *work, int side)
{
    target *t;

    t = &work->target;
    target_set(t, 4, side, &rmissile_size);
    target_set_weapon(t, 0, -1, 1, 0, &zero_vector);
    GM_MoveTarget(t, &work->ctrl.pos);
    return 0;
}

// The time bar's polygon for each buffer, half-transparent.
int rmissile_init_bar(rmissile_work *work)
{
    POLY_F4 *p;

    p = mem_alloc_area2(48);
    work->bar[0] = p;
    if (!p) {
        return -1;
    }
    work->bar[1] = p + 1;
    *(long *)&p[0].r0 = 0x8AB89E;
    *(long *)&p[1].r0 = 0x8AB89E;
    SetPolyF4(&p[0]);
    SetPolyF4(&p[1]);
    SetSemiTrans(&p[0], 1);
    SetSemiTrans(&p[1], 1);
    p[0].x0 = p[0].x2 = p[1].x0 = p[1].x2 = 31;
    p[0].y0 = p[0].y1 = p[1].y0 = p[1].y1 = 39;
    p[0].y2 = p[0].y3 = p[1].y2 = p[1].y3 = 49;
    return 0;
}

// n sprites of the texture's top-left quarter: the first blended by mode 1, the rest by mode 3.
void rmissile_init_trail_polys(POLY_FT4 *p, dg_texture *tex, int n)
{
    short u, w, v, h;

    setlen(p, 9);
    setcode(p, 0x2E);
    u = tex->u;
    w = tex->w;
    p->u0 = p->u2 = u;
    p->u1 = p->u3 = u + (w + 1) / 2 - 1;
    v = tex->v;
    h = tex->h;
    p->v0 = p->v1 = v;
    p->v2 = p->v3 = v + (h + 1) / 2 - 1;
    p->tpage = tex->tpage;
    p->clut = tex->clut;
    p->r0 = 0;
    p->g0 = 0;
    p->b0 = 0;
    p->tpage = (p->tpage & 0xFF9F) | 0x20;
    p++;
    n--;
    while (n--) {
        setlen(p, 9);
        setcode(p, 0x2E);
        u = tex->u;
        w = tex->w;
        p->u0 = p->u2 = u;
        p->u1 = p->u3 = u + (w + 1) / 2 - 1;
        v = tex->v;
        h = tex->h;
        p->v0 = p->v1 = v;
        p->v2 = p->v3 = v + (h + 1) / 2 - 1;
        p->tpage = tex->tpage;
        p->clut = tex->clut;
        p->tpage |= 0x60;
        p->r0 = 0;
        p->g0 = 0;
        p->b0 = 0;
        p++;
    }
}

// The trail: 'socom_f''s texture on the 8 points, drawn 100 nearer.
void rmissile_init_trail(rmissile_work *work)
{
    dg_texture *tex;
    dg_prim *prim;
    SVECTOR *v;
    int i;

    tex = text_get(name_code("socom_f"));
    work->tex = tex;
    prim = ptsprite_new(8, work->verts);
    work->prim = prim;
    rmissile_init_trail_polys((POLY_FT4 *)prim->packs[0], tex, 8);
    rmissile_init_trail_polys((POLY_FT4 *)prim->packs[1], tex, 8);
    prim->world = prim_identity;
    prim->ot_offset = 100;
    v = work->verts;
    for (i = 8; i > 0; i--) {
        v->pad = 0;
        v++;
    }
}

// Name code 0x50AE; set at the matrix but started at the player (the launch moves it out); model 0x9A90; the trail
// hidden 10 frames.
int rmissile_init(rmissile_work *work, MATRIX *m, int side)
{
    control *ctrl;
    gm_object *obj;

    rmissile.guided = 1;
    rmissile.on = 1;
    rmissile_save_camera(work);
    ctrl = &work->ctrl;
    if (InitControl(ctrl, 20654, 0) < 0) {
        return -1;
    }
    GM_ConfigControlMatrix(ctrl, m);
    work->start = ctrl->pos;
    work->launch = 8;
    ctrl->pos = gamed_player_pos;
    work->prev = gamed_player_pos;
    GM_ConfigControlHazard(ctrl, 400, 200, 200);
    ctrl->wall_mask = 8;
    GM_ConfigControlTrapCheck(ctrl);
    obj = &work->obj;
    ctrl->rot.vz = ctrl->turn.vz = 0;
    ctrl->skip |= 4;
    object_init(obj, 0x9A90, 877, 0);
    if (!work->obj.objs) {
        return -1;
    }
    GM_ConfigObjectLight(obj, work->light);
    if (rmissile_init_target(work, side) < 0) {
        return -1;
    }
    if (rmissile_init_bar(work) < 0) {
        return -1;
    }
    work->obj.objs->flags |= 0x80;
    work->trail = -1;
    work->hidden = 10;
    rmissile_init_trail(work);
    return 0;
}

// Level 6. Made by rcm_act, with the side for its target.
void *rmissile_new(MATRIX *m, int side)
{
    rmissile_work *work;

    work = actor_new(6, sizeof(rmissile_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)rmissile_act, (actor_routine)rmissile_die, "rmissile.c");
        if (rmissile_init(work, m, side) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        work->frames = 0;
        work->speed = 0;
        work->turned = 30;
        work->trail = 0;
        work->blown = 0;
        work->view = 0;
        work->lost = 0;
        work->view_frames = 0;
        work->hide = 0;
        work->shake = 0;
        work->enemy = 0;
        Nik_Blast = 0;
        rmissile_sight_on = 0;
    }
    return work;
}
