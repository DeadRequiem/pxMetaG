// Patrol lamps (up to four): "open" lights them, their spots turn, a red-orange tint pulses, stronger near a lamp, and
// a siren sounds; "close" puts them out. Their light falls on the walls ('w') as two quads a lamp.
#include "sdk.h"
#include "actor.h"
#include "message.h"
#include "mem.h"
#include "gcl.h"
#include "dg.h"
#include "prim.h"
#include "chanl.h"
#include "geom.h"
#include "light.h"
#include "object.h"
#include "camera.h"
#include "sound.h"
#include "util.h"
#include "mts_new.h"

// The screen's tint, from area 2.
typedef struct {
    DR_TPAGE tpage[2];                  // per buffer: added blending
    TILE tile[2];                       // the whole screen, its colour the tint
} pato_lmp_tint;

// A point of a lamp's light on the walls.
typedef struct {
    short on;
    short kind;                         // the wall's: 0 to 3, the way its quad lies
    short shade;                        // 255 at the lamp, less with distance (0 at 3500)
    short pad;
} pato_lmp_spot;

typedef struct {
    actor head;
    pato_lmp_tint *tint;
    gm_object_full bodies[4];
    gm_object_full lamps[4];
    gm_object_full spots[4];
    gm_object_full spots2[4];           // the second spot, turned half round
    MATRIX lights[4][2];                // the bodies'
    MATRIX spot_light[2];               // the spots' (light[0].t 16 each)
    SVECTOR pos[4];                     // 'p'
    SVECTOR rot[4];                     // 'd'
    SVECTOR turn[4];                    // the spots', 128 more a frame while lit
    int n;                              // lamps
    dg_prim *prim;                      // two quads a lamp, "patlit"
    SVECTOR verts[4][2][4];
    int dists[4];                       // each lamp's distance from the camera (set while lit; no reader here)
    SVECTOR points[4][32];              // where each lamp's light falls ('w')
    pato_lmp_spot marks[4][32];
    int fade_frames;                    // 8
    int fade_len;
    int fade_time;
    SVECTOR from;                       // the tint's colour, fading from this
    SVECTOR to;                         // to this
    int pulse;                          // the next fade's way: 0 to the colour, 1 to black
    int tinted;                         // 1 while the tint is drawn
    int time;                           // frames since lit (picks the quads' marks)
    int unknown_1944;                   // 1 at the init's end; no reader here
    int map;
    int name;
    int lit;
    int full_tint;                      // the 'l' option: the tint at full wherever the camera is
    int placed;                         // 1 once the bodies were placed
    int siren;                          // 1 while the siren sounds ("se_on", "se_off")
    int siren_time;
    int se;                             // the 's' option (181)
} pato_lmp_work;

extern int GM_CurrentMap;
extern int gv_buffer;
extern SVECTOR zero_vector;
// In each stage's data:
extern unsigned char pato_lmp_open_jp[];        // "open" in Japanese (EUC-JP)
extern unsigned char pato_lmp_close_jp[];       // "close" in Japanese (EUC-JP)
extern unsigned char pato_lmp_open[];           // "open"
extern unsigned char pato_lmp_close[];          // "close"
extern unsigned char pato_lmp_se_on[];          // "se_on"
extern unsigned char pato_lmp_se_off[];         // "se_off"
extern unsigned char pato_lmp_tex[];            // "patlit"
extern unsigned char pato_lmp_spot_model[];     // "pat_spt1"
extern unsigned char pato_lmp_body_model[];     // "pat_body"
extern unsigned char pato_lmp_lamp_model[];     // "pat_lamp"
extern char pato_lmp_file[];                    // "pato_lmp.c"

// Which of the n codes the messages to name brought last, or -1.
int pato_lmp_message_which(unsigned short name, int n, unsigned short *codes)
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

int pato_lmp_parse_vectors(unsigned char *opt, SVECTOR *out)
{
    unsigned char *p;
    int n;

    n = 0;
    while ((p = parse_next())) {
        parse_vector(p, (short *)out);
        out++;
        n++;
    }
    return n;
}

void pato_lmp_grey(POLY_FT4 *p, int shade)
{
    setRGB0(p, shade / 2, shade / 2, shade / 2);
}

// n see-through quads (added) of tex, black.
void pato_lmp_set_polys(POLY_FT4 *p, int n, dg_texture *tex)
{
    int u;
    int v;
    int w;
    int h;

    while (--n >= 0) {
        setlen(p, 9);
        p->code = 0x2E;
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
        p->tpage |= 0x60;
        setRGB0(p, 0, 0, 0);
        p++;
    }
}

