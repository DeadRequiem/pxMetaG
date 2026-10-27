// Items on the ground: placed by the script or dropped, turning where they lie until the player comes over them,
// then added to what the player carries (the weapons' ammunition and the items, in var_link) and named on screen.
#include "sdk.h"
#include "actor.h"
#include "chanl.h"
#include "control.h"
#include "dg.h"
#include "error.h"
#include "gamed.h"
#include "gcl.h"
#include "geom.h"
#include "gte.h"
#include "gvd.h"
#include "light.h"
#include "mem.h"
#include "menuman.h"
#include "object.h"
#include "prim.h"
#include "sound.h"
#include "util.h"
#include "item.h"

extern int GM_GameStatus;               // gamed.c's
extern SVECTOR gamed_player_pos;        // gamed.c's
extern int map_shown;                   // the maps shown (map.c sets it; its file is not known)
extern SVECTOR zero_vector;             // its file is not known (docs/open-items.md)
extern unsigned short item_kinds[];     // each item's kind bits


typedef struct {
    actor head;
    control ctrl;
    gm_object body;
    SVECTOR rot;                        // the one part's turn
    MATRIX light[2];
    int map;
    short spin;                         // the turn each frame
    short timer;                        // frames left, -1 for ever
    short count;                        // frames since the name was shown
    unsigned char state;                // 0 lying, 1 falling, 2 taken
    unsigned char kind;                 // 0 an item, 1 a weapon, 2 a weapon's ammunition
    short id;
    short amount;
    char *name;
    char *shown;                        // the name or the message shown, or 0
    int proc;                           // run when taken: a procedure, or a block's address
    LINE_F4 lines[2];                   // from the item to its name, per buffer
    dg_prim *shadow;
    SVECTOR shadow_verts[4];
} item_work;

// A weapon given if it is not carried (negative), and its ammunition added up to the most it holds.
int item_add_weapon(int weapon, int n)
{
    if (var_link[17 + weapon] < 0) {
        var_link[17 + weapon] = 0;
    }
    if (var_link[17 + weapon] >= var_link[27 + weapon]) {
        return 0;
    }
    var_link[17 + weapon] += n;
    if (var_link[17 + weapon] > var_link[27 + weapon]) {
        var_link[17 + weapon] = var_link[27 + weapon];
    }
    return 1;
}

// Ammunition for a weapon carried: 2 if it is not.
int item_add_ammo(int weapon, int n)
{
    if (var_link[17 + weapon] < 0) {
        return 2;
    }
    if (var_link[17 + weapon] >= var_link[27 + weapon]) {
        return 0;
    }
    var_link[17 + weapon] += n;
    if (var_link[17 + weapon] > var_link[27 + weapon]) {
        var_link[17 + weapon] = var_link[27 + weapon];
    }
    return 1;
}

// Item 255 gives back everything taken; kind bit 0x4000 adds bit n - 1 (the card's levels), 0x2000 a count up
// to the most it holds, otherwise the amount is set.
int item_add(int item, int n)
{
    unsigned short kind;
    short *have;
    int most;

    if (item == 255) {
        item_give_back();
        return 1;
    }
    kind = item_kinds[item];
    if (kind & 0x4000) {
        var_link[37 + item] |= 1 << (n - 1);
    } else if (kind & 0x2000) {
        most = var_link[48 + item];
        have = &var_link[37 + item];
        if (*have >= most) {
            return 0;
        }
        if (*have < 0) {
            *have = 0;
        }
        *have += n;
        if (*have > most) {
            *have = most;
        }
        return 1;
    } else {
        var_link[37 + item] = n;
    }
    return 1;
}

// Everything carried is taken (its top bit set, the amounts kept), and given back.
void item_take_all(void)
{
    int i;

    for (i = 0; i < 24; i++) {
        var_link[37 + i] |= 0x8000;
    }
    for (i = 0; i < 10; i++) {
        var_link[17 + i] |= 0x8000;
    }
}

