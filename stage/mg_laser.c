// REX's laser (s17a and s17ar): from a part's mouth to the map or 30000 out, hitting the first target on the way, its
// trail a mesh of the last 8 frames' beams; messages to 0x3B49: "stop" ends the firing, "kill" the actor.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "prim.h"
#include "chanl.h"
#include "control.h"
#include "map.h"
#include "object.h"
#include "target.h"
#include "line.h"
#include "geom.h"
#include "dgobj.h"
#include "approach.h"
#include "sound.h"
#include "anime.h"
#include "util.h"
#include "stageutil.h"
#include "stagegeom.h"

#define ABS(x) ((x) >= 0 ? (x) : -(x))

typedef struct {
    actor head;
    int map;
    char unknown_24[0x48 - 0x24];
    target body;                        // its hit
    char unknown_90[0xD0 - 0x90];
    MATRIX *base;                       // the part it fires from
    SVECTOR start;
    SVECTOR end;
    int time;                           // frames left to fire, then to -8 fading
    target push;
    int sound_timer;
    dg_prim *beam;
    dg_prim *glows;
    int alpha;
    int ring;                           // the next glow
    int fades[8];
    SVECTOR glow_pos[8];
    gm_object obj;                      // the trail
    MATRIX light[2];
    int frame;
    SVECTOR verts[144];                 // twice 8 rings of 9 points (the model reads 72 from the newest)
    unsigned char faces[56][4];
    SVECTOR normals[8];
    unsigned char normal_idx[56][4];
    unsigned char uvs[56][8];
    unsigned short textures[56];
    char unknown_ABC[4];
} mg_laser_work;

extern int gv_buffer;
extern int GM_CurrentMap;
extern SVECTOR zero_vector;
extern SVECTOR gamed_player_pos;
// In each stage's data:
extern unsigned short mg_laser_messages[2];    // "stop", "kill"
extern dg_kmd mg_laser_kmd;             // one part, its tables set to the work's
extern SVECTOR mg_laser_step;           // 0, -20000, 0
extern int mg_laser_near;               // 45 when it ends within 5000 of the player
extern SVECTOR mg_laser_size;           // 100, 500, 100
extern SVECTOR mg_laser_push_size;      // 300, 1500, 300
extern short mg_laser_beam_extra[4];    // 300, 300, 600, 600
extern short mg_laser_glow_extra[4];    // 500, 500, 1000, 1000
extern char mg_laser_file[];            // "mg_laser.c"
extern SVECTOR mg_laser_mouth_pos;      // 0, -500, 1800
extern SVECTOR mg_laser_mouth_rot;      // -854, 0, 0

int GM_PushTarget(target *self);

