// The box of Snake's items (s03b and s03c): a spinning model with a shadow and, near the player, a blinking label;
// when the player reaches it, it vanishes, 'e' runs and the label rises from it.
#include "sdk.h"
#include "gte.h"
#include "actor.h"
#include "dg.h"
#include "prim.h"
#include "chanl.h"
#include "control.h"
#include "object.h"
#include "light.h"
#include "camera.h"
#include "matrix.h"
#include "sound.h"
#include "menuman.h"
#include "gamed.h"
#include "gcl.h"
#include "util.h"

#define ABS(x) ((x) < 0 ? -(x) : (x))

typedef struct {
    actor head;
    control ctrl;
    gm_object obj;
    MATRIX light[2];
    int taken;                          // frames since it was taken
    int blink;
    LINE_F4 lines[2];                   // per buffer
    dg_prim *shadow;
    SVECTOR shadow_verts[4];
    int proc;
} boxall_work;

extern int gv_buffer;
extern SVECTOR gamed_player_pos;        // gamed.c's
// In each stage's data:
extern char boxall_label_text[];        // "SNAKE'S ITEMS"
extern unsigned char boxall_shadow_texture[];   // "shadow"
extern char boxall_file[];              // "boxall.c"

// Its screen place, and whether it is in front.
int boxall_project(DVECTOR *xy, SVECTOR *pos)
{
    MATRIX *m;
    long z;

    m = &chanl_channels[1].view;
    gte_SetRotMatrix(m);
    gte_SetTransMatrix(m);
    gte_ldv0(pos);
    gte_rtps();
    gte_stsxy(xy);
    gte_stsz(&z);
    return z > 0;
}

// Shown 39 frames in 60, while its point 250 above is on screen: a line from that point up and right to under
// the text, along it and up at its end.
void boxall_label(boxall_work *work)
{
    DVECTOR xy;
    SVECTOR pos;
    unsigned long *ot;
    LINE_F4 *line;
    control *pc;
    int dx;
    int dz;
    int t;
    int buf;
    int x;
    int y;

    if (camera_cam.mode == 0) {
        work->blink = 0;
        return;
    }
    pc = gamed_player_control;
    dx = pc->pos.vx - work->ctrl.pos.vx;
    dx = dx < 0 ? -dx : dx;
    dz = pc->pos.vz - work->ctrl.pos.vz;
    dz = dz < 0 ? -dz : dz;
    if (dx < 2000 && dz < 2000) {
        t = work->blink++;
        if (t % 60 > 20) {
            buf = gv_buffer;
            ot = chanl_channels[2].ot[buf];
            pos = work->ctrl.pos;
            pos.vy += 250;
            line = &work->lines[buf];
            if (boxall_project(&xy, &pos)) {
                y = xy.vy + 104;
                x = xy.vx + 160;
                if ((unsigned int)(xy.vy + 136) < 333) {
                    if (y < 32) {
                        y = 32;
                    }
                    if (y > 224) {
                        y = 224;
                    }
                    line->x2 = line->x1 = x + 16;
                    line->y0 = y;
                    line->y2 = line->y1 = y - 16;
                    line->x0 = x;
                    line->y3 = y - 23;
                    addPrim(ot, line);
                    menu_text_color(200, 200, 200);
                    menu_text_at(line->x1 + 5, line->y1 - 8, 16);
                    menu_printf(boxall_label_text);
                    menu_text_color(1, 1, 1);
                    menu_text_at(line->x1 + 6, line->y1 - 7, 16);
                    line->x2 = line->x3 = menu_printf(boxall_label_text) + 3;
                }
            }
        }
    }
}

// The label rising from it, 16 at most.
void boxall_taken_label(boxall_work *work)
{
    DVECTOR xy;
    MATRIX *m;

    m = &chanl_channels[1].view;
    gte_SetRotMatrix(m);
    gte_SetTransMatrix(m);
    gte_ldv0(&work->ctrl.pos);
    gte_rtps();
    gte_stsxy(&xy);
    if (work->taken < 16) {
        xy.vy -= work->taken;
    } else {
        xy.vy -= 16;
    }
    if (work->taken == 2) {
        sound_play_with(0, 63, 22);
    }
    menu_text_color(255, 255, 255);
    menu_text_at(xy.vx + 160, xy.vy + 104, 18);
    menu_printf(boxall_label_text);
    menu_text_color(1, 1, 1);
    menu_text_at(xy.vx + 161, xy.vy + 105, 18);
    menu_printf(boxall_label_text);
    menu_text_reset();
}

// Within 500 across and 1000 in height of the player.
int boxall_near(boxall_work *work)
{
    SVECTOR d;
    SVECTOR a;
    SVECTOR b;
    int len;
    int dy;

    a = work->ctrl.pos;
    a.vy = 0;
    b = gamed_player_pos;
    b.vy = 0;
    vec_sub(&a, &b, &d);
    len = vec_length(&d);
    dy = ABS(gamed_player_pos.vy - work->ctrl.pos.vy);
    return len < 500 && dy < 1000;
}