void item_give_back(void)
{
    int i;

    for (i = 0; i < 24; i++) {
        if (var_link[37 + i] != -1) {
            var_link[37 + i] &= 0x7FFF;
        }
    }
    for (i = 0; i < 10; i++) {
        if (var_link[17 + i] != -1) {
            var_link[17 + i] &= 0x7FFF;
        }
    }
}

// Whether the player stands on the item (its map shown): 1000 up or down, 500 across.
int item_in_reach(item_work *work)
{
    SVECTOR player;
    SVECTOR unused;                     // never used; the original's frame has room for it
    int v;

    if (!(work->map & map_shown)) {
        goto out;                       // one exit with the x test, as the original has
    }
    player = gamed_player_pos;
    v = work->ctrl.pos.vy;
    if (abs(v - player.vy) > 1000) {
        return 0;
    }
    player.vy = v;
    v = work->ctrl.pos.vx;
    if (abs(v - player.vx) > 500) {
out:
        return 0;
    }
    return abs(work->ctrl.pos.vz - player.vz) <= 500;
}

void item_set_shadow(POLY_FT4 *p, dg_texture *tex)
{
    int u0, v0, u1, v1;

    setlen(p, 9);
    setcode(p, 0x2E);
    u0 = tex->u;
    u1 = u0 + tex->w;
    v0 = tex->v;
    v1 = v0 + tex->h;
    p->u0 = u0;
    p->v0 = v0;
    p->u1 = u1;
    p->v1 = v0;
    p->u2 = u0;
    p->v2 = v1;
    p->u3 = u1;
    p->v3 = v1;
    p->tpage = tex->tpage;
    p->clut = tex->clut;
}

// Where a point is on screen, through channel 1's view; 0 if it is behind the eye.
int item_project(DVECTOR *out, SVECTOR *pos)
{
    MATRIX *view;
    long z;

    view = &chanl_channels[1].view;
    gte_SetRotMatrix(view);
    gte_SetTransMatrix(view);
    gte_ldv0(pos);
    gte_rtps();
    gte_stsxy(out);
    gte_stsz(&z);
    return z > 0;
}

