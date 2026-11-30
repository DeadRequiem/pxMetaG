// VR menus' background: four see-through quads covering the screen ("op_back_l" and "op_back_r"), scrolling over
// 177 frames and fading between the colours of one of four sets every 900.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "prim.h"
#include "chanl.h"
#include "gcl.h"
#include "util.h"

typedef struct {
    actor head;
    dg_prim *prim;
    POLY_FT4 polys[4];                  // copied to the prim's packets each frame
    dg_texture *tex_l;
    dg_texture *tex_r;
    int frame;                          // 0 to 177
    int fade;                           // 0 to 900, toward the next colour
    int set;                            // the 't' option: a set of bg2_colours
    int colour[3];
    int phase;                          // 0 to 3, in bg2_order
} bg2_work;

extern int GM_CurrentMap;
extern int gv_buffer;
// In each stage's data:
extern int bg2_colours[4][3][3];        // 4 sets of 3 colours (r, g, b); the 't' option picks one, unchecked
extern int bg2_order[4];                // {0, 1, 0, 2}
extern unsigned char bg2_tex_l[];       // "op_back_l"
extern unsigned char bg2_tex_r[];       // "op_back_r"
extern char bg2_file[];                 // "bg2.c"

void bg2_fade(bg2_work *work)
{
    int a;
    int b;
    int i;

    a = bg2_order[work->phase];
    b = bg2_order[(work->phase + 1) % 4];
    for (i = 0; i < 3; i++) {
        work->colour[i] = (bg2_colours[work->set][a][i] * (900 - work->fade) +
                           bg2_colours[work->set][b][i] * work->fade) / 900;
        if (work->frame < 30) {
            work->colour[i] = work->colour[i] * work->frame / 30;
        } else if (work->frame >= 148) {
            work->colour[i] = work->colour[i] * (177 - work->frame) / 30;
        }
    }
    if (++work->fade > 900) {
        work->fade = 0;
        work->phase = (work->phase + 1) % 4;
    }
}

void bg2_scroll(bg2_work *work)
{
    POLY_FT4 *p;
    int s;
    int r;
    int g;
    int b;
    int u;
    int v;
    int t;

    s = work->frame / 2;
    bg2_fade(work);
    r = work->colour[0];
    g = work->colour[1];
    b = work->colour[2];
    p = &work->polys[0];
    p->u0 = p->u2 = work->tex_l->u + s;
    p->v0 = p->v1 = work->tex_l->v + s;
    u = work->tex_l->u;
    v = work->tex_l->v;
    p->r0 = r;
    p->g0 = g;
    p->b0 = b;
    p->u1 = p->u3 = u + 159;
    p->v2 = p->v3 = v + 111;
    p = &work->polys[1];
    p->u0 = p->u2 = work->tex_l->u + s;
    p->v0 = p->v1 = 112;
    p->u1 = p->u3 = work->tex_l->u + 159;
    t = 223 - s;
    p->v2 = p->v3 = t;
    p->r0 = r;
    p->g0 = g;
    p->b0 = b;
    p = &work->polys[2];
    p->u0 = p->u2 = 0;
    p->v0 = p->v1 = work->tex_r->v + s;
    p->v2 = p->v3 = work->tex_r->v + 111;
    t = 159 - s;
    p->u1 = p->u3 = t;
    p->r0 = r;
    p->g0 = g;
    p->b0 = b;
    p = &work->polys[3];
    p->u1 = p->u3 = t;
    p->u0 = p->u2 = 0;
    p->v0 = p->v1 = 0;
    p->v2 = p->v3 = 111 - s;
    p->r0 = r;
    p->g0 = g;
    p->b0 = b;
    if (work->frame == 177) {
        work->frame = 0;
    }
}

void bg2_act(bg2_work *work)
{
    POLY_FT4 *pack;
    POLY_FT4 *poly;
    int i;

    bg2_scroll(work);
    pack = (POLY_FT4 *)work->prim->packs[gv_buffer];
    poly = work->polys;
    for (i = 0; i < 4; i++) {
        *pack = *poly;
        *(unsigned short *)pack = 0xE7FF;   // its depth, read by order_render: near the back
        pack++;
        poly++;
    }
    work->frame++;
}

void bg2_die(bg2_work *work)
{
    dg_prim *prim;

    prim = work->prim;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
}

// A 160 by 112 see-through quad at (x, y), its texture place tex's plus (du, dv), w by h.
void bg2_quad(bg2_work *work, dg_texture *tex, POLY_FT4 *p, int du, int dv, int w, int h, int x, int y)
{
    int u;
    int v;

    setPolyFT4(p);
    p->u0 = p->u2 = tex->u + du;
    p->v0 = p->v1 = tex->v + dv;
    u = tex->u;
    v = tex->v;
    p->r0 = 0;
    p->g0 = 0;
    p->b0 = 0;
    p->x0 = p->x2 = x;
    p->y0 = p->y1 = y;
    p->x1 = p->x3 = x + 160;
    p->y2 = p->y3 = y + 112;
    p->u1 = p->u3 = du + u + w;
    p->v2 = p->v3 = dv + v + h;
    p->clut = tex->clut;
    p->tpage = tex->tpage;
    setSemiTrans(p, 1);
}

// Not built: kept as assembly until it matches (open-items.md).
int bg2_init(bg2_work *work, int map)
{
    unsigned char *opt;
    dg_prim *prim;
    POLY_FT4 *pack;
    POLY_FT4 *poly;
    int i;

    GM_CurrentMap = map;
    opt = GCL_GetOption('t');
    if (opt) {
        work->set = parse_int(opt);
    } else {
        work->set = 0;
    }
    prim = prim_make(2066, 4, 0, 0, 0);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    work->prim = prim;                  // used below without a check (open-items.md)
    work->tex_l = text_get(name_code(bg2_tex_l));
    work->tex_r = text_get(name_code(bg2_tex_r));
    bg2_quad(work, work->tex_l, &work->polys[0], 0, 0, 159, 111, -160, -112);
    bg2_quad(work, work->tex_l, &work->polys[1], 0, 112, 159, 111, -160, 0);
    bg2_quad(work, work->tex_r, &work->polys[2], 0, 0, 159, 111, 0, -112);
    bg2_quad(work, work->tex_r, &work->polys[3], 0, 112, 159, 111, 0, 0);
    work->frame = 0;
    pack = (POLY_FT4 *)work->prim->packs[gv_buffer];
    poly = work->polys;
    for (i = 0; i < 4; i++) {
        *pack = *poly++;
        *(unsigned short *)pack = 0xE7FF;
        pack++;
    }
    return 0;
}

void *bg2_new(int name, int map)
{
    bg2_work *work;

    work = actor_new(3, sizeof(bg2_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)bg2_act, (actor_routine)bg2_die, bg2_file);
        if (bg2_init(work, map) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}
