// Plasma arc: 16 additive "plasma" quads along a zigzag of 17 points between two ends, drifting or jumping at random;
// made by scripts ("hajime" and "yame" start and stop it) or by code between two parts or points.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "prim.h"
#include "message.h"
#include "chanl.h"
#include "geom.h"
#include "gcl.h"
#include "sound.h"
#include "util.h"

typedef struct {
    actor head;
    int map;
    int name;
    MATRIX *from_mat;                   // the parts followed, by code
    MATRIX *to_mat;
    dg_prim *prim;
    SVECTOR box[2];                     // the 'b' option: x and z of the two ends' places at random
    int height;                         // the 'h' option: y at random up to this above box[0]
    int on;                             // "hajime" sets, "yame" clears
    SVECTOR pts[17];
    SVECTOR verts[17][4];               // the prim's, the last quad's never set
    SVECTOR from;
    SVECTOR to;
    SVECTOR from_next;                  // the next ends chosen at random
    SVECTOR to_next;
    SVECTOR unknown_314;
    short turn[17];                     // each point's angle about the line
    short along[17];                    // and place along it, 0 to 4096
    int off[17];                        // and distance from it, by the length
    int time;
    int life;                           // frames to last, by code
    int type;                           // 0, 4, 5: jumping; 1 drifting; 2 both; 255 made by script
    int jitter;
    int width;
    int turn_base;
    int bright;                         // 1: blue-white, else grey
} plasma_work;

extern int GM_CurrentMap;
extern SVECTOR zero_vector;
extern int gv_buffer;
// In each stage's data:
extern unsigned char plasma_tex[];      // "plasma"
extern unsigned char plasma_hajime[];   // "hajime" (start) in Japanese, EUC-JP
extern unsigned char plasma_yame[];     // "yame" (stop) in Japanese
extern char plasma_file[];              // "plasma.c"

// The script's next vectors into out, while there are any; how many.
int plasma_parse_vectors(unsigned char *opt, SVECTOR *out)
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

// Which of the n codes the messages to name brought last, or -1.
int plasma_message_which(unsigned short name, int n, unsigned short *codes)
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

// A packet's colour one grey.
void plasma_grey(POLY_FT4 *p, int shade)
{
    p->r0 = shade;
    p->g0 = shade;
    p->b0 = shade;
}

void plasma_polys(plasma_work *work, POLY_FT4 *p, int n, dg_texture *tex)
{
    int u;
    int v;
    int w;
    int h;

    while (--n >= 0) {
        setPolyFT4(p);
        setSemiTrans(p, 1);
        if (work->bright == 1) {
            setRGB0(p, 150, 150, 250);
        } else {
            setRGB0(p, 80, 80, 80);
        }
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
        p->tpage |= 0x20;
        p++;
    }
}

// Five places along the line at random (turned about it from turn_base, by type 1), the rest between them.
void plasma_start(plasma_work *work, SVECTOR *from, SVECTOR *to)
{
    int i;

    if (work->bright == 1) {
        for (i = 0; i < 5; i++) {
            work->turn[i * 4] = work->turn_base + rand_around(32);
            work->along[i * 4] = rand_below(4096);
            work->off[i * 4] = rand_below(4096);
        }
    } else {
        for (i = 0; i < 5; i++) {
            work->turn[i * 4] = rand_below(4096);
            work->along[i * 4] = rand_below(4096);
            work->off[i * 4] = rand_below(4096);
        }
    }
    if (work->along[8] < work->along[4]) {
        work->along[4] = work->along[8];
    }
    if (work->along[12] < work->along[4]) {
        work->along[4] = work->along[12];
    }
    if (work->along[12] < work->along[8]) {
        work->along[8] = work->along[12];
    }
    work->from = *from;
    work->to = *to;
    work->pts[0] = work->from;
    work->pts[16] = work->to;
    work->along[0] = 0;
    work->along[16] = 4096;
    work->off[0] = 0;
    work->off[16] = 0;
}