void item_act(item_work *work)
{
    DVECTOR sxy;
    SVECTOR pos;
    control *ctrl;
    char *text;
    int got, d;

    GM_CurrentMap = work->map;
    if (work->shown) {
        if (item_project(&sxy, &work->ctrl.pos)) {
            if (work->count < 45) {
                text = work->name;
            } else {
                text = work->shown;
            }
            if (work->count < 16) {
                sxy.vy -= work->count;
            } else {
                sxy.vy -= 16;
            }
            if (work->shown != work->name) {
                menu_text_color(255, 48, 48);
            } else {
                menu_text_color(200, 200, 200);
            }
            menu_text_at(sxy.vx + 160, sxy.vy + 104, 18);
            menu_printf(text);
            menu_text_color(1, 1, 1);
            menu_text_at(sxy.vx + 161, sxy.vy + 105, 18);
            menu_printf(text);
            menu_text_reset();
        }
        if (work->count >= 91) {
            if (work->state == 2) {
                GV_DestroyActor(&work->head);
            } else if (item_in_reach(work)) {
                work->count = 50;
            } else {
                work->shown = 0;
            }
        }
        work->count++;
        if (work->state == 2) {
            return;
        }
    }
    if (work->state == 0 && work->body.objs->on_screen == 0 && work->timer <= 0) {
        return;
    }
    if (work->timer > 0) {
        work->timer--;
        if (work->timer < 90) {
            if (work->timer % 8 < 2) {
                work->body.objs->flags |= 0x80;
            } else {
                work->body.objs->flags &= ~0x80;
            }
        }
        if (work->timer == 0) {
            GV_DestroyActor(&work->head);
            return;
        }
    }
    ctrl = &work->ctrl;
    if (work->spin >= 74) {
        work->spin -= 10;
    }
    work->ctrl.turn.vy = (work->ctrl.turn.vy + work->spin) & 0xFFF;
    if (work->state == 1) {
        if (work->ctrl.level_hit && work->ctrl.step.vy < 0) {
            work->ctrl.step.vy = -work->ctrl.step.vy / 16;
            if (work->ctrl.step.vy < 16) {
                GM_ConfigControlHazard(ctrl, -1, -2, -1);
                work->ctrl.step = zero_vector;
                work->state = 0;
            }
        } else {
            ctrl->step.vy -= 16;
        }
        GM_ActControl(ctrl);
    } else {
        GM_CurrentMap = work->ctrl.map->bits;
        if (work->shown) {
            pos = work->ctrl.pos;
            d = (90 - work->count) * 8;
            if (d > 80) {
                d = 80;
            }
            if (gv_buffer & 1) {
                d = -d;
            }
            pos.vx += d;
            geom_place(&pos, &work->ctrl.turn);
        } else {
            geom_place(&ctrl->pos, &work->ctrl.turn);
        }
    }
    object_act(&work->body);
    DG_GetLightMatrix2(&ctrl->pos, work->light);
    if (item_in_reach(work) && work->state != 1) {
        switch (work->kind) {
        case 0:
            got = item_add(work->id, work->amount);
            break;
        case 1:
            got = item_add_weapon(work->id, work->amount);
            break;
        case 2:
            got = item_add_ammo(work->id, work->amount);
            break;
        }
        switch (got) {
        case 1:
            work->body.objs->flags |= 0x80;
            if (work->shadow) {
                work->shadow->flags |= 0x100;
            }
            work->state = 2;
            work->count = 0;
            work->shown = work->name;
            sound_play_with(0, 63, 22);
            return;
        case 0:
            if (work->shown == 0) {
                work->shown = "FULL";
                work->count = 0;
                sound_play_with(0, 63, 11);
            }
            break;
        case 2:
            if (work->shown == 0) {
                work->shown = "GET WEAPON FIRST";
                work->count = 0;
                sound_play_with(0, 63, 11);
            }
            break;
        }
    }
    if (work->name == 0 || work->shown != 0) {
        return;
    }
    if (!(gamed_flags & 3) || (GM_GameStatus & 0x90000000)) {
        work->count = 0;
        return;
    }
    {
        control *player;
        int dx, dy, dz;

        player = gamed_player_control;
        dx = player->pos.vx - ctrl->pos.vx;
        dx = dx < 0 ? -dx : dx;
        dy = player->pos.vy - ctrl->pos.vy;
        dy = dy < 0 ? -dy : dy;
        dz = player->pos.vz - ctrl->pos.vz;
        dz = dz < 0 ? -dz : dz;

        if (dx >= 2000 || dy >= 2000 || dz >= 2000) {
            return;
        }
    }
    if (work->count++ % 60 < 21) {
        return;
    }
    {
        unsigned long *ot;
        LINE_F4 *line;
        int x, y;

        ot = chanl_channels[2].ot[gv_buffer];
        line = &work->lines[gv_buffer];
        if (!item_project((DVECTOR *)&pos, &ctrl->pos)) {
            return;
        }
        y = pos.vy + 104;
        x = pos.vx + 160;
        if ((unsigned int)(pos.vy + 136) >= 333) {
            return;
        }
        if (y < 32) {
            y = 32;
        }
        if (y > 224) {
            y = 224;
        }
        line->x0 = x;
        line->y0 = y;
        line->x2 = line->x1 = x + 16;
        line->y2 = line->y1 = y - 16;
        line->y3 = y - 23;

        addPrim(ot, line);
        menu_text_color(200, 200, 200);
        menu_text_at(line->x1 + 5, line->y1 - 8, 16);
        menu_printf("%s", work->name);
        menu_text_color(1, 1, 1);
        menu_text_at(line->x1 + 6, line->y1 - 7, 16);
        line->x2 = line->x3 = menu_printf("%s", work->name) + 3;
    }
}

