// The SOCOM pistol (0x80067514-0x80068120): its model (with the suppressor once one is carried), the laser
// sight while it is aimed (10 textured strips out to what a line along the barrel meets, and a dot), and the shot.

#include "sdk.h"
#include "actor.h"
#include "control.h"
#include "object.h"
#include "dg.h"
#include "bound.h"
#include "chanl.h"
#include "geom.h"
#include "line.h"
#include "gamed.h"
#include "gcl.h"
#include "gvd.h"
#include "prim.h"
#include "sound.h"
#include "target.h"
#include "util.h"
#include "anime.h"
#include "bullet.h"

typedef struct {
    actor head;
    gm_object obj;
    control *ctrl;
    gm_object *parent;
    int part;                           // the parent's part that holds it
    int *flags;                         // the player's weapon flags: 1 aimed (the laser shown), 2 a shot
    short f54;                          // passed on to the bullet; the player passes 1
    short suppressed;
    dg_prim *laser;                     // 10 textured strips
    dg_texture *tex;                    // "lsight"
    SVECTOR verts[20];                  // the strips' ends, two a strip, along -y
    int range;                          // the laser's length; 0 when it meets nothing
    int step;                           // the texture's scroll a frame, 1 or 2
    int scroll;
    dg_prim *dot;                       // two tiles
    SVECTOR line[2];                    // the dot's points: the laser's start and its end
} socom_work;

// Declared without a size first, then sized by its values: so it goes to .data, not the small data.
extern SVECTOR socom_muzzle[];
SVECTOR socom_muzzle[] = {{20, -370, 60, 0}};
SVECTOR socom_dot_line[2] = {{0, -215, 32, 0}, {0, -10455, 32, 0}};
SVECTOR socom_range_line[2] = {{0, 600, 32, 0}, {0, -9640, 32, 0}};
RECT socom_dot_rect = {0, 0, 2, 2};

extern short gamed_weapon_changed;
extern short gamed_mag_rounds;
extern short gamed_mag_size;
extern SVECTOR noise_pos;


// prim_make, the primitive queued in its channel and shown in the current maps.
static __inline__ dg_prim *socom_get_prim(int flags, int n, int chanl, SVECTOR *v, void *extra)
{
    dg_prim *prim;

    prim = prim_make(flags, n, chanl, v, extra);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    return prim;
}

// A noise unless a louder or longer one is on.
static __inline__ void socom_noise(int level, int frames, SVECTOR *pos)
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

// The laser's 10 strips: semi-transparent, grey 16, the texture's page and palette.
void socom_init_laser(POLY_FT4 *p, dg_texture *tex)
{
    int i;

    for (i = 10; i > 0; i--) {
        setlen(p, 9);
        setcode(p, 0x2E);
        p->r0 = 16;
        p->g0 = 16;
        p->b0 = 16;
        p->tpage = tex->tpage;
        p->clut = tex->clut;
        p++;
    }
}

// The strips' texture: one row of it (moved down by scroll, within 64), 8 pixels across each, side by side.
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
void socom_scroll_laser(POLY_FT4 *p, dg_texture *tex, int scroll)
{
    int u;
    int v;
    int i;

    scroll &= 63;
    u = tex->u;
    v = tex->v;
    v += scroll;
    for (i = 10; i > 0; i--) {
        p->u0 = u;
        p->u2 = u;
        p->v0 = v;
        p->u1 = u + 7;
        p->v1 = v;
        p->v2 = v;
        p->u3 = u + 7;
        p->v3 = v;
        u += 8;
        p++;
    }
}

// The strips' ends all at (0, -215, 32), the laser's start.
void socom_init_verts(socom_work *work)
{
    SVECTOR *v;
    int i;

    v = work->verts;
    for (i = 20; i > 0; i--) {
        v->vx = 0;
        v->vy = -215;
        v->vz = 32;
        v++;
    }
}

// The laser's strips out to its range (10240 when it meets nothing), 1024 each, at most 10.
void socom_laser_length(socom_work *work)
{
    SVECTOR *v;
    int len;
    int n;
    int y;

    len = work->range;
    if (len == 0) {
        len = 10240;
    }
    n = (len + 1023) / 1024;
    if (n > 10) {
        n = 10;
    }
    work->laser->n = n;
    y = -215;
    v = work->verts;
    for (n--; n >= 0; n--) {
        v[0].vy = y;
        y -= 1024;
        v[1].vy = y;
        v += 2;
    }
    v[-1].vy = -215 - len;
}