// The packet's corners, page and palette from the texture.
static __inline__ void mg_laser_uv(POLY_FT4 *p, dg_texture *tex)
{
    int u;
    int v;
    int w;
    int h;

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

void mg_laser_beam_packets(dg_prim *prim, dg_texture *tex)
{
    POLY_FT4 *p0;
    POLY_FT4 *p1;

    p0 = (POLY_FT4 *)prim->packs[0];
    p1 = (POLY_FT4 *)prim->packs[1];
    setPolyFT4(p0);
    setSemiTrans(p0, 1);
    setPolyFT4(p1);
    setSemiTrans(p1, 1);
    setRGB0(p0, 0, 0, 0);
    setRGB0(p1, 0, 0, 0);
    mg_laser_uv(p0, tex);
    mg_laser_uv(p1, tex);
    prim->ot_offset = 1000;
}

void mg_laser_beam_shade(dg_prim *prim, int c)
{
    POLY_FT4 *p0;
    POLY_FT4 *p1;

    p0 = (POLY_FT4 *)prim->packs[0];
    p1 = (POLY_FT4 *)prim->packs[1];
    setRGB0(p0, c, c, c);
    setRGB0(p1, c, c, c);
}

void mg_laser_glow_packs(POLY_FT4 *pack, dg_texture *tex, int n)
{
    while (n--) {
        setPolyFT4(pack);
        setSemiTrans(pack, 1);
        mg_laser_uv(pack, tex);
        pack->tpage |= 0x60;
        setRGB0(pack, 0, 0, 0);
        pack++;
    }
}

void mg_laser_glow_packets(dg_prim *prim, dg_texture *tex)
{
    mg_laser_glow_packs((POLY_FT4 *)prim->packs[0], tex, 8);
    mg_laser_glow_packs((POLY_FT4 *)prim->packs[1], tex, 8);
    prim->world = prim_identity;
    prim->ot_offset = 1000;
}

// With on, a new glow where the beam ends; each glow fades over 8 frames.
void mg_laser_glows(mg_laser_work *work, int on)
{
    POLY_FT4 *pack;
    int *fade;
    int i;
    int c;

    pack = (POLY_FT4 *)work->glows->packs[gv_buffer];
    fade = work->fades;
    if (on) {
        work->glow_pos[work->ring] = work->end;
        work->fades[work->ring] = 8;
        if (++work->ring >= 8) {
            work->ring = 0;
        }
    }
    for (i = 8; i > 0; i--) {
        if (*fade) {
            c = *fade * 255 / 8;
            pack->r0 = c;
            pack->g0 = c;
            pack->b0 = c;
            (*fade)--;
        } else {
            pack->r0 = 0;
            pack->g0 = 0;
            pack->b0 = 0;
        }
        fade++;
        pack++;
    }
}

void mg_laser_mouth(MATRIX *base, MATRIX *out);

void mg_laser_act(mg_laser_work *work)
{
    SVECTOR from;
    SVECTOR to;
    SVECTOR step;
    SVECTOR p;
    SVECTOR hit;
    MATRIX m;
    VECTOR far;
    map_record *map;
    int len;
    int n;
    int d;
    int found;
    SVECTOR *v;
    SVECTOR *sp;
    int dx;
    int dy;
    int dz;
    int k;
    int x;
    int z;

    switch (message_which(0x3B49, 2, mg_laser_messages)) {
    case 0:
        work->time = -1;
        break;
    case 1:
        GV_DestroyActor(&work->head);
        return;
    }
    GM_CurrentMap = work->map;
    map = map_from_bits(work->map);
    if (work->time >= 0) {
        mg_laser_mouth(work->base, &m);
        work->start.vx = m.t[0];
        work->start.vy = m.t[1];
        work->start.vz = m.t[2];
        geom_set_matrix(&m);
        from = work->start;
        step.vx = 0;
        step.vy = -15000;
        step.vz = 0;
        ApplyRotMatrix(&step, &far);
        far.vx = far.vx * 2 + from.vx;
        far.vy = far.vy * 2 + from.vy;
        far.vz = far.vz * 2 + from.vz;
        len = stagegeom_clip_line(&from, &far, &to, 30000);
        n = len / 20000 + 1;
        d = 0;
        found = 0;
        geom_rotate(&mg_laser_step, &step, 1);
        for (; n > 0; n--) {
            d += 20000;
            if (len < d) {
                p = to;
            } else {
                vec_add(&from, &step, &p);
            }
            if (line_test(map->hzd, &from, &p, 15, 14)) {
                line_hit_point(&p);
                n = 1;
            }
            if (!found) {
                if (target_line_nearest(&from, &p, map->bits, &hit, work->body.side)) {
                    found = 1;
                } else {
                    hit = p;
                }
            }
            from = p;
        }
        work->end = p;
        geom_set_matrix(&m);
        GM_MoveTarget(&work->body, &hit);
        target_damage(&work->body);
        anime_small_explosion(&work->end);
        if (--work->sound_timer <= 0) {
            sound_play_kind(&work->start, 183, 1);
            work->sound_timer = 7;
        }
    }
    work->frame = (work->frame + 7) & 7;
    v = &work->verts[work->frame * 9];
    ((dg_kmd *)work->obj.objs->model)->parts[0].vertices = v;
    sp = (SVECTOR *)getScratchAddr(0);
    dx = (work->start.vx - work->end.vx) / 8;
    dy = (work->start.vy - work->end.vy) / 8;
    dz = (work->start.vz - work->end.vz) / 8;
    *sp = work->end;
    for (k = 9; k > 0; k--) {
        v[0] = *sp;
        v[72] = *sp;
        v++;
        sp->vx += dx;
        sp->vy += dy;
        sp->vz += dz;
    }
    if (work->time > 0) {
        work->alpha = approach_step(work->alpha, 128, 20);
        mg_laser_glows(work, 1);
    } else {
        work->alpha = approach_half(work->alpha, 0);
        mg_laser_glows(work, 0);
    }
    mg_laser_beam_shade(work->beam, work->alpha);
    x = gamed_player_pos.vx - work->end.vx;
    z = gamed_player_pos.vz - work->end.vz;
    if (ABS(x) < 5000 && ABS(z) < 5000) {
        mg_laser_near = 45;
    }
    work->push.center = work->end;
    GM_PushTarget(&work->push);
    if (--work->time < -8) {
        GV_DestroyActor(&work->head);
    }
}

void mg_laser_die(mg_laser_work *work)
{
    dg_prim *prim;

    GM_FreeObject(&work->obj);
    prim = work->beam;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
    prim = work->glows;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
}

int mg_laser_init_targets(mg_laser_work *work, int damage, int side)
{
    target_set(&work->body, 4, side, &mg_laser_size);
    target_set_weapon(&work->body, 0, -1, damage, 0, &zero_vector);
    target_set(&work->push, 8, 1, &mg_laser_push_size);
    return 0;
}

static __inline__ dg_prim *mg_laser_get_prim(int flags, int n, int chanl, SVECTOR *v, void *extra)
{
    dg_prim *prim;

    prim = prim_make(flags, n, chanl, v, extra);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    return prim;
}

void mg_laser_make_model(mg_laser_work *work, SVECTOR *pos);

int mg_laser_init(mg_laser_work *work, MATRIX *base, int side, int damage)
{
    SVECTOR pos;
    MATRIX m;
    dg_prim *prim;
    int map;

    mg_laser_mouth(base, &m);
    pos.vx = m.t[0];
    pos.vy = m.t[1];
    pos.vz = m.t[2];
    mg_laser_make_model(work, &pos);
    work->obj.flags = 349;
    work->obj.light = work->light;
    work->obj.map = GM_CurrentMap;
    work->obj.objs = dgobj_make(&mg_laser_kmd, work->obj.flags, 0);
    chanl_queue_obj(work->obj.objs);
    map = work->obj.map;
    work->obj.objs->groups = map;
    work->obj.objs->world = prim_identity;
    work->obj.objs->light = work->light;
    work->obj.objs->parts[0].ot_offset = 1000;
    prim = mg_laser_get_prim(1042, 1, 0, &work->start, mg_laser_beam_extra);
    work->beam = prim;
    if (!prim) {
        return -1;
    }
    mg_laser_beam_packets(prim, text_get(0xBFE9));
    prim = mg_laser_get_prim(1042, 8, 0, work->glow_pos, mg_laser_glow_extra);
    work->glows = prim;
    if (!prim) {
        return -1;
    }
    mg_laser_glow_packets(prim, text_get(0xBFE9));
    mg_laser_init_targets(work, damage, side);
    work->base = base;
    work->map = GM_CurrentMap;
    sound_play_kind(&work->start, 182, 1);
    work->sound_timer = 10;
    return 0;
}

void *mg_laser_new(MATRIX *base, int side, int damage, int time)
{
    mg_laser_work *work;

    work = actor_new(5, sizeof(mg_laser_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)mg_laser_act, (actor_routine)mg_laser_die, mg_laser_file);
        if (mg_laser_init(work, base, side, damage) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        work->time = time;
    }
    return work;
}

// The trail's mesh: 7 by 8 quads over 8 rings of 9 points, all at pos, its normals 8 around.
void mg_laser_make_model(mg_laser_work *work, SVECTOR *pos)
{
    unsigned char *fp;
    unsigned char *up;
    unsigned char *np;
    long *q;
    long a;
    long b;
    unsigned short *t;
    SVECTOR *nv;
    short code;
    int i;
    int k;
    int n;
    int a0;
    int a1;
    int b0;
    int b1;
    int angle;
    int step;

    mg_laser_kmd.parts[0].vertices = work->verts;
    mg_laser_kmd.parts[0].normals = work->normals;
    mg_laser_kmd.parts[0].normal_idx = (unsigned long *)work->normal_idx;
    mg_laser_kmd.parts[0].uvs = work->uvs[0];
    mg_laser_kmd.parts[0].faces = work->faces[0];
    mg_laser_kmd.parts[0].textures = work->textures;
    fp = work->faces[0];
    for (i = 0; i < 7; i++) {
        k = i * 9;
        for (n = 8; n > 0; n--) {
            *fp++ = k;
            *fp++ = k + 9;
            *fp++ = k + 10;
            *fp++ = k + 1;
            k++;
        }
    }
    q = (long *)work->verts;
    a = ((long *)pos)[0];
    b = ((long *)pos)[1];
    for (n = 144; n > 0; n--) {
        q[0] = a;
        q[1] = b;
        q += 2;
    }
    code = 0xBFE8;
    text_get(code);
    t = work->textures;
    for (n = 56; n > 0; n--) {
        *t++ = code;
    }
    up = work->uvs[0];
    a1 = 0;
    for (i = 0; i < 7; i++) {
        a0 = a1;
        a1 = (i + 1) * 255 / 7;
        b1 = 0;
        for (n = 0; n < 8; n++) {
            b0 = b1;
            b1 = (n + 1) * 255 / 8;
            up[0] = a0;
            up[1] = b0;
            up[2] = a1;
            up[3] = b0;
            up[4] = a1;
            up[5] = b1;
            up[6] = a0;
            up[7] = b1;
            up += 8;
        }
    }
    np = work->normal_idx[0];
    for (i = 0; i < 7; i++) {
        for (n = 8; n > 0; n--) {
            *np++ = i;
            *np++ = i + 1;
            *np++ = i + 1;
            *np++ = i;
        }
    }
    nv = work->normals;
    step = 128;
    for (n = 8, angle = 0; n > 0; n--) {
        nv->vx = rcos(angle);
        nv->vy = rsin(angle);
        angle += step;
        nv++;
    }
    work->light[0].m[0][0] = 4096;
    work->light[0].m[0][1] = 0;
    work->light[0].m[0][2] = 0;
    work->light[1].m[0][0] = 2048;
    work->light[1].m[1][0] = 2048;
    work->light[1].m[2][0] = 2048;
}

// The beam's start: base moved to the mouth and turned down by 854.
void mg_laser_mouth(MATRIX *base, MATRIX *out)
{
    MATRIX m;

    geom_set_matrix(base);
    geom_move(&mg_laser_mouth_pos);
    RotMatrix_gte(&mg_laser_mouth_rot, &m);
    MulRotMatrix0(&m, out);
    SetRotMatrix(out);
    ReadRotMatrix(out);
}
