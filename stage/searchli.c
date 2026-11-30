// Searchlight (d01a, s01a, vr10): sweeps 'x' either side of its turn with its beam (lit_mdl.c), casting the player's
// shadow while the player is in its view; a player seen in its narrower cone calls the alert (command.c).
#include "sdk.h"
#include "actor.h"
#include "pad.h"
#include "dg.h"
#include "prim.h"
#include "chanl.h"
#include "object.h"
#include "control.h"
#include "light.h"
#include "geom.h"
#include "display.h"
#include "approach.h"
#include "menuman.h"
#include "gamed.h"
#include "gcl.h"
#include "util.h"
#include "command.h"
#include "stagegeom.h"
#include "lzrglow.h"
#include "lit_mdl.h"
#include "gte.h"

// The player's shadow it casts.
typedef struct {
    SVECTOR rot;
    SVECTOR corners[4];                 // corners[0] moved out with the beam's slant: the shadow's length
    SVECTOR verts[36];                  // 3 x 3 squares between the corners (searchli_grid)
    SVECTOR pos;
    char unknown_150[8];
    dg_prim *prim;
    dg_texture *tex;
} searchli_shadow;

typedef struct {
    actor head;
    control ctrl;
    char unknown_9C[96];
    searchli_shadow shadow;
    char unknown_25C[4];
    SVECTOR base;                       // the turn it sweeps about ('d'), pitch 1000 at most
    short range;                        // 'w' (0), 4000 at most (not read by this file)
    short sweep;                        // 'x' (0): how far it sweeps, 1024 at most; 't''s third replaces it
    short height;                       // 'h' (0): the floor it lights, 30000 at most
    short id;                           // 'i' (0): its bit in player_shadow_off, id + 1
    short size;                         // 'a' (300): the cone it sees the player in, as an angle
    short spread;                       // 'l' (0) + size: the beam's and its view's, as an angle
    short pitch_min;                    // 't' (280, 330, 512, 4)
    short pitch_max;
    short yaw_range;
    short speed;
    short interp;                       // 48
    short pad;
    int debug;                          // 'z' (0): 1 to 3, while the second pad holds 0x80, it moves or sizes
                                        // it by that pad (0x10 the next); 0 thinks
    SVECTOR seen_pos;                   // the player's place when first seen, while gamed_flags has 0x1000
    int seen_dir;                       // and the player's turn
    int seen;                           // 1 while the player is in the light
    int mode;                           // 0 watching, 1 the alert, 2 the evasion
    char unknown_298[4];
    int state;                          // 2 and 3 sweeping, 1 the alarm, 4 following, 0 waiting, 5 looking
                                        // about, 6 turning back
    unsigned int timer;
    int lit;                            // 1 while the player is within size / 2 of its aim
    int angle;                          // from its aim to the player
    int dist;                           // to the player (not read by this file)
    int f2B0;                           // 100000 (not read by this file)
    int in_view;                        // 1 while the player is within spread / 2 of its aim
    char unknown_2B8[8];
    void *beam;                         // lit_mdl.c's
    MATRIX m;                           // its turn each frame; the beam follows it
} searchli_work;

extern int map_shown;
extern SVECTOR gamed_player_pos;
extern gm_object *player_object;
extern int player_shadow_off;
extern SVECTOR zero_vector;
// In each stage's data:
extern SVECTOR searchli_light_offset;   // 0, 0, -512
extern char searchli_rot_help[];        // "UD:ROT.X  LR:ROT.Y" and a new line
extern char searchli_pos_help[];        // "UD:POS.X  LR:POS.Z" and a new line
extern char searchli_size_help[];       // "UD:POS.Y  LR:ANGLE" and a new line
extern char searchli_rot_text[];        // "ROT:%7d %7d %7d" and a new line
extern char searchli_pos_text[];        // "POS:%7d %7d %7d" and a new line
extern char searchli_size_text[];       // "ANGLE:%4d " and a new line
extern SVECTOR searchli_look;           // 0, 0, 3000
extern unsigned char searchli_zero[];   // "0"
extern unsigned char searchli_texture[]; // "shadow"
extern char searchli_file[];            // "searchli.c"

