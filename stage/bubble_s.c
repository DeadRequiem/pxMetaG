// Bubbles rising in the 'b' box: from the player while inside it, else from the box floor at random.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "prim.h"
#include "chanl.h"
#include "message.h"
#include "object.h"
#include "gcl.h"
#include "gvd.h"
#include "util.h"

typedef struct {
    actor head;
    int map;
    int name;
    dg_prim *prims[4];
    short sizes[4][4];
    SVECTOR pos[4];
    SVECTOR speed;                      // 's'
    int active[4];
    int age[4];
    int frame;                          // since the player entered the box
    int count;                          // bubbles moving
    int in_box;                         // the player
    int ripple;                         // 'r'
    int has_box;                        // 'b' given
    SVECTOR box[2];                     // 'b': min, max
    int unknown_C4;                     // never set here; nonzero: bubbles end 3000 from the player's height
} bubble_s_work;

extern int GM_CurrentMap;
extern int gv_buffer;
extern SVECTOR zero_vector;
extern gm_object *player_object;
extern SVECTOR gamed_player_pos;
// In each stage's data:
extern unsigned char bubble_s_burst[];  // "baburu hajikero" (EUC-JP)
extern unsigned char bubble_s_kill[];   // "kill"
extern unsigned char bubble_s_texture[];    // "awa_s"
extern char bubble_s_file[];            // "bubble_s.c"

void *ripple_new(MATRIX *place, int size);

// A packet's colour one grey.
void bubble_s_grey(POLY_FT4 *p, int shade)
{
    p->r0 = shade;
    p->g0 = shade;
    p->b0 = shade;
}

// The script's next vectors into out, while there are any; how many.
int bubble_s_parse_vectors(unsigned char *opt, SVECTOR *out)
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