// The dot's two tiles, 2 by 2, red (255, 63, 63).
void socom_init_dot(TILE *p)
{
    int i;

    for (i = 2; i > 0; i--) {
        setlen(p, 3);
        setcode(p, 0x60);
        p->r0 = 255;
        p->g0 = 63;
        p->b0 = 63;
        p->w = 2;
        p->h = 2;
        p++;
    }
}

// The first tile's colour (b, b / 4, b / 4); the second red.
void socom_dot_color(TILE *p, int b)
{
    p[0].r0 = b;
    p[0].g0 = b / 4;
    p[0].b0 = b / 4;
    p[1].r0 = 255;
    p[1].g0 = 63;
    p[1].b0 = 63;
}

// The dot: one tile at the laser's start while it meets nothing, else a second at its end.
void socom_place_dot(socom_work *work)
{
    int len;

    len = work->range;
    if (len == 0) {
        work->dot->n = 1;
    } else {
        work->dot->n = 2;
        work->line[1].vy = -215 - len;
    }
}

// How far the laser reaches: a line along the barrel from 600 behind to 9640 ahead, tested against the map and
// the targets; the distance to what it meets, less the 815 to the laser's start when more than that; 0 for
// nothing.
int socom_range(socom_work *work)
{
    SVECTOR line[2];
    map_record *map;
    int hit;
    int len;

    hit = 0;
    geom_set_matrix(&work->parent->objs->parts[work->part].world);
    geom_transform(socom_range_line, line, 2);
    map = work->ctrl->map;
    if (line_test(map->hzd, &line[0], &line[1], 15, 4)) {
        line_hit_point(&line[1]);
        hit = 1;
    }
    if (target_line_nearest(&line[0], &line[1], map->bits, &line[1], 1)) {
        hit = 1;
    }
    len = 0;
    if (hit) {
        vec_sub(&line[1], &line[0], &line[0]);
        len = vec_length(&line[0]);
        if (len > 815) {
            len -= 815;
        }
    }
    return len;
}

// Made again (gamed_weapon_changed) once a suppressor is picked up. The laser while aimed (flags 1). With flags 2,
// a click with no rounds, else a shot: the bullet from the muzzle, sound 1 and a noise of 200 (82 and 5 with the
// suppressor), the muzzle's flash (anime.c), a round from the magazine and one from the ammunition.
void socom_act(socom_work *work)
{
    MATRIX m;
    dg_obj *objs;
    int flags;
    int scroll;
    int b;
    int rounds;

    if (var_link[60] > 0) {
        gamed_weapon_changed = 1;
        return;
    }
    GM_CurrentMap = work->ctrl->map->bits;
    work->obj.objs->groups = dg_shown_groups;
    work->laser->groups = dg_shown_groups;
    flags = *work->flags;
    if (work->parent->objs->flags & 0x80) {
        work->laser->flags |= 0x100;
        work->dot->flags |= 0x100;
        work->obj.objs->flags |= 0x80;
    } else {
        if (flags & 1) {
            work->laser->flags &= ~0x100;
            work->dot->flags &= ~0x100;
        } else {
            work->laser->flags |= 0x100;
            work->dot->flags |= 0x100;
        }
        work->obj.objs->flags &= ~0x80;
    }
    if (flags & 1) {
        work->range = socom_range(work);
        if (!(gv_frame_count & 63)) {
            work->step = rand_below(2) + 1;
        }
        scroll = work->scroll + work->step;
        work->scroll = scroll;
        socom_scroll_laser((POLY_FT4 *)work->laser->packs[0], work->tex, scroll);
        socom_scroll_laser((POLY_FT4 *)work->laser->packs[1], work->tex, scroll);
        socom_laser_length(work);
        // The dot's first tile: brighter the more the hand's y axis points along the view.
        b = work->parent->objs->parts[work->part].screen.m[2][1] / 16;
        if (b < 0) {
            b = 0;
        }
        if (b > 255) {
            b = 255;
        }
        socom_dot_color((TILE *)work->dot->packs[0], b);
        socom_dot_color((TILE *)work->dot->packs[1], b);
        socom_place_dot(work);
    }
    rounds = gamed_mag_rounds;
    if (rounds == 0 && (flags & 2)) {
        sound_play_at(&work->ctrl->pos, 4);
        socom_noise(5, 2, &work->ctrl->pos);
    } else if (rounds > 0 && (flags & 2)) {
        objs = work->obj.objs;
        geom_set_matrix(&objs->world);
        geom_move(socom_muzzle);
        ReadRotMatrix(&m);
        bullet_new(&m, work->f54, 0, 1);
        if (!work->suppressed) {
            sound_play_at(&work->ctrl->pos, 1);
            socom_noise(200, 2, &work->ctrl->pos);
            anime_socom_flash(&objs->world, &m, 0);
        } else {
            sound_play_at(&work->ctrl->pos, 82);
            socom_noise(5, 2, &work->ctrl->pos);
            anime_socom_flash(&objs->world, &m, 1);
        }
        gamed_mag_rounds = --rounds;
        gamed_mag_size = 12;
        var_link[17]--;
    }
}