void searchli_act(searchli_work *work);
void searchli_die(searchli_work *work);

// The colour of each buffer's first packet only.
void searchli_shade(dg_prim *prim, dg_texture *tex, int r, int g, int b)
{
    POLY_FT4 *pack;

    pack = (POLY_FT4 *)prim->packs[0];
    pack->r0 = r;
    pack->g0 = g;
    pack->b0 = b;
    pack = (POLY_FT4 *)prim->packs[1];
    pack->r0 = r;
    pack->g0 = g;
    pack->b0 = b;
}

// rot faces from a towards b (vx and vy), vx 0 to 4095.
void searchli_face(SVECTOR *a, SVECTOR *b, SVECTOR *rot)
{
    SVECTOR d;
    int y;

    vec_sub(b, a, &d);
    rot->vy = ratan2(d.vx, d.vz) & 0xFFF;
    y = d.vy;
    d.vy = 0;
    rot->vx = (ratan2(vec_length(&d), y) & 0xFFF) - 1024;
    if (rot->vx < 0) {
        rot->vx += 4096;
    }
}

// Whether it sees the player: lit, and in the maps shown. While gamed_flags has 0x1000, outside the alert, a
// player just seen, or still at the place and turn first seen, is answered 0.
int searchli_sees(searchli_work *work)
{
    if (!(work->ctrl.map->bits & map_shown) || !work->lit) {
        work->seen = 0;
        return 0;
    }
    if (command_alert_phase != 1 && (gamed_flags & 0x1000)) {
        if (!work->seen) {
            work->seen_pos = gamed_player_pos;
            work->seen_dir = control_list[0]->rot.vy;
            work->seen = 1;
            return 0;
        }
        if (vec_distance(&work->seen_pos, &gamed_player_pos) < 50 && work->seen_dir == control_list[0]->rot.vy) {
            work->seen = 1;
            return 0;
        }
    }
    work->seen = 1;
    return 1;
}

// rot's pitch kept within the 't' limits, its yaw within yaw_range of base's.
void searchli_clamp(SVECTOR *base, SVECTOR *rot, searchli_work *work)
{
    int d;

    if (rot->vx > work->pitch_max) {
        rot->vx = work->pitch_max;
    } else if (rot->vx < work->pitch_min) {
        rot->vx = work->pitch_min;
    }
    d = angle_diff_signed(base->vy, rot->vy);
    if (d > work->yaw_range) {
        rot->vy = (base->vy + work->yaw_range) & 0xFFF;
    } else if (d < -work->yaw_range) {
        rot->vy = (base->vy - work->yaw_range) & 0xFFF;
    }
}

void searchli_follow(searchli_work *work)
{
    SVECTOR at;

    at = gamed_player_pos;
    at.vy = work->height;
    searchli_face(&work->ctrl.pos, &at, &work->ctrl.turn);
    searchli_clamp(&work->base, &work->ctrl.turn, work);
}

// Follows the player; the alarm on the first frame. 1 after 15 frames.
int searchli_alarm(searchli_work *work)
{
    SVECTOR at;

    at = gamed_player_pos;
    at.vy = work->height;
    searchli_face(&work->ctrl.pos, &at, &work->ctrl.turn);
    searchli_clamp(&work->base, &work->ctrl.turn, work);
    if (work->timer == 0) {
        command_alarm(&work->ctrl.pos, 64);
        command_vibrate_time = 10;
    }
    if (work->timer >= 15) {
        return 1;
    }
    work->timer++;
    return 0;
}

// After 60 frames, turns speed a frame; 1 on reaching sweep from base.
int searchli_sweep_pos(searchli_work *work)
{
    if (work->timer > 60) {
        work->ctrl.turn.vy = (work->ctrl.turn.vy + work->speed) & 0xFFF;
        if (angle_dist(work->base.vy, work->ctrl.turn.vy) > work->sweep) {
            work->ctrl.turn.vy = work->base.vy + work->sweep;
            return 1;
        }
    }
    work->timer++;
    return 0;
}