// The tint a frame on towards its colour.
void pato_lmp_fade(pato_lmp_work *work)
{
    SVECTOR c;

    if (actor_pause_mask) {
        return;
    }
    if (++work->fade_time <= work->fade_len) {
        c.vx = work->from.vx + (work->to.vx - work->from.vx) * work->fade_time / work->fade_len;
        c.vy = work->from.vy + (work->to.vy - work->from.vy) * work->fade_time / work->fade_len;
        c.vz = work->from.vz + (work->to.vz - work->from.vz) * work->fade_time / work->fade_len;
    } else {
        c.vx = work->to.vx;
        c.vy = work->to.vy;
        c.vz = work->to.vz;
    }
    (work->tint->tile + gv_buffer)->r0 = c.vx;
    (work->tint->tile + gv_buffer)->g0 = c.vy;
    (work->tint->tile + gv_buffer)->b0 = c.vz;
}

void pato_lmp_fade_to(pato_lmp_work *work, int frames, short r, short g, short b)
{
    work->fade_len = frames;
    work->to.vx = r;
    work->to.vy = g;
    work->to.vz = b;
}

// Lamp i's quad j at its mark k, sized and shaded by the mark's distance, or black.
// Not built: kept as assembly until it matches (open-items.md).
void pato_lmp_quad(pato_lmp_work *work, int i, int k, int j)
{
    POLY_FT4 *p;
    SVECTOR *v;
    SVECTOR c;
    int s;
    int shade;
    int kind;
    int a;
    int b;
    int h;

    p = (POLY_FT4 *)work->prim->packs[gv_buffer];
    p += i * 2;
    p += j;
    if (work->marks[i][k].on) {
        v = work->verts[i][j];
        c = work->points[i][k];
        shade = work->marks[i][k].shade;
        kind = work->marks[i][k].kind;
        s = 255 - shade;
        b = s * 9 + 50;
        a = s * 12 + 50;
        h = s * 4 + 150;
        switch (kind) {
        case 0:
            v->vx = c.vx - a;
            v->vy = c.vy + h;
            v->vz = c.vz;
            v++;
            v->vx = c.vx + b;
            v->vy = c.vy + h;
            v->vz = c.vz;
            v++;
            v->vx = c.vx - a;
            v->vy = c.vy - h;
            v->vz = c.vz;
            v++;
            v->vx = c.vx + b;
            v->vy = c.vy - h;
            v->vz = c.vz;
            break;
        case 1:
            v->vx = c.vx;
            v->vz = c.vz - a;
            v->vy = c.vy + h;
            v++;
            v->vx = c.vx;
            v->vz = c.vz + b;
            v->vy = c.vy + h;
            v++;
            v->vx = c.vx;
            v->vz = c.vz - a;
            v->vy = c.vy - h;
            v++;
            v->vx = c.vx;
            v->vz = c.vz + b;
            v->vy = c.vy - h;
            break;
        case 2:
            v->vx = c.vx + a;
            v->vy = c.vy + h;
            v->vz = c.vz;
            v++;
            v->vx = c.vx - b;
            v->vy = c.vy + h;
            v->vz = c.vz;
            v++;
            v->vx = c.vx + a;
            v->vy = c.vy - h;
            v->vz = c.vz;
            v++;
            v->vx = c.vx - b;
            v->vy = c.vy - h;
            v->vz = c.vz;
            break;
        case 3:
            v->vx = c.vx;
            v->vz = c.vz + a;
            v->vy = c.vy + h;
            v++;
            v->vx = c.vx;
            v->vz = c.vz - b;
            v->vy = c.vy + h;
            v++;
            v->vx = c.vx;
            v->vz = c.vz + a;
            v->vy = c.vy - h;
            v++;
            v->vx = c.vx;
            v->vz = c.vz - b;
            v->vy = c.vy - h;
            break;
        }
    } else {
        shade = 0;
    }
    pato_lmp_grey(p, shade);
}

// The spots and their light shown, their turns reset; the tint on.
void pato_lmp_lights_on(pato_lmp_work *work)
{
    int i;

    for (i = 0; i < work->n; i++) {
        work->spots[i].head.objs->flags &= ~0x80;
        work->spots2[i].head.objs->flags &= ~0x80;
        work->prim->flags &= ~0x100;
        work->turn[i] = zero_vector;
    }
    work->tinted = 1;
}