// New ends at random in the box, the same share across it in x and z.
void plasma_new_ends(plasma_work *work)
{
    int r;

    r = rand_below(256);
    work->from.vx = work->box[0].vx + (((work->box[1].vx - work->box[0].vx) * r) >> 8);
    work->from.vy = work->box[0].vy + ((work->height * rand_below(256)) >> 8);
    work->from.vz = work->box[0].vz + (((work->box[1].vz - work->box[0].vz) * r) >> 8);
    r = rand_below(256);
    work->to.vx = work->box[0].vx + (((work->box[1].vx - work->box[0].vx) * r) >> 8);
    work->to.vy = work->box[0].vy + ((work->height * rand_below(256)) >> 8);
    work->to.vz = work->box[0].vz + (((work->box[1].vz - work->box[0].vz) * r) >> 8);
    work->from_next = work->from;
    work->to_next = work->to;
    plasma_start(work, &work->from_next, &work->to_next);
}

void plasma_drift(plasma_work *work)
{
    work->turn[4] = (work->turn[4] + rand_below(32)) & 0xFFF;
    work->along[4] = (work->along[4] + rand_around(64)) & 0xFFF;
    work->off[4] = (work->off[4] + rand_around(128)) & 0x7FF;
    work->turn[8] = (work->turn[8] + rand_below(32)) & 0xFFF;
    work->along[8] = (work->along[8] + rand_around(64)) & 0xFFF;
    work->off[8] = (work->off[8] + rand_around(128)) & 0x7FF;
    work->turn[12] = (work->turn[12] + rand_below(32)) & 0xFFF;
    work->along[12] = (work->along[12] + rand_around(64)) & 0xFFF;
    work->off[12] = (work->off[12] + rand_around(128)) & 0x7FF;
    if (work->along[8] < work->along[4]) {
        work->along[4] = work->along[8];
    }
    if (work->along[12] < work->along[4]) {
        work->along[4] = work->along[12];
    }
    if (work->along[12] < work->along[8]) {
        work->along[8] = work->along[12];
    }
}

void plasma_jolt(plasma_work *work)
{
    SVECTOR v;
    SVECTOR rot;
    POLY_FT4 *pack;

    pack = (POLY_FT4 *)work->prim->packs[gv_buffer];
    if ((unsigned)(work->type - 4) < 2) {
        if (work->type == 4) {
            work->from.vx += rand_around(128);
            work->from.vy += rand_around(128);
            work->from.vz += rand_around(128);
        }
        v.vx = 0;
        v.vy = work->width;
        v.vz = 0;
        if (work->bright == 1) {
            rot.vx = 0;
            rot.vy = work->turn_base;
        } else {
            rot.vx = rand_below(4096);
            rot.vy = rand_below(4096);
        }
        rot.vz = 0;
        geom_place(&zero_vector, &rot);
        geom_transform(&v, &v, 1);
        vec_add(&work->to, &v, &work->to);
    } else if (rand_around(32) == 0 && work->type != 255) {
        plasma_grey(pack, 128);
        work->from.vx += rand_around(128);
        work->from.vy += rand_around(128);
        work->from.vz += rand_around(128);
        work->to.vx += rand_around(1024);
        work->to.vy += rand_around(1024);
        work->to.vz += rand_around(1024);
    } else {
        plasma_grey(pack, 80);
    }
    if (work->bright == 1) {
        work->turn[4] += rand_around(64);
        work->along[4] += rand_around(32);
        work->off[4] += rand_around(32);
        work->turn[8] += rand_around(64);
        work->along[8] += rand_around(32);
        work->off[8] += rand_around(32);
        work->turn[12] += rand_around(64);
        work->along[12] += rand_around(32);
        work->off[12] += rand_around(32);
    } else {
        work->turn[4] = work->turn[0] + rand_below(512);
        work->along[4] = rand_below(4096);
        work->off[4] = rand_below(4096) >> 2;
        work->turn[8] = work->turn[4] + rand_below(512);
        work->along[8] = rand_below(4096);
        work->off[8] = rand_below(4096);
        work->turn[12] = work->turn[8] + rand_below(512);
        work->along[12] = rand_below(4096);
        work->off[12] = rand_below(4096) >> 1;
    }
    if (work->along[8] < work->along[4]) {
        work->along[4] = work->along[8];
    }
    if (work->along[12] < work->along[4]) {
        work->along[4] = work->along[12];
    }
    if (work->along[12] < work->along[8]) {
        work->along[8] = work->along[12];
    }
}