int searchli_sweep_neg(searchli_work *work)
{
    if (work->timer > 60) {
        work->ctrl.turn.vy = (work->ctrl.turn.vy - work->speed) & 0xFFF;
        if (angle_dist(work->base.vy, work->ctrl.turn.vy) > work->sweep) {
            work->ctrl.turn.vy = work->base.vy - work->sweep;
            return 1;
        }
    }
    work->timer++;
    return 0;
}

// Every 64 frames or so, a new turn at random within the limits.
void searchli_look_about(searchli_work *work)
{
    int t;
    int r;
    int p;

    if (!(work->timer & 63)) {
        work->timer += rand_below(16);
        work->ctrl.interp = work->interp;
        t = work->base.vy - work->yaw_range + ((rand() * work->yaw_range * 2) >> 15);
        work->ctrl.turn.vy = t & 0xFFF;
        r = rand();
        p = work->pitch_max;
        p = (r * p) >> 15;
        work->ctrl.turn.vx = p;
        searchli_clamp(&work->base, &work->ctrl.turn, work);
    }
    work->timer++;
}

// Back towards base by 8 a frame; 1 once there after 96 frames.
int searchli_go_home(searchli_work *work)
{
    SVECTOR *turn;
    SVECTOR *base;
    int d;

    turn = &work->ctrl.turn;
    base = &work->base;
    d = angle_diff_signed(base->vy, turn->vy);
    if (d < -10) {
        turn->vy += 8;
    } else if (d < 10) {
        turn->vy = base->vy;
    } else {
        turn->vy -= 8;
    }
    turn->vy &= 0xFFF;
    d = angle_diff_signed(base->vx, turn->vx);
    if (d < -10) {
        turn->vx += 8;
    } else if (d < 10) {
        turn->vx = base->vx;
    } else {
        turn->vx -= 8;
    }
    turn->vx &= 0xFFF;
    if (turn->vx == base->vx && turn->vy == base->vy && work->timer > 96) {
        return 1;
    }
    work->timer++;
    return 0;
}

// States 2 and 3 sweep, 1 the alarm, 4 following.
void searchli_mode_watch(searchli_work *work)
{
    switch (work->state) {
    case 2:
        if (searchli_sweep_pos(work)) {
            work->state = 3;
            work->timer = 0;
        }
        searchli_clamp(&work->ctrl.turn, &work->ctrl.turn, work);
        if (searchli_sees(work)) {
            work->state = 1;
            work->timer = 0;
        }
        break;
    case 3:
        if (searchli_sweep_neg(work)) {
            work->state = 2;
            work->timer = 0;
        }
        searchli_clamp(&work->ctrl.turn, &work->ctrl.turn, work);
        if (searchli_sees(work)) {
            work->state = 1;
            work->timer = 0;
        }
        break;
    case 4:
        searchli_follow(work);
        break;
    case 1:
        if (searchli_alarm(work)) {
            command_set_level_floor(255);
            command_target_player();
            work->mode = 1;
            work->state = 4;
            work->timer = 0;
        }
        break;
    }
    if (command_alert_phase == 1) {
        work->mode = 1;
        if (command.target_seen == 1) {
            work->state = 4;
        } else {
            work->state = 0;
        }
        work->timer = 0;
    }
}

void searchli_mode_alert(searchli_work *work)
{
    switch (work->state) {
    case 4:
        searchli_follow(work);
        if (searchli_sees(work)) {
            command_set_level_floor(255);
            command_target_player();
        }
        break;
    case 0:
        if (searchli_sees(work)) {
            work->state = 4;
        }
        break;
    }
    if (command_alert_phase != 1) {
        work->mode = 2;
        work->state = 5;
        work->timer = 0;
    }
}