// The spots and their light hidden.
void pato_lmp_lights_off(pato_lmp_work *work)
{
    int i;

    for (i = 0; i < work->n; i++) {
        work->spots[i].head.objs->flags |= 0x80;
        work->spots2[i].head.objs->flags |= 0x80;
        work->prim->flags |= 0x100;
    }
}

void pato_lmp_act(pato_lmp_work *work)
{
    SVECTOR rot;
    SVECTOR *pos;
    SVECTOR *turn;
    gm_object_full *spot;
    gm_object_full *spot2;
    gm_object_full *lamp;
    unsigned short codes[6];
    int i;
    int t;
    int t2;
    int near;
    int d;
    unsigned long *ot;

    GM_CurrentMap = work->map;
    codes[0] = name_code(pato_lmp_open_jp);
    codes[1] = name_code(pato_lmp_close_jp);
    codes[2] = name_code(pato_lmp_open);
    codes[3] = name_code(pato_lmp_close);
    codes[4] = name_code(pato_lmp_se_on);
    codes[5] = name_code(pato_lmp_se_off);
    switch (pato_lmp_message_which(work->name, 6, codes)) {
    case 0:
    case 2:
        work->lit = 1;
        pato_lmp_lights_on(work);
        work->time = 0;
        work->siren = 1;
        break;
    case 1:
    case 3:
        work->lit = 0;
        pato_lmp_lights_off(work);
        break;
    case 4:
        work->siren = 1;
        break;
    case 5:
        work->siren = 0;
        break;
    }
    if (!work->placed) {
        work->placed = 1;
        for (i = 0; i < work->n; i++) {
            geom_place(&work->pos[i], &work->rot[i]);
            object_act(&work->lamps[i].head);
            object_act(&work->bodies[i].head);
            light_get_matrix(&work->pos[i], work->lights[i]);
        }
    }
    if (!work->lit && !work->tinted) {
        return;
    }
    work->time++;
    near = 0x10000;
    if (work->lit == 1) {
        work->tinted = 1;
        pos = work->pos;
        turn = work->turn;
        lamp = work->lamps;
        spot = work->spots;
        spot2 = work->spots2;
        for (i = 0; i < work->n; i++, pos++, turn++, lamp++, spot++, spot2++) {
            turn->vy += 128;
            geom_place(pos, turn);
            object_act(&spot->head);
            rot = *turn;
            rot.vy += 2048;
            geom_place(pos, &rot);
            object_act(&spot2->head);
            object_act(&lamp->head);
            if (work->full_tint == 1) {
                near = 0;
            } else {
                d = vec_distance(pos, &camera_final.v.eye);
                work->dists[i] = d;
                if (d < near) {
                    near = d;
                }
            }
        }
    } else {
        near = 0;
    }
    t = work->time;
    t %= 32;
    if (mts_get_vbl_count() - work->siren_time >= 64) {
        work->siren_time = mts_get_vbl_count();
        if (work->lit == 1 && work->siren == 1) {
            sound_play_with(0, 127, work->se);
        }
    }
    t2 = t + 16;
    if (t2 >= 32) {
        t2 = t - 16;
    }
    for (i = 0; i < work->n; i++) {
        pato_lmp_quad(work, i, t, 0);
        pato_lmp_quad(work, i, t2, 1);
    }
    if (work->tinted != 1 || near >= 16384) {
        return;
    }
    ot = chanl_channels[1].ot[gv_buffer];
    addPrim(ot, &work->tint->tile[gv_buffer]);
    addPrim(ot, &work->tint->tpage[gv_buffer]);
    pato_lmp_fade(work);
    if (work->fade_time == work->fade_len) {
        work->fade_time = 0;
        work->from = work->to;
        switch (work->pulse) {
        case 0:
            near = 16384 - near;
            pato_lmp_fade_to(work, work->fade_frames, near / 128, near / 512, 0);
            break;
        case 1:
            pato_lmp_fade_to(work, work->fade_frames, 0, 0, 0);
            break;
        }
        if (++work->pulse >= 2) {
            work->pulse = 0;
        }
        if (work->pulse == 1 && !work->lit) {
            work->tinted = 0;
        }
    }
}