// n see-through packets of tex, black.
void bubble_s_polys(POLY_FT4 *p, int n, dg_texture *tex)
{
    int u;
    int v;
    int w;
    int h;

    while (--n >= 0) {
        setPolyFT4(p);
        setSemiTrans(p, 1);
        setRGB0(p, 0, 0, 0);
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

// Bubble i's frame: it grows with its age (to 40), rises by 's' and wobbles; it ends at the box's top (a ripple
// with 'r'), or with unknown_C4 more than 3000 from the player's height.
void bubble_s_bubble(bubble_s_work *work, int i)
{
    SVECTOR d;
    MATRIX m;
    int size;
    int t;
    int dy;

    size = ++work->age[i] / 8 + 20;
    if (size > 40) {
        size = 40;
    }
    d.vx = work->speed.vx + rand_around(16);
    d.vy = work->speed.vy + 15;
    d.vz = work->speed.vz + rand_around(16);
    work->pos[i].vx += d.vx;
    work->pos[i].vy += d.vy;
    work->pos[i].vz += d.vz;
    t = size + rand_below(4096) % size / 4;
    work->sizes[i][0] = t / 2;
    work->sizes[i][1] = size / 2;
    work->sizes[i][2] = t;
    work->sizes[i][3] = size;
    if (!work->unknown_C4) {
        if (work->pos[i].vy > work->box[1].vy) {
            work->active[i] = 0;
            work->count--;
            if (work->ripple) {
                m = prim_identity;
                m.t[0] = work->pos[i].vx;
                m.t[1] = work->pos[i].vy;
                m.t[2] = work->pos[i].vz;
                ripple_new(&m, 2000);
            }
        }
    } else {
        dy = work->pos[i].vy - gamed_player_pos.vy;
        if (dy < 0) {
            dy = gamed_player_pos.vy - work->pos[i].vy;
        }
        if (dy > 3000) {
            work->active[i] = 0;
            if (--work->count <= 0) {
                GV_DestroyActor(&work->head);
            }
        }
    }
}

// 1 if p lies inside box (min, max).
int bubble_s_inside(SVECTOR *box, SVECTOR *p)
{
    if (p->vx > box[0].vx && p->vy > box[0].vy && p->vz > box[0].vz && p->vx < box[1].vx && p->vy < box[1].vy &&
        p->vz < box[1].vz) {
        return 1;
    }
    return 0;
}

// Which of the n codes the messages to name brought last, or -1.
int bubble_s_message_which(unsigned short name, int n, unsigned short *codes)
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

void bubble_s_act(bubble_s_work *work)
{
    SVECTOR pos;
    unsigned short codes[2];
    POLY_FT4 *pack;
    int n;
    int i;

    GM_CurrentMap = work->map;
    work->frame++;
    codes[0] = name_code(bubble_s_burst);
    codes[1] = name_code(bubble_s_kill);
    n = bubble_s_message_which(work->name, 2, codes);
    if (n < 2) {
        if (n >= 0) {
            GV_DestroyActor(&work->head);
            return;
        }
    }
    pos.vx = player_object->objs->parts[6].world.t[0];
    pos.vy = player_object->objs->parts[6].world.t[1];
    pos.vz = player_object->objs->parts[6].world.t[2];
    if (!work->unknown_C4) {
        if (bubble_s_inside(work->box, &pos)) {
            if (!work->in_box) {
                work->in_box = 1;
                work->frame = 0;
            }
        } else if (work->in_box == 1) {
            work->in_box = 0;
        }
    }
    if (!work->unknown_C4) {
        if (work->in_box) {
            if (work->count < 4 && rand_below(32) == 0) {
                work->count++;
                for (i = 0; i < 4; i++) {
                    if (!work->active[i]) {
                        work->active[i] = 1;
                        work->age[i] = 0;
                        work->pos[i] = pos;
                        break;
                    }
                }
            }
        } else if (work->count < 4 && (gv_frame_count & 16)) {
            work->count++;
            for (i = 0; i < 4; i++) {
                if (!work->active[i]) {
                    work->active[i] = 1;
                    work->age[i] = 0;
                    work->pos[i].vx = work->box[0].vx +
                                      ((work->box[1].vx - work->box[0].vx) * rand_below(4096) >> 12);
                    work->pos[i].vy = work->box[0].vy;
                    work->pos[i].vz = work->box[0].vz +
                                      ((work->box[1].vz - work->box[0].vz) * rand_below(4096) >> 12);
                    break;
                }
            }
        }
    }
    for (i = 0; i < 4; i++) {
        pack = (POLY_FT4 *)work->prims[i]->packs[gv_buffer];
        if (work->active[i]) {
            bubble_s_grey(pack, 64);
            bubble_s_bubble(work, i);
        } else {
            bubble_s_grey(pack, 0);
        }
    }
}

void bubble_s_free_prim(bubble_s_work *work, int i)
{
    dg_prim *prim;

    prim = work->prims[i];
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
}

void bubble_s_die(bubble_s_work *work)
{
    dg_prim *prim;
    int i;

    for (i = 0; i < 4; i++) {
        prim = work->prims[i];
        if (prim) {
            chanl_dequeue_prim(prim);
            prim_free(prim);
        }
    }
}

// Not built: kept as assembly until it matches (open-items.md).
int bubble_s_make_prims(bubble_s_work *work)
{
    dg_texture *tex;
    dg_prim *prim;
    int i;

    tex = text_get(name_code(bubble_s_texture));
    if (!tex) {
        return -1;
    }
    for (i = 0; i < 4; i++) {
        prim = prim_make(1042, 1, 0, &work->pos[i], work->sizes[i]);
        if (prim) {
            chanl_queue_prim(prim);
            prim->groups = GM_CurrentMap;
        }
        work->prims[i] = prim;
        if (!prim) {
            if (i > 0) {
                bubble_s_free_prim(work, i);
            }
            return -1;
        }
        prim->ot_offset = 100;
        bubble_s_polys((POLY_FT4 *)prim->packs[0], 1, tex);
        bubble_s_polys((POLY_FT4 *)prim->packs[1], 1, tex);
    }
    return 0;
}

int bubble_s_init(bubble_s_work *work, int name, int map)
{
    unsigned char *opt;
    int i;

    work->unknown_C4 = 0;
    work->name = name;
    work->map = map;
    GM_CurrentMap = map;
    opt = GCL_GetOption('b');
    if (opt) {
        work->has_box = 1;
        bubble_s_parse_vectors(opt, work->box);
    } else {
        work->has_box = 0;
    }
    opt = GCL_GetOption('r');
    if (opt) {
        work->ripple = parse_int(opt);
    } else {
        work->ripple = 0;
    }
    opt = GCL_GetOption('s');
    if (opt) {
        bubble_s_parse_vectors(opt, &work->speed);
    } else {
        work->speed = zero_vector;
    }
    if (bubble_s_make_prims(work) < 0) {
        return -1;
    }
    work->in_box = 0;
    work->count = 0;
    for (i = 0; i < 4; i++) {
        work->active[i] = 0;
    }
    return 0;
}

void *bubble_s_new(int name, int map)
{
    bubble_s_work *work;

    work = actor_new(4, sizeof(bubble_s_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)bubble_s_act, (actor_routine)bubble_s_die, bubble_s_file);
        if (bubble_s_init(work, name, map) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}