void searchli_mode_evasion(searchli_work *work)
{
    switch (work->state) {
    case 5:
        searchli_look_about(work);
        if (command_alert_phase == 0) {
            work->state = 6;
            work->timer = 0;
        }
        break;
    case 6:
        if (searchli_go_home(work)) {
            work->mode = 0;
            work->state = 2;
            work->timer = 0;
        }
        break;
    }
    if (searchli_sees(work)) {
        command_set_level_floor(255);
        command_target_player();
        command_alarm(&work->ctrl.pos, 64);
        command_vibrate_time = 10;
        work->mode = 1;
        work->state = 4;
        work->timer = 0;
    } else if (command_alert_phase == 1) {
        work->mode = 1;
        work->state = 4;
        work->timer = 0;
    }
}

void searchli_think(searchli_work *work)
{
    switch (work->mode) {
    case 0:
        searchli_mode_watch(work);
        break;
    case 1:
        searchli_mode_alert(work);
        break;
    case 2:
        searchli_mode_evasion(work);
        break;
    }
}

// The four corners into an n x n grid of squares (out: 4 points each), spaced by the GTE in the scratchpad.
void searchli_grid(SVECTOR *corners, SVECTOR *out, int n)
{
    SVECTOR *grid;
    SVECTOR *p;
    SVECTOR *q;
    int w;
    int w1;
    int nn;
    int step;
    int t;
    int i;
    int j;

    grid = (SVECTOR *)0x1F800000;
    w = n + 1;
    nn = w * w;
    grid[0] = corners[0];
    grid[w - 1] = corners[1];
    step = 4096 / n;
    grid[nn - w] = corners[2];
    grid[nn - 1] = corners[3];
    p = grid;
    for (i = 2; i > 0; i--) {
        q = &p[w - 1];
        gte_ldfc_xz(q);
        q = p;
        t = step;
        for (j = n - 1; j > 0; j--) {
            gte_ldir_xz(p);
            gte_lddp(t);
            t += step;
            q++;
            gte_intpl_b();
            gte_stir_xz(q);
        }
        p = &grid[nn - w];
    }
    p = grid;
    for (i = w; i > 0; i--) {
        q = &p[nn - w];
        gte_ldfc_xz(q);
        q = p;
        t = step;
        for (j = n - 1; j > 0; j--) {
            gte_ldir_xz(p);
            gte_lddp(t);
            t += step;
            q += w;
            gte_intpl_b();
            gte_stir_xz(q);
        }
        p++;
    }
    w1 = w + 1;
    p = grid;
    for (i = n; i > 0; i--) {
        for (j = n; j > 0; j--) {
            out[0] = p[0];
            out[1] = p[1];
            out[2] = p[w];
            out[3] = p[w1];
            out += 4;
            p++;
        }
        p++;
    }
}

void searchli_set(SVECTOR *v, int x, int y, int z)
{
    v->vx = x;
    v->vy = y;
    v->vz = z;
}