// Point i between i - step and i + step.
void plasma_mid(plasma_work *work, int i, int step)
{
    int lo;
    int hi;

    lo = i - step;
    hi = i + step;
    work->along[i] = work->along[lo] + (((work->along[hi] - work->along[lo]) * 3) >> 2);
    work->off[i] = work->off[lo] + ((work->off[hi] - work->off[lo]) >> 1);
    work->turn[i] = work->turn[lo] + ((work->turn[hi] - work->turn[lo]) >> 1);
}

void plasma_act(plasma_work *work)
{
    SVECTOR v;
    SVECTOR angles;
    SVECTOR rot;
    SVECTOR prev;
    SVECTOR next;
    unsigned short codes[2];
    SVECTOR *p;
    SVECTOR *q;
    int dx;
    int dz;
    int dy;
    int flat;
    int dist;
    int i;
    int k;

    GM_CurrentMap = work->map;
    if (work->type != 255) {
        if (work->time > work->life) {
            GV_DestroyActor(&work->head);
        }
        if (work->type != 5) {
            work->from.vx = work->from_mat->t[0];
            work->from.vy = work->from_mat->t[1];
            work->from.vz = work->from_mat->t[2];
            work->to.vx = work->to_mat->t[0];
            work->to.vy = work->to_mat->t[1];
            work->to.vz = work->to_mat->t[2];
        }
    }
    work->time++;
    if (rand_below(512) == 0) {
        work->jitter = rand_around(32);
    }
    switch (work->type) {
    case 2:
        if (work->time % 70 < work->jitter + 35) {
            plasma_jolt(work);
        } else {
            plasma_drift(work);
        }
        break;
    case 0:
    case 4:
    case 5:
        plasma_jolt(work);
        break;
    case 1:
        plasma_drift(work);
        break;
    case 255:
        codes[0] = name_code(plasma_hajime);
        codes[1] = name_code(plasma_yame);
        switch (plasma_message_which(work->name, 2, codes)) {
        case 0:
            work->on = 1;
            plasma_new_ends(work);
            break;
        case 1:
            work->on = 0;
            break;
        }
        work->from = work->from_next;
        work->to = work->to_next;
        if (!work->on) {
            return;
        }
        if (rand_below(16) == 0) {
            plasma_new_ends(work);
        }
        if (work->time % 50 < work->jitter + 35) {
            plasma_jolt(work);
        } else {
            plasma_drift(work);
        }
        if (rand_below(16) == 0) {
            sound_play_kind(&work->from, 179, 1);
        }
        break;
    }
    dx = work->to.vx - work->from.vx;
    dz = work->to.vz - work->from.vz;
    dy = work->to.vy - work->from.vy;
    flat = SquareRoot0(dx * dx + dz * dz);
    dist = vec_distance(&work->from, &work->to);
    angles.vx = ratan2(flat, dy);
    angles.vy = ratan2(dx, dz);
    angles.vz = 0;
    plasma_mid(work, 2, 2);
    plasma_mid(work, 6, 2);
    plasma_mid(work, 10, 2);
    plasma_mid(work, 14, 2);
    for (i = 0, k = 1; i < 8; i++, k += 2) {
        plasma_mid(work, k, 1);
    }
    rot.vx = 0;
    rot.vz = 0;
    v.vx = 0;
    for (i = 0; i < 17; i++) {
        v.vy = (dist * work->along[i]) >> 12;
        v.vz = (dist * work->off[i]) >> 12;
        rot.vy = work->turn[i];
        geom_place(&zero_vector, &rot);
        geom_transform(&v, &work->pts[i], 1);
    }
    geom_place(&work->from, &angles);
    geom_transform(work->pts, work->pts, 17);
    dist >>= 7;
    v.vx = dist + rand_around(16);
    v.vy = dist + rand_around(16);
    v.vz = dist;
    p = &work->pts[1];
    q = work->verts[0];
    prev = work->pts[0];
    vec_add(&work->pts[0], &v, &next);
    for (i = 0; i < 16; i++) {
        *q++ = prev;
        *q = *p;
        prev = *q++;
        *q++ = next;
        vec_add(p, &v, q);
        next = *q++;
        p++;
    }
}