void boxall_act(boxall_work *work)
{
    if (work->taken > 0) {
        if (++work->taken < 20) {
            boxall_taken_label(work);
        } else {
            GV_DestroyActor(&work->head);
        }
        return;
    }
    GM_ActControl(&work->ctrl);
    object_act(&work->obj);
    light_get_matrix(&work->ctrl.pos, work->light);
    work->ctrl.turn.vy = (work->ctrl.turn.vy + 64) & 0xFFF;
    boxall_label(work);
    if (boxall_near(work)) {
        work->taken++;
        work->obj.objs->flags |= 0x80;
        GCL_ExecProc(work->proc, 0);
    }
}

void boxall_die(boxall_work *work)
{
    dg_prim *prim;

    control_free(&work->ctrl);
    GM_FreeObject(&work->obj);
    prim = work->shadow;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
}

static __inline__ dg_prim *boxall_get_prim(int flags, int n, int chanl, SVECTOR *v, void *extra)
{
    dg_prim *prim;

    prim = prim_make(flags, n, chanl, v, extra);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    return prim;
}

// A grey "shadow" square, 1000 across, under it.
int boxall_make_shadow(boxall_work *work)
{
    dg_prim *prim;
    dg_texture *tex;
    POLY_FT4 *pack;
    short *m;
    int i;
    int j;

    prim = boxall_get_prim(18, 1, 0, work->shadow_verts, 0);
    if (!prim) {
        return -1;
    }
    prim->ot_offset = 250;
    tex = text_get(name_code(boxall_shadow_texture));
    if (!tex) {
        return -1;
    }
    for (i = 0; i < 2; i++) {
        pack = (POLY_FT4 *)prim->packs[i];
        setPolyFT4(pack);
        setSemiTrans(pack, 1);
        setRGB0(pack, 72, 72, 72);
        {
            int u;
            int v;
            int w;
            int h;

            u = tex->u;
            w = tex->w;
            v = tex->v;
            h = tex->h;
            pack->u0 = u;
            pack->v0 = v;
            pack->u1 = u + w;
            pack->v1 = v;
            pack->u2 = u;
            pack->v2 = v + h;
            pack->u3 = u + w;
            pack->v3 = v + h;
            pack->tpage = tex->tpage;
            pack->clut = tex->clut;
        }
    }
    work->shadow_verts[0].vx = -500;
    work->shadow_verts[0].vy = 0;
    work->shadow_verts[0].vz = -500;
    work->shadow_verts[1].vx = 500;
    work->shadow_verts[1].vy = 0;
    work->shadow_verts[1].vz = -500;
    work->shadow_verts[2].vx = -500;
    work->shadow_verts[2].vy = 0;
    work->shadow_verts[2].vz = 500;
    work->shadow_verts[3].vx = 500;
    work->shadow_verts[3].vy = 0;
    work->shadow_verts[3].vz = 500;
    for (i = 0; i < 3; i++) {
        for (j = 0; j < 3; j++) {
            m = &prim->world.m[i][j];
            if (i == j) {
                *m = 4096;
            } else {
                *m = 0;
            }
        }
    }
    prim->world.t[0] = work->ctrl.pos.vx;
    prim->world.t[1] = work->ctrl.pos.vy;
    prim->world.t[2] = work->ctrl.pos.vz;
    prim->world.t[1] = 0;
    work->shadow = prim;
    return 0;
}

// 'p' and 'd' the place and turn, 'm' the model and 'e' the procedure run when it is taken (both needed).
int boxall_init(boxall_work *work, int name, int map)
{
    control *ctrl;
    unsigned char *pos;
    int model;
    int i;

    ctrl = &work->ctrl;
    if (InitControl(ctrl, name, map) < 0) {
        return -1;
    }
    pos = GCL_GetOption('p');
    GM_ConfigControlString(ctrl, pos, GCL_GetOption('d'));
    GM_ConfigControlHazard(ctrl, 500, -2, -2);
    model = parse_int(GCL_GetOption('m'));
    work->proc = parse_int(GCL_GetOption('e'));
    object_init(&work->obj, model & 0xFFFF, 109, 0);
    GM_ConfigObjectLight(&work->obj, work->light);
    work->taken = 0;
    work->blink = 0;
    for (i = 0; i < 2; i++) {
        setlen(&work->lines[i], 6);
        setcode(&work->lines[i], 0x4C);
        work->lines[i].pad = 0x55555555;
        setRGB0(&work->lines[i], 255, 255, 255);
    }
    if (boxall_make_shadow(work) < 0) {
        return -1;
    }
    return 0;
}

void *boxall_new(int name, int map)
{
    boxall_work *work;

    work = actor_new(5, sizeof(boxall_work));
    if (!work) {
        return 0;
    }
    actor_set_routines(&work->head, (actor_routine)boxall_act, (actor_routine)boxall_die, boxall_file);
    if (boxall_init(work, name, map) < 0) {
        GV_DestroyActor(&work->head);
        return 0;
    }
    return work;
}