// The player's shadow (only for the player, chara 0x21CA), set on the floor away from the light and longer as the
// beam slants, in place of the player's own, and a light on the player; out of its view, the player's own again.
// Not built: kept as assembly until it matches (open-items.md).
void searchli_cast_shadow(searchli_work *work)
{
    searchli_shadow *shadow;
    SVECTOR *rot;
    SVECTOR *pos;
    SVECTOR at;
    VECTOR local;
    VECTOR sq;
    SVECTOR light;
    SVECTOR turn;
    int h;
    int dx;
    int dz;
    int dy;
    int lx;
    int ly;
    int lz;
    int a;
    int k;
    int c;
    int t_size;
    int t_angle;
    int t_aim;
    int t;

    shadow = &work->shadow;
    pos = &shadow->pos;
    rot = &shadow->rot;
    if (control_list[0]->name != 0x21CA) {
        return;
    }
    h = player_object->objs->parts[6].world.t[1] - work->height;
    if (h < 300) {
        h = 10;
    } else if (h > 1000) {
        h += 300;
    }
    if (work->in_view || h < 0) {
        if (work->angle < work->spread / 4) {
            c = 78;
        } else {
            c = (work->angle - work->spread / 4) * 78 / (work->spread / 4);
        }
        searchli_shade(work->shadow.prim, work->shadow.tex, c, c, c);
        work->shadow.prim->flags &= ~0x100;
        player_shadow_off |= 1 << (work->id + 1);
    } else {
        work->shadow.prim->flags |= 0x100;
        player_shadow_off &= ~(1 << (work->id + 1));
        return;
    }
    dx = gamed_player_pos.vx - work->ctrl.pos.vx;
    dz = gamed_player_pos.vz - work->ctrl.pos.vz;
    dy = player_object->objs->parts[6].world.t[1] - work->ctrl.pos.vy;
    a = ratan2(dy, SquareRoot0(dx * dx + dz * dz)) + 1024;
    if ((a & 0x7FF) != 1024) {
        k = h * rsin(a) / rcos(a);
    } else {
        k = h * rsin(a);
    }
    rot->vy = ratan2(dx, dz);
    at = gamed_player_pos;
    at.vy = player_object->objs->parts[6].world.t[1];
    stagegeom_to_local(&work->m, &at, &local);
    local.vx >>= 2;
    local.vy >>= 2;
    local.vz >>= 2;
    Square0(&local, &sq);
    t_aim = ratan2(SquareRoot0(sq.vx + sq.vy), local.vz) & 0xFFF;
    if (work->spread / 2 < t_aim) {
        t_size = rsin(work->spread / 2) * 4096 / rcos(work->spread / 2);
        t_angle = rsin(work->angle) * 4096 / rcos(work->angle);
        t = rsin(t_aim) * 4096 / rcos(t_aim) - t_angle;
        if (t != 0) {
            k = k * (t_size - t_angle) / t;
        } else {
            k = 0;
        }
    }
    searchli_set(&shadow->corners[0], -200 - k, 0, -200 - k);
    *pos = gamed_player_pos;
    pos->vy = h;
    rot->vy = (rot->vy + 1536) & 0xFFF;
    pos->vy = work->height + 10;
    searchli_grid(shadow->corners, shadow->verts, 3);
    geom_place(pos, rot);
    geom_read_matrix_2(&shadow->prim->world);
    light = searchli_light_offset;
    lx = gamed_player_pos.vx - work->ctrl.pos.vx;
    lz = gamed_player_pos.vz - work->ctrl.pos.vz;
    ly = gamed_player_pos.vy - work->ctrl.pos.vy;
    turn.vx = ratan2(ly, SquareRoot0(lx * lx + lz * lz)) + 1024;
    turn.vy = work->ctrl.rot.vy;
    turn.vz = 0;
    geom_place(&gamed_player_control->pos, &turn);
    geom_transform(&light, &light, 1);
    light_add(&light, 1024, 2000);
}