void pato_lmp_die(pato_lmp_work *work)
{
    dg_prim *prim;
    int i;

    prim = work->prim;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
    for (i = 0; i < work->n; i++) {
        GM_FreeObject(&work->bodies[i].head);
        GM_FreeObject(&work->lamps[i].head);
        GM_FreeObject(&work->spots[i].head);
        GM_FreeObject(&work->spots2[i].head);
    }
    if (work->tint) {
        mem_void_area2((char *)work->tint);
    }
}

void pato_lmp_move(SVECTOR *v, short dx, short dz)
{
    v->vx += dx;
    v->vz += dz;
}

// Lamp i's mark k of the wall's kind, shaded by its distance from the lamp; one past 3500 put out.
void pato_lmp_mark(pato_lmp_work *work, int i, int k, int kind)
{
    int d;

    d = vec_distance(&work->pos[i], &work->points[i][k]);
    if (d > 3500 && work->marks[i][k].on) {
        work->marks[i][k].on = 0;
    } else {
        work->marks[i][k].kind = kind;
        work->marks[i][k].shade = 255 - d * 255 / 3500;
    }
}

// Not built: kept as assembly until it matches (open-items.md).
int pato_lmp_init(pato_lmp_work *work, int name, int map)
{
    SVECTOR pts[4][16];
    int offs[4][16];
    int walls[4];
    int n;
    int i;
    int j;
    int k;
    int kind;
    int from;
    int to;
    int half;
    int c;
    int s;
    int t;
    unsigned char *opt;
    dg_prim *prim;
    dg_texture *tex;
    pato_lmp_tint *tint;
    gm_object_full *obj;

    n = 0;
    work->unknown_1944 = 0;
    work->name = name;
    work->map = map;
    GM_CurrentMap = map;
    if (GCL_GetOption('l')) {
        work->full_tint = 1;
    } else {
        work->full_tint = 0;
    }
    if ((opt = GCL_GetOption('p'))) {
        n = work->n = pato_lmp_parse_vectors(opt, work->pos);
        if (n > 4) {
            return -1;
        }
    }
    if ((opt = GCL_GetOption('d'))) {
        n = pato_lmp_parse_vectors(opt, work->rot);
        if (n > 4) {
            return -1;
        }
        for (i = 0; i < n; i++) {
            work->turn[i] = zero_vector;
        }
    }
    if (n != work->n) {
        return -1;
    }
    if ((opt = GCL_GetOption('s'))) {
        work->se = parse_int(opt);
    } else {
        work->se = 181;
    }
    if ((opt = GCL_GetOption('w'))) {
        for (i = 0; i < n; i++) {
            for (k = 0; k < 4; k++) {
                if (!(opt = parse_next())) {
                    break;
                }
                walls[k] = parse_int(opt);
            }
            for (j = 0; j < 16; j++) {
                c = rcos(j * 128 - 960);
                s = rsin(j * 128 - 960);
                if (c == 0) {
                    c = 1;
                }
                pts[0][j] = work->pos[i];
                offs[0][j] = walls[0] * s / c;
                pato_lmp_move(&pts[0][j], -offs[0][j], -walls[0]);
                pts[1][j] = work->pos[i];
                offs[1][j] = walls[1] * s / c;
                pato_lmp_move(&pts[1][j], -walls[1], offs[1][j]);
                pts[2][j] = work->pos[i];
                offs[2][j] = walls[2] * s / c;
                pato_lmp_move(&pts[2][j], offs[2][j], walls[2]);
                pts[3][j] = work->pos[i];
                offs[3][j] = walls[3] * s / c;
                pato_lmp_move(&pts[3][j], walls[3], -offs[3][j]);
            }
            kind = 0;
            from = 8;
            to = 8;
            for (j = 0; j < to; j++) {
                work->marks[i][j].on = 1;
                t = offs[3][j + from];
                if ((abs(t) < walls[0] || walls[0] == -1) && walls[3] != -1) {
                    work->points[i][j] = pts[3][j + from];
                    kind = 1;
                } else if (walls[0] != -1) {
                    work->points[i][j] = pts[0][j];
                    kind = 0;
                } else {
                    work->marks[i][j].on = 0;
                }
                pato_lmp_mark(work, i, j, kind);
            }
            from = to;
            to += 8;
            for (; j < to; j++) {
                work->marks[i][j].on = 1;
                t = offs[0][j];
                if ((abs(t) < walls[1] || walls[1] == -1) && walls[0] != -1) {
                    work->points[i][j] = pts[0][j];
                    kind = 0;
                } else if (walls[1] != -1) {
                    work->points[i][j] = pts[1][j - from];
                    kind = 3;
                } else {
                    work->marks[i][j].on = 0;
                }
                pato_lmp_mark(work, i, j, kind);
            }
            from = to;
            half = 8;
            to += 8;
            for (; j < to; j++) {
                work->marks[i][j].on = 1;
                t = offs[1][j - half];
                if ((abs(t) < walls[2] || walls[2] == -1) && walls[1] != -1) {
                    work->points[i][j] = pts[1][j - half];
                    kind = 3;
                } else if (walls[2] != -1) {
                    work->points[i][j] = pts[2][j - from];
                    kind = 2;
                } else {
                    work->marks[i][j].on = 0;
                }
                pato_lmp_mark(work, i, j, kind);
            }
            from = to;
            half = 16;
            to += 8;
            for (; j < to; j++) {
                work->marks[i][j].on = 1;
                t = offs[2][j - half];
                if ((abs(t) < walls[3] || walls[3] == -1) && walls[2] != -1) {
                    work->points[i][j] = pts[2][j - half];
                    kind = 2;
                } else if (walls[3] != -1) {
                    work->points[i][j] = pts[3][j - from];
                    kind = 1;
                } else {
                    work->marks[i][j].on = 0;
                }
                pato_lmp_mark(work, i, j, kind);
            }
        }
    }
    prim = prim_make(0x1012, work->n * 2, 0, work->verts[0][0], 0);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    work->prim = prim;
    if (!prim) {
        return -1;
    }
    prim->ot_offset = 5000;
    tex = text_get(name_code(pato_lmp_tex));
    if (!tex) {
        return -1;
    }
    pato_lmp_set_polys((POLY_FT4 *)prim->packs[0], work->n * 2, tex);
    pato_lmp_set_polys((POLY_FT4 *)prim->packs[1], work->n * 2, tex);
    work->spot_light[0].t[0] = 16;
    work->spot_light[0].t[1] = 16;
    work->spot_light[0].t[2] = 16;
    for (i = 0; i < work->n; i++) {
        obj = &work->bodies[i];
        GM_InitObject(obj, name_code(pato_lmp_body_model), 109, 0);
        GM_ConfigObjectJoint(&obj->head);
        GM_ConfigObjectLight(&obj->head, work->lights[i]);
        obj = &work->lamps[i];
        GM_InitObject(obj, name_code(pato_lmp_lamp_model), 109, 0);
        GM_ConfigObjectJoint(&obj->head);
        obj = &work->spots[i];
        GM_InitObject(obj, name_code(pato_lmp_spot_model), 365, 0);
        GM_ConfigObjectJoint(&obj->head);
        GM_ConfigObjectLight(&obj->head, work->spot_light);
        obj = &work->spots2[i];
        GM_InitObject(obj, name_code(pato_lmp_spot_model), 365, 0);
        GM_ConfigObjectJoint(&obj->head);
        GM_ConfigObjectLight(&obj->head, work->spot_light);
    }
    tint = mem_alloc_area2(sizeof(pato_lmp_tint));
    work->tint = tint;
    if (!tint) {
        return -1;
    }
    setlen(&tint->tpage[0], 1);
    tint->tpage[0].code[0] = 0xE1000220;
    setlen(&tint->tpage[1], 1);
    tint->tpage[1].code[0] = 0xE1000220;
    setlen(&tint->tile[0], 3);
    tint->tile[0].code = 0x62;
    tint->tile[0].x0 = -160;
    tint->tile[0].y0 = -112;
    tint->tile[0].w = 320;
    tint->tile[0].h = 224;
    tint->tile[1] = tint->tile[0];
    setRGB0(&tint->tile[0], 0, 0, 0);
    setRGB0(&tint->tile[1], 0, 0, 0);
    work->from = zero_vector;
    work->to.vx = 0;
    work->to.vy = 0;
    work->to.vz = 0;
    work->fade_len = 1;
    work->pulse = 0;
    work->tinted = 0;
    work->fade_frames = 8;
    work->time = 0;
    work->lit = 0;
    pato_lmp_lights_off(work);
    work->unknown_1944 = 1;
    work->placed = 0;
    work->siren = 1;
    work->siren_time = mts_get_vbl_count();
    return 0;
}

void *pato_lmp_new(int name, int map)
{
    pato_lmp_work *work;

    work = actor_new(4, sizeof(pato_lmp_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)pato_lmp_act, (actor_routine)pato_lmp_die, pato_lmp_file);
        if (pato_lmp_init(work, name, map) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}