void plasma_die(plasma_work *work)
{
    dg_prim *prim;

    prim = work->prim;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
}

int plasma_make_prim(plasma_work *work)
{
    dg_texture *tex;
    dg_prim *prim;

    tex = text_get(name_code(plasma_tex));
    if (!tex) {
        return -1;
    }
    prim = prim_make(18, 17, 0, work->verts[0], 0);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    work->prim = prim;
    if (!prim) {
        return -1;
    }
    prim->ot_offset = 200;
    plasma_polys(work, (POLY_FT4 *)prim->packs[0], 17, tex);
    plasma_polys(work, (POLY_FT4 *)prim->packs[1], 17, tex);
    return 0;
}

int plasma_init(plasma_work *work, int name, int map)
{
    unsigned char *opt;

    work->jitter = 0;
    work->on = 0;
    work->type = 255;
    work->name = name;
    work->map = map;
    GM_CurrentMap = map;
    opt = GCL_GetOption('b');
    if (!opt) {
        return -1;
    }
    plasma_parse_vectors(opt, work->box);
    opt = GCL_GetOption('h');
    if (opt) {
        work->height = parse_int(opt);
    } else {
        work->height = 0;
    }
    if (plasma_make_prim(work) < 0) {
        return -1;
    }
    return 0;
}

int plasma_init_parts(plasma_work *work, dg_obj **obj, int a, int b, int time, int type, int width)
{
    SVECTOR from;
    SVECTOR to;

    work->bright = 0;
    work->jitter = 0;
    work->map = GM_CurrentMap;
    work->width = width;
    work->life = time + rand_below(16);
    work->from_mat = &(*obj)->parts[a].world;
    work->to_mat = &(*obj)->parts[b].world;
    work->type = type;
    if (plasma_make_prim(work) < 0) {
        return -1;
    }
    from.vx = work->from_mat->t[0];
    from.vy = work->from_mat->t[1];
    from.vz = work->from_mat->t[2];
    to.vx = work->to_mat->t[0];
    to.vy = work->to_mat->t[1];
    to.vz = work->to_mat->t[2];
    plasma_start(work, &from, &to);
    work->time = 0;
    return 0;
}

int plasma_init_points(plasma_work *work, SVECTOR *from, SVECTOR *to, int width)
{
    work->jitter = 0;
    work->time = 0;
    work->life = 1;
    work->map = GM_CurrentMap;
    work->from = *from;
    work->to = *to;
    work->width = width;
    work->bright = 0;
    work->type = 5;
    if (plasma_make_prim(work) < 0) {
        return -1;
    }
    plasma_start(work, from, to);
    return 0;
}

int plasma_init_points_turned(plasma_work *work, SVECTOR *from, SVECTOR *to, int turn, int width)
{
    work->jitter = 0;
    work->time = 0;
    work->life = 1;
    work->map = GM_CurrentMap;
    work->from = *from;
    work->to = *to;
    work->turn_base = turn;
    work->bright = 1;
    work->width = width;
    work->type = 5;
    if (plasma_make_prim(work) < 0) {
        return -1;
    }
    plasma_start(work, from, to);
    return 0;
}

void *plasma_new(int name, int map)
{
    plasma_work *work;

    work = actor_new(4, sizeof(plasma_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)plasma_act, (actor_routine)plasma_die, plasma_file);
        if (plasma_init(work, name, map) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}

void *plasma_new_parts(dg_obj **obj, int a, int b, int time, int type, int width)
{
    plasma_work *work;

    work = actor_new(4, sizeof(plasma_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)plasma_act, (actor_routine)plasma_die, plasma_file);
        if (plasma_init_parts(work, obj, a, b, time, type, width) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}

void *plasma_new_points(SVECTOR *from, SVECTOR *to, int width)
{
    plasma_work *work;

    work = actor_new(4, sizeof(plasma_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)plasma_act, (actor_routine)plasma_die, plasma_file);
        if (plasma_init_points(work, from, to, width) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}

void *plasma_new_points_turned(SVECTOR *from, SVECTOR *to, int turn, int width)
{
    plasma_work *work;

    work = actor_new(4, sizeof(plasma_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)plasma_act, (actor_routine)plasma_die, plasma_file);
        if (plasma_init_points_turned(work, from, to, turn, width) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}