void item_die(item_work *work)
{
    dg_prim *prim;

    control_free(&work->ctrl);
    GM_FreeObject(&work->body);
    prim = work->shadow;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
    if (work->state == 2 && work->proc) {
        if (work->proc < 0) {
            GCL_ExecBlock((unsigned char *)work->proc, 0);
        } else {
            GCL_ExecProc(work->proc, 0);
        }
    }
}

// Whether an item of this kind is made, and what taking it does; kind 4 is only item 13.
int item_check(item_work *work, int kind)
{
    int id;

    id = work->id;
    if (id == 255) {
        return 1;
    }
    work->kind = 0;
    switch (kind) {
    case 2:
    case 3:
        if (id < 10) {
            work->kind = 2;
            return 1;
        }
        return 0;
    case 0:
        if (id < 10) {
            work->kind = 1;
            return 1;
        }
        return 0;
    case 4:
        if (id != 13) {
            return 0;
        }
        break;
    case 1:
    case 5:
        if (id >= 24) {
            return 0;
        }
        break;
    }
    return 1;
}

int item_get_resources(item_work *work, int name, int map)
{
    control *ctrl;
    gm_object *obj;
    unsigned char *opt;
    unsigned char *pos;
    dg_prim *prim;
    dg_texture *tex;
    int kind, height, i;

    ctrl = &work->ctrl;
    GM_CurrentMap = map;
    work->map = map;
    if (InitControl(ctrl, name, map) < 0) {
        return -1;
    }
    GM_ConfigControlHazard(ctrl, -1, -2, -1);
    GM_ConfigControlInterp(ctrl, 0);
    pos = GCL_GetOption('p');
    GM_ConfigControlString(ctrl, pos, GCL_GetOption('d'));
    work->ctrl.step = zero_vector;
    work->ctrl.skip = 3;
    if ((opt = GCL_GetOption('b'))) {
        kind = parse_int(opt);
    } else {
        kind = 0;
    }
    if (!(opt = GCL_GetOption('i'))) {
        printf("NO ID ITEM\n");
        return -1;
    }
    work->id = parse_int(opt);
    if ((opt = GCL_GetOption('n'))) {
        work->amount = parse_int(opt);
    } else {
        work->amount = 1;
    }
    if ((opt = GCL_GetOption('m'))) {
        work->name = parse_string(opt);
    }
    work->shown = 0;
    height = 450;
    if ((opt = GCL_GetOption('h'))) {
        height = parse_int(opt);
    }
    work->proc = 0;
    if (GCL_GetOption('e')) {
        work->proc = parse_int(parse_next());
    } else if (GCL_GetOption('x')) {
        int type, value;

        GCL_GetNextValue(parse_next(), &type, &value);
        if (type != 64) {
            assertion_failed("item.c", 635);
        }
        work->proc = value;
    }
    if (!item_check(work, kind)) {
        return 0;
    }
    if (var_link[1] == 3 && kind == 4 && work->id == 13) {
        return 0;
    }
    mem_clear((char *)&work->rot, 8);
    obj = &work->body;
    object_init(obj, kind + 19807, 877, 0);
    GM_ConfigObjectJoint(obj);
    GM_ConfigObjectLight(obj, work->light);
    GM_ConfigObjectStep(obj, &work->ctrl.step);
    if (GCL_GetOption('v')) {
        work->body.objs->parts[0].ot_offset = -10000;
    }
    for (i = 0; i < 2; i++) {
        setLineF4(&work->lines[i]);
        setRGB0(&work->lines[i], 255, 255, 255);
    }
    if (height >= 0) {
        work->shadow_verts[0].vy = work->shadow_verts[1].vy = work->shadow_verts[2].vy = work->shadow_verts[3].vy =
            ctrl->pos.vy;
        work->shadow_verts[0].vx = work->shadow_verts[2].vx = ctrl->pos.vx + 256;
        work->shadow_verts[0].vz = work->shadow_verts[1].vz = ctrl->pos.vz + 256;
        work->shadow_verts[1].vx = work->shadow_verts[3].vx = ctrl->pos.vx - 256;
        work->shadow_verts[2].vz = work->shadow_verts[3].vz = ctrl->pos.vz - 256;
        ctrl->pos.vy += height;
        prim = prim_make(0x1012, 1, 0, work->shadow_verts, 0);
        if (prim) {
            chanl_queue_prim(prim);
            prim->groups = GM_CurrentMap;
        }
        work->shadow = prim;
        if (!prim) {
            return -1;
        }
        prim->ot_offset = 500;
        tex = text_get(name_code((unsigned char *)"shadow"));
        if (!tex) {
            return -1;
        }
        item_set_shadow((POLY_FT4 *)prim->packs[0], tex);
        item_set_shadow((POLY_FT4 *)prim->packs[1], tex);
        ((POLY_FT4 *)prim->packs[0])->r0 = 80;
        ((POLY_FT4 *)prim->packs[0])->g0 = 80;
        ((POLY_FT4 *)prim->packs[0])->b0 = 80;
        ((POLY_FT4 *)prim->packs[1])->r0 = 80;
        ((POLY_FT4 *)prim->packs[1])->g0 = 80;
        ((POLY_FT4 *)prim->packs[1])->b0 = 80;
    } else {
        work->shadow = 0;
    }
    GM_ActControl(ctrl);
    object_act(obj);
    return 1;
}