void socom_die(socom_work *work)
{
    dg_prim *prim;

    GM_FreeObject(&work->obj);
    prim = work->laser;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
    prim = work->dot;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
}

// The model: "socom" while var_link[60] (the suppressor's item count) is negative, else "socom2" with the
// suppressor, which then is fitted: its count goes to 0, and it is no longer the item in hand.
int socom_init(socom_work *work, gm_object *parent, int part)
{
    gm_object *obj;
    dg_prim *prim;
    dg_texture *tex;

    obj = &work->obj;
    if (var_link[60] < 0) {
        object_init(obj, name_code("socom"), 109, 0);
        work->suppressed = 0;
    } else {
        object_init(obj, name_code("socom2"), 109, 0);
        work->suppressed = 1;
        var_link[60] = 0;
        if (D_800B7534.item == 23) {
            D_800B7534.item = -1;
        }
    }
    if (!obj->objs) {
        return -1;
    }
    GM_ConfigObjectRoot(obj, parent, part);
    prim = socom_get_prim(21, 10, 0, work->verts, 0);
    work->laser = prim;
    if (!prim) {
        return -1;
    }
    tex = text_get(name_code("lsight"));
    work->tex = tex;
    if (!tex) {
        return -1;
    }
    socom_init_laser((POLY_FT4 *)prim->packs[0], tex);
    socom_init_laser((POLY_FT4 *)prim->packs[1], tex);
    socom_init_verts(work);
    prim->follow = &parent->objs->parts[part].world;
    prim = socom_get_prim(1033, 2, 0, work->line, &socom_dot_rect);
    work->dot = prim;
    work->line[0] = work->line[1] = socom_dot_line[0];
    if (!prim) {
        return -1;
    }
    socom_init_dot((TILE *)prim->packs[0]);
    socom_init_dot((TILE *)prim->packs[1]);
    prim->ot_offset = 500;
    prim->flags |= 0x100;
    prim->follow = &parent->objs->parts[part].world;
    return 0;
}

// Level 6. The weapons' table's first (snake_weapon_table). The magazine: 12, or 13 (one in the chamber) when the last
// had rounds left, and no more than the ammunition.
void *socom_new(control *ctrl, gm_object *parent, int part, int *flags, int f54)
{
    socom_work *work;
    int size;
    int rounds;

    work = actor_new(6, sizeof(socom_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)socom_act, (actor_routine)socom_die, "socom.c");
        if (socom_init(work, parent, part) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        work->step = 1;
        work->ctrl = ctrl;
        work->parent = parent;
        work->part = part;
        work->flags = flags;
        work->f54 = f54;
        work->scroll = 0;
        work->range = 1000;
    }
    size = gamed_mag_rounds ? 13 : 12;
    rounds = D_800B7534.ammo[0];
    if (size > 0 && size < rounds) {
        rounds = size;
    }
    gamed_mag_size = size;
    gamed_mag_rounds = rounds;
    return work;
}