void searchli_act(searchli_work *work)
{
    SVECTOR at;
    VECTOR local;
    VECTOR sq;
    SVECTOR look;
    int angle;
    int buttons;

    GM_ActControl(&work->ctrl);
    geom_place(&work->ctrl.pos, &work->ctrl.rot);
    ReadRotMatrix(&work->m);
    if (var_link[15] == 10) {
        work->lit = 0;
        work->in_view = 0;
    } else {
        at.vx = gamed_player_pos.vx;
        at.vz = gamed_player_pos.vz;
        at.vy = work->height;
        stagegeom_to_local(&work->m, &at, &local);
        local.vx >>= 2;
        local.vy >>= 2;
        local.vz >>= 2;
        Square0(&local, &sq);
        angle = ratan2(SquareRoot0(sq.vx + sq.vy), local.vz) & 0xFFF;
        work->angle = angle;
        work->dist = SquareRoot0(sq.vx + sq.vy + sq.vz);
        if (work->size / 2 < angle) {
            work->lit = 0;
        } else {
            work->lit = 1;
        }
        if (angle < work->spread / 2) {
            work->in_view = 1;
        } else {
            work->in_view = 0;
        }
    }
    if (work->debug && (pads[1].status & 0x80)) {
        buttons = pads[1].status;
        if (pads[1].press & 0x10) {
            if (++work->debug >= 4) {
                work->debug = 1;
            }
        }
        menu_text_at(8, 180, 0);
        switch (work->debug - 1) {
        case 0:
            menu_printf(searchli_rot_help);
            if (buttons & 0x1000) {
                work->ctrl.turn.vx -= 5;
            }
            if (buttons & 0x4000) {
                work->ctrl.turn.vx += 5;
            }
            if (buttons & 0x8000) {
                work->ctrl.turn.vy += 5;
            }
            if (buttons & 0x2000) {
                work->ctrl.turn.vy -= 5;
            }
            break;
        case 1:
            menu_printf(searchli_pos_help);
            if (buttons & 0x1000) {
                work->ctrl.pos.vz -= 20;
            }
            if (buttons & 0x4000) {
                work->ctrl.pos.vz += 20;
            }
            if (buttons & 0x8000) {
                work->ctrl.pos.vx -= 20;
            }
            if (buttons & 0x2000) {
                work->ctrl.pos.vx += 20;
            }
            break;
        case 2:
            menu_printf(searchli_size_help);
            if (buttons & 0x1000) {
                work->ctrl.pos.vy += 20;
            }
            if (buttons & 0x4000) {
                work->ctrl.pos.vy -= 20;
            }
            if (buttons & 0x8000) {
                work->size = approach_step(work->size, 0, 5);
            }
            if (buttons & 0x2000) {
                work->size = approach_step(work->size, 512, 5);
            }
            break;
        }
        menu_printf(searchli_rot_text, work->ctrl.turn.vx, work->ctrl.turn.vy, work->ctrl.turn.vz);
        menu_printf(searchli_pos_text, work->ctrl.pos.vx, work->ctrl.pos.vy, work->ctrl.pos.vz);
        menu_printf(searchli_size_text, work->size);
        lit_mdl_set_size(work->beam, work->size);
        if (buttons & 1) {
            look = searchli_look;
            geom_place(&work->ctrl.pos, &work->ctrl.turn);
            geom_transform(&look, &look, 1);
            display_look_at(&chanl_channels[1], &work->ctrl.pos, &look, 320);
        } else {
            lzrglow_at(&work->ctrl.pos, 2);
        }
        searchli_cast_shadow(work);
    } else {
        searchli_cast_shadow(work);
        if (!work->debug) {
            searchli_think(work);
        }
    }
}

int searchli_options(searchli_work *work, int name, int map)
{
    unsigned char *opt;

    opt = GCL_GetOption('i');
    if (!opt) {
        opt = searchli_zero;
    }
    work->id = parse_int(opt);
    opt = GCL_GetOption('w');
    if (!opt) {
        opt = searchli_zero;
    }
    work->range = parse_int(opt);
    if (work->range > 4000) {
        work->range = 4000;
    }
    opt = GCL_GetOption('x');
    if (!opt) {
        opt = searchli_zero;
    }
    work->sweep = parse_int(opt);
    if (work->sweep > 1024) {
        work->sweep = 1024;
    }
    opt = GCL_GetOption('h');
    if (!opt) {
        opt = searchli_zero;
    }
    work->height = parse_int(opt);
    if (work->height > 30000) {
        work->height = 30000;
    }
    work->ctrl.pos.vx = work->ctrl.pos.vx;
    work->ctrl.pos.vy = work->ctrl.pos.vy;
    work->ctrl.pos.vz = work->ctrl.pos.vz;
    work->base = work->ctrl.rot;
    if (work->base.vx > 1000) {
        work->base.vx = 1000;
    }
    work->size = 300;
    if (GCL_GetOption('a')) {
        work->size = parse_int(parse_next());
    }
    if (GCL_GetOption('l')) {
        work->spread = parse_int(parse_next());
    }
    work->spread += work->size;
    if (GCL_GetOption('t')) {
        work->pitch_min = parse_int(parse_next());
        work->pitch_max = parse_int(parse_next());
        work->sweep = work->yaw_range = parse_int(parse_next());
        work->speed = parse_int(parse_next());
    } else {
        work->pitch_min = 280;
        work->pitch_max = 330;
        work->yaw_range = 512;
        work->speed = 4;
    }
    work->interp = 48;
    if (GCL_GetOption('z')) {
        work->debug = parse_int(parse_next());
    }
    work->mode = 0;
    work->state = 2;
    work->timer = 0;
    work->f2B0 = 100000;
    return 0;
}