// An item the script places (chara 0x8767). One not made returns its actor all the same, already destroyed.
void *item_new(int name, int map, unsigned char *args, int x)
{
    item_work *work;
    int ret;

    work = actor_new(5, sizeof(item_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)item_act, (actor_routine)item_die, "item.c");
        work->state = 0;
        ret = item_get_resources(work, name, map);
        if (ret <= 0) {
            GV_DestroyActor(&work->head);
            return ret == 0 ? work : 0;
        }
        work->timer = -1;
        work->map = map;
        fprintf(1, "Item map = %d\n", map);
        work->spin = 64;
    }
    return work;
}

int item_init_drop(item_work *work, SVECTOR *pos, SVECTOR *step, item_drop_info *info, int map)
{
    control *ctrl;
    gm_object *obj;
    int kind, i;

    kind = info->kind;
    work->id = info->id;
    work->amount = info->amount;
    work->name = info->name;
    work->proc = 0;
    if (!item_check(work, kind)) {
        return -1;
    }
    ctrl = &work->ctrl;
    if (InitControl(ctrl, 23875, map) < 0) {
        return -1;
    }
    GM_ConfigControlHazard(ctrl, 100, 500, 500);
    GM_ConfigControlInterp(ctrl, 0);
    work->ctrl.skip = 3;
    work->ctrl.step = *step;
    work->ctrl.step.vy = 160;
    work->ctrl.pos = *pos;
    obj = &work->body;
    object_init(obj, kind + 19807, 877, 0);
    GM_ConfigObjectJoint(obj);
    GM_ConfigObjectLight(obj, work->light);
    GM_ConfigObjectStep(obj, &work->ctrl.step);
    for (i = 0; i < 2; i++) {
        setLineF4(&work->lines[i]);
        setRGB0(&work->lines[i], 255, 255, 255);
    }
    return 0;
}

// An item dropped (by an enemy, say): thrown up from pos with the step given, gone after info->timer frames.
void *item_drop(SVECTOR *pos, SVECTOR *step, item_drop_info *info)
{
    item_work *work;

    work = actor_new(5, sizeof(item_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)item_act, (actor_routine)item_die, "item.c");
        if (item_init_drop(work, pos, step, info, GM_CurrentMap) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        work->timer = info->timer;
        work->map = GM_CurrentMap;
        work->state = 1;
        work->spin = 512;
        sound_play_with(0, 63, 13);
    }
    return work;
}