// n x n packets over the texture, each its own part when abr < 4 (semi-transparent, that mode), else the whole.
void searchli_packs(POLY_FT4 *pack, dg_texture *tex, int abr, int r, int g, int b, int n)
{
    int i;
    int j;
    int rows;
    int cols;
    int u0;
    int u1;
    int v0;
    int v1;
    int u;
    int v;
    int w;
    int h;

    rows = n;
    cols = n;
    for (i = 0; i < rows; i++) {
        for (j = 0; j < cols; j++) {
            setPolyFT4(pack);
            setRGB0(pack, r, g, b);
            if (abr < 4) {
                setSemiTrans(pack, 1);
                u0 = tex->u + (tex->w + 1) * j / cols;
                u1 = tex->u + (tex->w + 1) * (j + 1) / cols - 1;
                pack->u0 = pack->u2 = u0;
                pack->u1 = pack->u3 = u1;
                v0 = tex->v + (tex->h + 1) * i / rows;
                v1 = tex->v + (tex->h + 1) * (i + 1) / rows - 1;
                pack->v0 = pack->v1 = v0;
                pack->v2 = pack->v3 = v1;
                pack->tpage = tex->tpage;
                pack->clut = tex->clut;
                pack->tpage = (pack->tpage & 0xFF9F) | (abr << 5);
            } else {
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
            pack++;
        }
    }
}

static __inline__ dg_prim *searchli_get_prim(int flags, int n, int chanl, SVECTOR *v, void *extra)
{
    dg_prim *prim;

    prim = prim_make(flags, n, chanl, v, extra);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    return prim;
}

int searchli_shadow_init(searchli_work *work)
{
    dg_prim *prim;
    dg_texture *tex;

    searchli_set(&work->shadow.pos, 0, 0, 0);
    searchli_set(&work->shadow.rot, 0, 0, 0);
    searchli_set(&work->shadow.corners[0], -200, 0, -200);
    searchli_set(&work->shadow.corners[1], 200, 0, -200);
    searchli_set(&work->shadow.corners[2], -200, 0, 200);
    searchli_set(&work->shadow.corners[3], 200, 0, 200);
    prim = searchli_get_prim(18, 9, 0, work->shadow.verts, 0);
    work->shadow.prim = prim;
    if (!prim) {
        return -1;
    }
    prim->ot_offset = 600;
    tex = text_get(name_code(searchli_texture));
    work->shadow.tex = tex;
    if (!tex) {
        return -1;
    }
    searchli_packs((POLY_FT4 *)prim->packs[0], tex, 2, 78, 78, 78, 3);
    searchli_packs((POLY_FT4 *)prim->packs[1], tex, 2, 78, 78, 78, 3);
    return 0;
}

int searchli_init(searchli_work *work, int name, int map)
{
    control *ctrl;

    ctrl = &work->ctrl;
    if (InitControl(ctrl, name, map) < 0) {
        return -1;
    }
    GM_ConfigControlString(ctrl, GCL_GetOption('p'), GCL_GetOption('d'));
    GM_ConfigControlAttribute(ctrl, 0);
    GM_ConfigControlHazard(ctrl, -1, -2, -1);
    ctrl->step = zero_vector;
    searchli_shadow_init(work);
    return 0;
}

void searchli_die(searchli_work *work)
{
    dg_prim *prim;

    control_free(&work->ctrl);
    prim = work->shadow.prim;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
}

void *searchli_new(int name, int map)
{
    searchli_work *work;

    work = (searchli_work *)actor_new(4, sizeof(searchli_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)searchli_act, (actor_routine)searchli_die, searchli_file);
        if (searchli_init(work, name, map) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        searchli_options(work, name, map);
        work->m = prim_identity;
        work->beam = lit_mdl_new(&work->m, work->height, work->spread, 500);
    }
    return work;
}
