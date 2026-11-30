// Vulcan Raven's think code (s15a and s15c): his way round the 4 by 4 grid of cells among the containers, by their
// doors (dyncon.c's), his aim at the player or a missile, his gun and its sounds.
#include "sdk.h"
#include "actor.h"
#include "pad.h"
#include "dg.h"
#include "control.h"
#include "object.h"
#include "target.h"
#include "line.h"
#include "light.h"
#include "geom.h"
#include "blood.h"
#include "bullet.h"
#include "sound.h"
#include "rmissile.h"
#include "amissile.h"
#include "gamed.h"
#include "gcl.h"
#include "util.h"
#include "mark.h"
#include "valcan.h"

#define ABS(x) ((x) >= 0 ? (x) : -(x))

extern int gv_frame_count;
extern int GM_GameStatus;
extern int gamed_alert_phase;
extern SVECTOR zero_vector;
extern SVECTOR gamed_player_pos;
extern int dyncon_door_stage[4];        // dyncon.c's: each container door's stage, 0 while shut
int GM_ConfigMotionAdjust(gm_object *obj, SVECTOR *adjust);
int mts_get_vbl_count(void);
// In each stage's data:
extern SVECTOR valthnk_muzzle;          // (10, -2500, -70) from his gun's part
extern SVECTOR valthnk_blood_offset;    // (0, 0, 100)
extern SVECTOR valthnk_blood_turn;      // (-1024, 0, 0) at first

// The turn from a towards b.
void valthnk_face(SVECTOR *a, SVECTOR *b, SVECTOR *rot)
{
    SVECTOR d;
    int y;

    vec_sub(b, a, &d);
    rot->vy = ratan2(d.vx, d.vz) & 0xFFF;
    y = d.vy;
    d.vy = 0;
    rot->vx = (ratan2(vec_length(&d), y) & 0xFFF) - 1024;
    rot->vz = 0;
}

void valthnk_clear(valcan_work *work, int n)
{
    SVECTOR *p;
    int i;

    p = work->adjust;
    work->f690 = 0;
    for (i = 0; i < n; i++, p++) {
        *p = zero_vector;
    }
}

// What he aims at: the Nikita's missile while it is steered, else a Stinger missile in flight, else the player.
void valthnk_target(valcan_work *work)
{
    if (rmissile.guided == 1) {
        work->aim = rmissile.pos;
    } else {
        work->f82C = 0;
        if (amissile_flying == 1) {
            work->aim = amissile_pos;
        } else {
            work->f838 = 0;
            work->aim = gamed_player_pos;
        }
    }
}

// The cell he is in.
void valthnk_find_cell(valcan_work *work)
{
    valcan_cell c;
    valcan_cell h;

    h.x = (work->cells[1][0].x - work->cells[0][0].x) / 2;
    h.z = (work->cells[0][1].z - work->cells[0][0].z) / 2;
    for (c.x = 0; c.x < 4; c.x++) {
        if (work->ctrl.pos.vx < work->cells[c.x][0].x + h.x) {
            break;
        }
    }
    for (c.z = 0; c.z < 4; c.z++) {
        if (work->ctrl.pos.vz < work->cells[0][c.z].z + h.z) {
            break;
        }
    }
    work->cell_now.x = c.x;
    work->cell_now.z = c.z;
}

// His gun's sway, over 192 frames.
void valthnk_sway(valcan_work *work)
{
    if (work->f690 < 48) {
        work->adjust[6].vy += 8;
    } else if (work->f690 < 144) {
        work->adjust[6].vy -= 8;
    } else if (work->f690 < 192) {
        work->adjust[6].vy += 8;
    }
    if (++work->f690 >= 192) {
        work->f690 = 0;
    }
}

// 2 or 3 by the parities of a direction (0 and 1 swapped) and b.
int valthnk_side(int a, int b)
{
    if (a < 2) {
        a = 1 - a;
    }
    a = 1 - (a % 2) * 2;
    b = 1 - (b % 2) * 2;
    return (a * b + 1) / 2 + 2;
}

// A shot made at the player's place, turned as from him to the player.
void valthnk_shoot(valcan_work *work)
{
    MATRIX m;
    SVECTOR rot;

    valthnk_face(&work->ctrl.pos, &gamed_player_pos, &rot);
    geom_place(&gamed_player_pos, &rot);
    ReadRotMatrix(&m);
    bullet_new_full(2048, &m, 2, 0, 0, 30, 90, 30000, 100);
}

// Which way to turn at his cell ('p' in phases 2 and 3, else 'q') for his target: -1 none (3 in 4 frames unless
// f93C is 1, or a door open there, or the target out of reach).
int valthnk_way(valcan_work *work)
{
    valcan_cell cell;
    valcan_cell c;
    SVECTOR t;

    if (work->f93C != 1 && rand_below(4) > 0) {
        return -1;
    }
    if (work->phase == 2 || work->phase == 3) {
        c.x = work->cell_x;
        c.z = work->cell_z;
    } else {
        c.x = work->q_x;
        c.z = work->q_z;
    }
    cell.x = work->cells[c.x][c.z].x;
    cell.z = work->cells[c.x][c.z].z;
    t = work->aim;
    switch (work->way) {
    case 0:
    case 1:
        if (dyncon_door_stage[0] && (c.z == 0 || c.z == 1) && c.x == 1) {
            return -1;
        }
        if (dyncon_door_stage[3] && (c.z == 2 || c.z == 3) && c.x == 2) {
            return -1;
        }
        if (cell.z < t.vz && cell.z < 9000) {
            return valthnk_side(work->way, 3);
        }
        if (cell.z > t.vz && cell.z > -6000) {
            return valthnk_side(work->way, 2);
        }
        return -1;
    case 2:
    case 3:
        if (dyncon_door_stage[1] && (c.x == 2 || c.x == 3) && c.z == 1) {
            return -1;
        }
        if (dyncon_door_stage[2] && (c.x == 0 || c.x == 1) && c.z == 2) {
            return -1;
        }
        if (cell.x < t.vx && cell.x < 9000) {
            return valthnk_side(work->way, 1);
        }
        if (cell.x > t.vx && cell.x > -9000) {
            return valthnk_side(work->way, 0);
        }
        return -1;
    }
    return -1;
}

// Whether he can fire at his target (check: from 800 to his gun's side): it or the player in sight within aim_dist;
// at the player under 3000 and within 256 of his gun's heading, sound 37 and a shot.
int valthnk_sees(valcan_work *work, int check)
{
    SVECTOR from;
    SVECTOR rot;
    SVECTOR v;
    int d;
    int seen;
    int dist;

    from.vx = work->obj.head.objs->parts[4].world.t[0];
    from.vy = work->obj.head.objs->parts[4].world.t[1];
    from.vz = work->obj.head.objs->parts[4].world.t[2];
    valthnk_face(&from, &work->aim, &rot);
    d = angle_dist(rot.vy, work->ctrl.rot.vy + work->adjust[1].vy + work->adjust[6].vy);
    if (check) {
        v.vx = -800;
        v.vy = 0;
        v.vz = 0;
        geom_place(&from, &rot);
        geom_transform(&v, &from, 1);
    }
    seen = 0;
    dist = 0;
    if (rmissile.guided == 1 || amissile_flying == 1) {
        if (!line_test(work->ctrl.map->hzd, &from, &work->aim, 12, 2)) {
            if (!line_test(work->ctrl.map->hzd, &from, &gamed_player_pos, 12, 2)) {
                dist = valcan_distance(work, 1);
                if (dist < work->aim_dist) {
                    work->aim = gamed_player_pos;
                    seen = 1;
                }
            }
            if (work->f93C && amissile_flying == 1) {
                work->f838 = 1;
                return 1;
            }
        } else if (!line_test(work->ctrl.map->hzd, &from, &gamed_player_pos, 12, 2)) {
            dist = valcan_distance(work, 1);
            seen = 1;
            work->aim = gamed_player_pos;
        } else {
            work->f788 = 0;
            return 0;
        }
    } else if (line_test(work->ctrl.map->hzd, &from, &gamed_player_pos, 12, 2)) {
        work->f788 = 0;
        return 0;
    } else {
        dist = valcan_distance(work, 1);
        seen = 1;
    }
    if (!seen) {
        if (d > 512) {
            return work->aim_dist < 3500;
        }
        work->f7A4 = rot;
        if (rmissile.guided == 1 && work->f950 < 0) {
            work->f82C = 1;
        } else if (amissile_flying == 1) {
            work->f838 = 1;
        } else {
            work->f93C = 0;
        }
        return 1;
    }
    if (dist < 3000) {
        if (d < 256 && !(gamed_flags & 0x800580)) {
            sound_play_with(0, 127, 37);
            valthnk_shoot(work);
        }
        return 1;
    }
    if (d > 512) {
        if (work->aim_dist < 4000 || work->hit_time > 0) {
            return 1;
        }
        return 0;
    }
    work->f7A4 = rot;
    work->f93C = 0;
    return 1;
}

// Two lights at his gun (both at the first point).
void valthnk_flash(valcan_work *work)
{
    SVECTOR p[2];

    p[0].vx = rand_below(512);
    p[0].vy = rand_below(512) + 256;
    p[0].vz = 500;
    p[1].vx = rand_below(256);
    p[1].vy = rand_below(256);
    p[1].vz = 200;
    geom_place(&work->ctrl.pos, &work->ctrl.rot);
    geom_transform(p, p, 2);
    light_add(p, 500, 1000);
    light_add(p, 500, 500);
}

// The missiles he shoots down, 3 or 4 frames after he sees them (up to 34 for the Nikita's in phase 3); every 5
// frames, now and then a voice while he looks round, and once the barrel spins a shot (90 to 225 by the difficulty).
void valthnk_fire(valcan_work *work)
{
    MATRIX m;
    SVECTOR rot;
    int damage;

    if (work->f830 == 0 && work->f82C == 1) {
        work->f830 = 1;
        work->f834 = rand_below(work->phase != 3 ? 2 : 32) + 3;
    }
    if (work->f830 == 1 && --work->f834 == 0) {
        Nik_Blast = 1;
        work->f950 = 3;
        work->f82C = 0;
        work->f830 = 0;
    }
    if (work->f83C == 0 && work->f838 == 1) {
        work->f83C = 1;
        work->f840 = rand_below(2) + 12;
    }
    if (work->f83C == 1 && --work->f840 == 0) {
        amissile_blow = 1;
        work->f838 = 0;
        work->f83C = 0;
    }
    if (work->f6A4 % 5 == 0) {
        if (work->f8DC++ >= 2) {
            work->f8DC = 0;
            if (work->f8F0) {
                if (work->f6A4 % 100 == 0) {
                    switch (rand_below(4)) {
                    case 0:
                        sound_play_kind(&work->sound_pos, 131, 1);
                        break;
                    case 1:
                        sound_play_kind(&work->sound_pos, 136, 1);
                        break;
                    case 2:
                    case 3:
                        sound_play_kind(&work->sound_pos, 133, 1);
                        break;
                    }
                } else if (work->f6A4 % 100 == 50 && rand_below(2) == 0) {
                    sound_play_kind(&work->sound_pos, 132, 1);
                }
            }
        }
        damage = 90;
        switch (var_link[1]) {
        case 0:
            damage = 90;
            break;
        case 1:
            damage = 135;
            break;
        case 2:
            damage = 180;
            break;
        case 3:
            damage = 225;
            break;
        }
        if (work->spin_state == 0) {
            work->spin_state = 1;
            return;
        }
        if (var_link[1] == 3) {
            work->adjust[1].vy += rand_around(32);
        }
        geom_set_matrix(&work->obj.head.objs->parts[4].world);
        geom_move(&valthnk_muzzle);
        rot.vx = 1024;
        rot.vy = 0;
        rot.vz = 0;
        geom_turn(&rot);
        ReadRotMatrix(&m);
        bullet_new_full(2336, &m, 2, 1, 0, 30, damage, 30000, 1000);
        valthnk_flash(work);
    }
}

// Keeps him on his cell's line while he walks it; f758 -1 once he passes the line's end.
void valthnk_hold(valcan_work *work)
{
    if (work->f758) {
        return;
    }
    switch (work->way) {
    case 0:
        valthnk_find_cell(work);
        work->ctrl.pos.vz = work->cells[work->cell_now.x][work->cell_now.z].z;
        if (work->start_pos.vx < work->stop_x) {
            work->f758 = -1;
        }
        break;
    case 1:
        valthnk_find_cell(work);
        work->ctrl.pos.vz = work->cells[work->cell_now.x][work->cell_now.z].z;
        if (work->start_pos.vx > work->stop_x) {
            work->f758 = -1;
        }
        break;
    case 2:
        valthnk_find_cell(work);
        work->ctrl.pos.vx = work->cells[work->cell_now.x][work->cell_now.z].x;
        if (work->start_pos.vz < work->stop_z) {
            work->f758 = -1;
        }
        break;
    case 3:
        valthnk_find_cell(work);
        work->ctrl.pos.vx = work->cells[work->cell_now.x][work->cell_now.z].x;
        if (work->start_pos.vz > work->stop_z) {
            work->f758 = -1;
        }
        break;
    }
}

// 1, 2 or 3 at random.
int valthnk_random_way(void)
{
    return rand_below(4096) % 3 + 1;
}

// His turn at a cell: the way to his target, else at the grid's edge 1 (f828 set), else at an open door's cell a
// random way, else 0.
int valthnk_choose(valcan_work *work)
{
    int r;

    work->f828 = 0;
    r = valthnk_way(work);
    work->f79C = r;
    if (r != -1) {
        return r;
    }
    switch (work->way) {
    case 0:
        if (work->cell_x == 1) {
            work->f828 = 1;
            return 1;
        }
        if (!dyncon_door_stage[2]) {
            return 0;
        }
        if (work->cell_x == 2 && work->cell_z == 2) {
            return valthnk_random_way();
        }
        break;
    case 1:
        if (work->cell_x == 2) {
            work->f828 = 1;
            return 1;
        }
        if (!dyncon_door_stage[1]) {
            return 0;
        }
        if (work->cell_x == 1 && work->cell_z == 1) {
            return valthnk_random_way();
        }
        break;
    case 2:
        if (work->cell_z == 1) {
            work->f828 = 1;
            return 1;
        }
        if (!dyncon_door_stage[0]) {
            return 0;
        }
        if (work->cell_x == 1 && work->cell_z == 2) {
            return valthnk_random_way();
        }
        break;
    case 3:
        if (work->cell_z == 2) {
            work->f828 = 1;
            return 1;
        }
        if (!dyncon_door_stage[3]) {
            return 0;
        }
        if (work->cell_x == 2 && work->cell_z == 1) {
            return valthnk_random_way();
        }
        break;
    }
    return 0;
}

// Phase 1's way round the grid's edge: at the corner cell with 'q' at (0, 1) phase 2 or 3 begins; the turns that
// keep him on the edge, none at an open door's cells.
int valthnk_turn_way(valcan_work *work)
{
    work->f828 = 1;
    if (work->cell_z == 0) {
        if (work->cell_x == 0 && work->q_x == 0) {
            if (work->q_z == 1) {
                work->f76C = 0;
                work->last_phase = work->phase;
                if (dyncon_door_stage[0] && dyncon_door_stage[2]) {
                    work->phase = 3;
                } else {
                    work->phase = 2;
                }
                work->f6A4 = 0;
                work->f69C = 0;
            }
            if (work->way == 0 || work->way == 1) {
                return valthnk_side(work->way, 3);
            }
            if (work->way == 2) {
                return 1;
            }
            work->f828 = 0;
            return 0;
        }
        if (work->way == 2 || work->way == 3) {
            return valthnk_side(work->way, 0);
        }
        if (work->way == 1) {
            return 1;
        }
        if (work->cell_x != 1) {
            work->f828 = 0;
            return 0;
        }
        return 3;
    }
    if (work->way == 0 || work->way == 1) {
        if (dyncon_door_stage[3]) {
            if ((work->cell_x == 1 && work->cell_z == 3 && work->way == 1) ||
                (work->cell_x == 3 && work->cell_z == 3 && work->way == 0)) {
                return 0;
            }
        }
        if (dyncon_door_stage[0]) {
            if (work->cell_x == 1 && work->cell_z == 2) {
                return valthnk_side(work->way, 0);
            }
            if ((work->cell_x == 0 && work->cell_z == 1 && work->way == 1) ||
                (work->cell_x == 2 && work->cell_z == 1 && work->way == 0)) {
                return 0;
            }
        }
        return valthnk_side(work->way, 2);
    }
    if (work->way == 3) {
        return 1;
    }
    if (work->cell_z == 1) {
        if (work->cell_x == 0) {
            return 1;
        }
        return 3;
    }
    if (dyncon_door_stage[0] && work->cell_x == 1 && work->cell_z == 2) {
        return valthnk_side(work->way, 0);
    }
    work->f828 = 0;
    return 0;
}

// Phase 2's look ahead: the way on at the cells where it turns; with both doors open there, phase 3.
int valthnk_ahead(valcan_work *work)
{
    work->f828 = 0;
    work->f69C++;
    switch (work->way) {
    case 0:
        if (work->cell_x != 1 || !dyncon_door_stage[0]) {
            return 0;
        }
        if (!dyncon_door_stage[2]) {
            return 0;
        }
        work->phase = 3;
        work->f6A4 = 0;
        work->f69C = 0;
        return 3;
    case 1:
        if (work->cell_x == 2) {
            return 1;
        }
        break;
    case 2:
        if (work->cell_z == 1) {
            return 2;
        }
        break;
    case 3:
        if (work->cell_z == 2) {
            return 1;
        }
        break;
    }
    return 0;
}

// Phase 3's route: the way to the route's next cell (on to the next when he is on it, round after 21).
int valthnk_route_step(valcan_work *work)
{
    valcan_cell d;
    int r;

    valthnk_find_cell(work);
    if (work->route[work->route_i][0] == work->cell_now.x && work->route[work->route_i][1] == work->cell_now.z) {
        if (++work->route_i >= 21) {
            work->route_i = 0;
        }
    }
    d.x = work->route[work->route_i][0] - work->cell_now.x;
    d.z = work->route[work->route_i][1] - work->cell_now.z;
    r = 0;
    if (d.x > 0) {
        if (work->way == 2 || work->way == 3) {
            r = valthnk_side(work->way, 1);
        } else if (work->way == 0) {
            r = 1;
        }
    } else if (d.x < 0) {
        if (work->way == 2 || work->way == 3) {
            r = valthnk_side(work->way, 0);
        } else if (work->way == 1) {
            r = 1;
        }
    } else if (d.z > 0) {
        if (work->way == 0 || work->way == 1) {
            r = valthnk_side(work->way, 3);
        } else if (work->way == 2) {
            r = 1;
        }
    } else if (d.z < 0) {
        if (work->way == 0 || work->way == 1) {
            r = valthnk_side(work->way, 2);
        } else if (work->way == 3) {
            r = 1;
        }
    }
    if (r) {
        valthnk_clear(work, 16);
    }
    return r;
}

// His way at a cell in each phase.
int valthnk_decide(valcan_work *work)
{
    switch (work->phase) {
    case 0:
        return valthnk_choose(work);
    case 1:
        return valthnk_turn_way(work);
    case 2:
        return valthnk_ahead(work);
    case 3:
        return valthnk_route_step(work);
    }
    return 0;
}

// The cell 'q' becomes 'p', and 'q' the next one in his next way, kept on the grid as each phase goes round.
void valthnk_next_cell(valcan_work *work)
{
    work->cell_x = work->q_x;
    work->cell_z = work->q_z;
    switch (work->phase) {
    case 0:
    case 3:
        switch (work->next_way) {
        case 0:
            if (--work->q_x < 0) {
                work->q_x = 1;
            }
            break;
        case 1:
            if (++work->q_x >= 4) {
                work->q_x = 2;
            }
            break;
        case 2:
            if (--work->q_z < 0) {
                work->q_z = 1;
            }
            break;
        case 3:
            if (++work->q_z >= 4) {
                work->q_z = 2;
            }
            break;
        }
        break;
    case 1:
        switch (work->next_way) {
        case 0:
            if (--work->q_x < 0) {
                work->q_x = 0;
                if (--work->q_z < 0) {
                    work->q_z = 1;
                }
            }
            break;
        case 1:
            if (++work->q_x >= 4) {
                work->q_x = 3;
                if (--work->q_z < 0) {
                    work->q_x = 2;
                    work->q_z = 0;
                }
            }
            break;
        case 2:
            if (--work->q_z < 0) {
                work->q_x--;
                work->q_z = 0;
                if (work->q_x < 0) {
                    work->q_x = 0;
                    work->q_z = 1;
                }
            }
            break;
        case 3:
            if (++work->q_z >= 4) {
                work->q_x--;
                work->q_z = 3;
                if (work->q_x < 0) {
                    work->q_x = 0;
                    work->q_z = 2;
                }
            }
            break;
        }
        break;
    case 2:
        switch (work->next_way) {
        case 0:
            if (--work->q_x < 0) {
                work->next_way = 3;
                work->q_x = 0;
                work->q_z = 1;
            }
            break;
        case 1:
            if (++work->q_x >= 4) {
                work->q_x = 2;
            }
            break;
        case 2:
            if (--work->q_z < 0) {
                work->next_way = 1;
                work->q_x = 1;
                work->q_z = 0;
            }
            break;
        case 3:
            if (++work->q_z >= 4) {
                work->q_z = 2;
            }
            break;
        }
        break;
    }
}

// The line he walks to 'q': his way, and where it ends (stop_x or stop_z), short of the cell by 0, 500 or 2800.
void valthnk_set_goal(valcan_work *work)
{
    int dx;
    int dz;

    if (work->phase == 2) {
        work->f76C = 0;
    } else if (work->phase == 3 || (work->phase == 1 && work->last_phase != 0)) {
        work->f76C = 500;
    } else if ((work->phase == 0 && work->last_phase == 2) || (work->phase == 1 && work->last_phase == 0)) {
        work->f76C = 0;
    } else {
        work->f76C = 2800;
    }
    dx = work->q_x - work->cell_x;
    dz = work->q_z - work->cell_z;
    if (dx < 0) {
        work->way = 0;
        work->stop_x = work->cells[work->q_x][work->q_z].x + work->f76C;
    } else if (dx > 0) {
        work->way = 1;
        work->stop_x = work->cells[work->q_x][work->q_z].x - work->f76C;
    } else if (dz < 0) {
        work->way = 2;
        work->stop_z = work->cells[work->q_x][work->q_z].z + work->f76C;
    } else if (dz > 0) {
        work->way = 3;
        work->stop_z = work->cells[work->q_x][work->q_z].z - work->f76C;
    }
}

// At the end of a line, a quarter turn to one side (side): at once in some phases, else over 72 frames, 64 turning
// 14 a frame and 8 moving him halfway onto the cell's line; then the next cell.
void valthnk_turn_side(valcan_work *work)
{
    int side;

    side = work->side;
    if ((work->phase == 1 && work->last_phase != 0) || work->phase == 2 || work->phase == 3 || work->f76C == 0 ||
        work->last_phase == 2 || work->last_phase == 3) {
        if (work->last_phase == 2 || work->last_phase == 3) {
            work->last_phase = work->phase;
        }
        switch (work->way) {
        case 0:
            if (side > 0) {
                work->next_way = 2;
            } else {
                work->next_way = 3;
            }
            break;
        case 1:
            if (side > 0) {
                work->next_way = 3;
            } else {
                work->next_way = 2;
            }
            break;
        case 2:
            if (side > 0) {
                work->next_way = 1;
            } else {
                work->next_way = 0;
            }
            break;
        case 3:
            if (side > 0) {
                work->next_way = 0;
            } else {
                work->next_way = 1;
            }
            break;
        }
        work->ctrl.turn.vy = work->dirs[work->next_way];
        valthnk_next_cell(work);
        valthnk_set_goal(work);
        work->f758 = 0;
        work->f75C = 0;
    } else {
        if (--work->f75C >= 8) {
            work->ctrl.turn.vy -= side * 14;
        } else if (work->f75C >= 0) {
            switch (work->way) {
            case 0:
                if (side > 0) {
                    work->next_way = 2;
                } else {
                    work->next_way = 3;
                }
                work->ctrl.pos.vx = (work->ctrl.pos.vx + work->cells[work->q_x][work->q_z].x) / 2;
                break;
            case 1:
                if (side > 0) {
                    work->next_way = 3;
                } else {
                    work->next_way = 2;
                }
                work->ctrl.pos.vx = (work->ctrl.pos.vx + work->cells[work->q_x][work->q_z].x) / 2;
                break;
            case 2:
                if (side > 0) {
                    work->next_way = 1;
                } else {
                    work->next_way = 0;
                }
                work->ctrl.pos.vz = (work->ctrl.pos.vz + work->cells[work->q_x][work->q_z].z) / 2;
                break;
            case 3:
                if (side > 0) {
                    work->next_way = 0;
                } else {
                    work->next_way = 1;
                }
                work->ctrl.pos.vz = (work->ctrl.pos.vz + work->cells[work->q_x][work->q_z].z) / 2;
                break;
            }
            work->ctrl.turn.vy = work->dirs[work->next_way];
        } else {
            valthnk_next_cell(work);
            valthnk_set_goal(work);
            work->f758 = 0;
            work->f75C = 0;
        }
    }
}

// At the end of a line, a turn back the way he came: at once in some phases, else over 72 frames, 32 turning 16 a
// frame one way, 32 by 64 the other and 8 moving him halfway onto his cell's line; then the next cell.
void valthnk_turn_back(valcan_work *work)
{
    if ((work->phase == 1 && work->last_phase != 0) || work->phase == 2 || work->phase == 3 || work->f76C == 0 ||
        work->last_phase == 2 || work->last_phase == 3) {
        if (work->last_phase == 2 || work->last_phase == 3) {
            work->last_phase = work->phase;
        }
        switch (work->way) {
        case 0:
            work->next_way = 1;
            work->ctrl.turn.vy = work->dirs[1];
            break;
        case 1:
            work->next_way = 0;
            work->ctrl.turn.vy = work->dirs[0];
            break;
        case 2:
            work->next_way = 3;
            work->ctrl.turn.vy = work->dirs[3];
            break;
        case 3:
            work->next_way = 2;
            work->ctrl.turn.vy = work->dirs[2];
            break;
        }
        work->ctrl.rot.vy = work->ctrl.turn.vy;
        valthnk_next_cell(work);
        valthnk_set_goal(work);
        work->f758 = 0;
        work->f75C = 0;
    } else {
        if (--work->f75C >= 40) {
            work->ctrl.turn.vy += 16;
        } else if (work->f75C >= 8) {
            work->ctrl.turn.vy -= 64;
        } else if (work->f75C >= 0) {
            switch (work->way) {
            case 0:
                work->ctrl.pos.vz = (work->ctrl.pos.vz + work->cells[work->cell_x][work->cell_z].z) / 2;
                work->ctrl.turn.vy = work->dirs[1];
                work->next_way = 1;
                break;
            case 1:
                work->ctrl.pos.vz = (work->ctrl.pos.vz + work->cells[work->cell_x][work->cell_z].z) / 2;
                work->ctrl.turn.vy = work->dirs[0];
                work->next_way = 0;
                break;
            case 2:
                work->ctrl.pos.vx = (work->ctrl.pos.vx + work->cells[work->cell_x][work->cell_z].x) / 2;
                work->ctrl.turn.vy = work->dirs[3];
                work->next_way = 3;
                break;
            case 3:
                work->ctrl.pos.vx = (work->ctrl.pos.vx + work->cells[work->cell_x][work->cell_z].x) / 2;
                work->ctrl.turn.vy = work->dirs[2];
                work->next_way = 2;
                break;
            }
        } else {
            valthnk_next_cell(work);
            valthnk_set_goal(work);
            work->f758 = 0;
            work->f75C = 0;
        }
    }
}

// Back to his place when he saw his target (seen_pos), turned towards it with a random spread, his gun's parts pitched
// to it.
// Not built: kept as assembly until it matches (open-items.md).
void valthnk_restart(valcan_work *work)
{
    int dx;
    int dz;
    int yaw;
    int pitch;

    work->ctrl.pos.vx = work->seen_pos.vx;
    work->ctrl.pos.vz = work->seen_pos.vz;
    valthnk_clear(work, 16);
    dx = work->aim.vx - work->start_pos.vx;
    dz = work->aim.vz - work->start_pos.vz;
    yaw = (ratan2(dx, dz) + rand_around(64)) & 0xFFF;
    pitch = (ratan2(SquareRoot0(dz * dz + dx * dx), work->aim.vy - work->start_pos.vy) + rand_around(8) - 1008) & 0xFFF;
    work->adjust[7].vx = pitch - 64;
    work->adjust[4].vx = pitch - 32;
    work->adjust[6].vx = pitch - 32;
    work->adjust[9].vx = -512;
    work->ctrl.turn.vy = yaw;
    work->ctrl.turn.vx = 0;
}

// Blood 100 out from part n, turned by a wandering turn.
void valthnk_blood(valcan_work *work, int part, int kind)
{
    MATRIX m;

    geom_set_matrix(&work->obj.head.objs->parts[part].world);
    geom_move(&valthnk_blood_offset);
    valthnk_blood_turn.vx += rand_around(128);
    valthnk_blood_turn.vy += rand_around(128);
    valthnk_blood_turn.vz += rand_around(512);
    geom_turn(&valthnk_blood_turn);
    ReadRotMatrix(&m);
    blood_new(&m, kind);
}

// Once he has looked a while (f94C) and sees his target near enough, his place and mode are kept and mode 12 (a
// burst) begins; every 150 frames sound 83, a mark over him and every third time his voice.
void valthnk_check_fire(valcan_work *work)
{
    if (work->f94C < 30) {
        return;
    }
    if (!valthnk_sees(work, 1)) {
        return;
    }
    if (work->f940 < 30 && work->aim_dist > 8000) {
        return;
    }
    work->seen_pos = work->ctrl.pos;
    work->seen_turn = work->ctrl.turn.vy;
    work->f778 = work->task;
    work->f77C = work->gun_mode;
    work->f698 = 0;
    if (work->f6C0 > 150) {
        work->f6C0 = 0;
        work->f940 = 0;
        sound_play_with(0, 63, 83);
        mark_show(&work->obj.head.objs->parts[6].world, 0);
        if (work->f8E4++ >= 2) {
            work->f8E4 = 0;
            switch (work->phase) {
            case 1:
                sound_play_kind(&work->sound_pos, 128, 1);
                break;
            case 2:
                sound_play_kind(&work->sound_pos, 129, 1);
                break;
            case 3:
                sound_play_kind(&work->sound_pos, 137, 1);
                break;
            }
        }
    }
    work->task = 1;
    work->gun_mode = 12;
}

// Starts the action, or once it has reached its end goes to mode next (gun_mode).
void valthnk_action(valcan_work *work, int action, int next)
{
    if (work->action != action) {
        work->f920 = 0;
        work->action = action;
        GM_ConfigObjectAction(&work->obj.head, action, 0, 4);
    } else if (work->obj.head.action_state == 1) {
        work->gun_mode = next;
    }
}

void valthnk_set_action(valcan_work *work, int action)
{
    work->action = action;
    GM_ConfigObjectAction(&work->obj.head, action, 0, 4);
}

// His gun and steps by gun_mode: standing, a wait, walking (footsteps 190 and 191 by the action's frames), the
// bursts (12, 17, 22) with their state (f6B0), back to his heading after them, and the hurt motions (27, 29).
void valthnk_mode(valcan_work *work)
{
    int t;

    switch (work->gun_mode) {
    case 0:
        work->spin_state = 0;
        if (work->life <= 0) {
            work->gun_mode = 0;
        } else {
            work->gun_mode = 1;
        }
    case 1:
        valthnk_set_action(work, 0);
        break;
    case 2:
        work->spin_state = 0;
        work->gun_mode = 3;
        work->f694 = rand_below(128) + 64;
    case 3:
        valthnk_set_action(work, 0);
        if (work->f694-- <= 0) {
            work->gun_mode = 4;
        }
        break;
    case 4:
        if (var_link[1] == 3 && gv_frame_count % 256 < 240) {
            valthnk_fire(work);
        } else {
            work->spin_state = 0;
        }
        work->gun_mode = 5;
        valthnk_action(work, 1, 4);
        t = work->f920 % 22;
        if (t == 0) {
            sound_play_kind(&work->sound_pos, 190, 1);
        } else if (t == 11) {
            sound_play_kind(&work->sound_pos, 191, 1);
        }
        work->f920++;
        break;
    case 5:
        valthnk_action(work, 1, 4);
        break;
    case 6:
        valthnk_action(work, 1, 0);
        break;
    case 8:
        work->spin_state = 0;
        work->gun_mode = 9;
        valthnk_action(work, 2, 8);
        t = work->f920 % 30;
        if (t == 0) {
            sound_play_kind(&work->sound_pos, 190, 1);
        } else if (t == 15) {
            sound_play_kind(&work->sound_pos, 191, 1);
        }
        work->f920++;
        break;
    case 9:
        valthnk_action(work, 2, 8);
        break;
    case 12:
        work->f6B0 = 1;
        work->f694 = 8;
        work->gun_mode = 13;
    case 13:
        valthnk_set_action(work, 3);
        if (work->f694-- <= 0) {
            work->gun_mode = 14;
            work->f6B0 = 2;
        }
        break;
    case 14:
        valthnk_fire(work);
        valthnk_action(work, 4, 14);
        break;
    case 17:
        work->f6B0 = 1;
        work->f694 = 8;
        work->gun_mode = 18;
    case 18:
        valthnk_set_action(work, 3);
        if (work->f694-- <= 0) {
            work->gun_mode = 19;
            work->f6B0 = 2;
        }
        break;
    case 19:
        valthnk_fire(work);
        valthnk_action(work, 5, 20);
        break;
    case 20:
        work->f694 = 8;
        work->f6B0 = 3;
        valthnk_fire(work);
        work->gun_mode = 21;
        break;
    case 22:
        work->f6B0 = 1;
        work->f694 = 8;
        work->gun_mode = 23;
    case 23:
        valthnk_set_action(work, 3);
        if (work->f694-- <= 0) {
            work->gun_mode = 24;
            work->f6B0 = 2;
        }
        break;
    case 24:
        valthnk_fire(work);
        valthnk_action(work, 6, 25);
        break;
    case 25:
        work->f694 = 8;
        work->f6B0 = 3;
        valthnk_fire(work);
        work->gun_mode = 26;
        break;
    case 21:
    case 26:
        valthnk_fire(work);
        valthnk_set_action(work, 2);
        if (work->f694-- <= 0) {
            work->spin_state = 0;
            work->f6B0 = 0;
            work->ctrl.turn.vy = work->dirs[work->way];
        }
        break;
    case 27:
        work->spin_state = 0;
        valthnk_action(work, 7, 28);
        work->f694 = 8;
        work->f6B0 = 1;
        break;
    case 29:
        work->spin_state = 0;
        valthnk_action(work, 8, 30);
        work->f694 = 8;
        work->f6B0 = 1;
        break;
    case 28:
    case 30:
        valthnk_set_action(work, 2);
        if (work->f694-- <= 0) {
            work->f6B0 = 0;
        }
        break;
    }
}

// His walk: the gun's mode by phase; his cell's line, at its end his phase by his life (difficulty 3: phase 3), the
// next way, the turn and (not in phase 3) a burst unless f828; on seeing his target, the check to fire.
void valthnk_walk(valcan_work *work)
{
    if (work->f94C < 300) {
        work->f94C++;
    }
    if (work->f950 >= -9) {
        work->f950--;
    }
    if (work->f6B0 == 0) {
        switch (work->phase) {
        case 1:
            if (work->last_phase) {
                work->gun_mode = 4;
            } else {
                work->gun_mode = 8;
            }
            break;
        case 2:
            work->gun_mode = 4;
            break;
        case 3:
            work->gun_mode = 4;
            valthnk_fire(work);
            break;
        default:
            work->gun_mode = 8;
            break;
        }
    }
    if (work->gun_mode != 17) {
        valthnk_hold(work);
    }
    if (work->f758 == -1) {
        if (work->phase == 1 && work->last_phase == 0) {
            work->last_phase = work->phase;
        }
        if (work->phase == 0) {
            switch (var_link[1]) {
            case 0:
                if (work->max_life / 2 + 1 >= work->life) {
                    work->f6A4 = 0;
                    work->last_phase = work->phase;
                    work->phase = 1;
                }
                break;
            case 1:
                if (work->max_life * 4 / 5 + 1 >= work->life) {
                    work->f6A4 = 0;
                    work->last_phase = work->phase;
                    work->phase = 1;
                }
                break;
            case 2:
                if (work->max_life * 5 / 6 + 1 >= work->life) {
                    work->f6A4 = 0;
                    work->last_phase = work->phase;
                    work->phase = 1;
                }
                break;
            default:
                work->f6A4 = 0;
                work->last_phase = work->phase;
                work->phase = 3;
                break;
            }
        }
        work->f758 = valthnk_decide(work);
        if (work->f758 == 0) {
            valthnk_next_cell(work);
            valthnk_set_goal(work);
        }
        work->f75C = 72;
        work->f788 = 1;
    }
    if (work->f6B0 == 0 || work->phase == 3) {
        switch (work->f758) {
        case 1:
            valthnk_turn_back(work);
            break;
        case 2:
            work->side = 1;
            valthnk_turn_side(work);
            break;
        case 3:
            work->side = -1;
            valthnk_turn_side(work);
            break;
        }
    }
    if (work->f788 && work->f794 == 1) {
        work->f788 = 2;
    }
    if (work->phase == 3) {
        work->f788 = 0;
    }
    if (GM_GameStatus & 2) {
        sound_play_with(0, 63, 136);
    }
    switch (work->f788) {
    case 1:
        if (work->phase == 2 && work->f69C > 0) {
            switch (work->way) {
            case 0:
            case 1:
                if (dyncon_door_stage[0] >= 2 && work->cell_x == 1 && work->cell_z == 0) {
                    work->f828 = 1;
                } else {
                    work->ctrl.turn.vy = work->dirs[3];
                }
                break;
            case 2:
            case 3:
                if (dyncon_door_stage[2] >= 2 && work->cell_x == 0 && work->cell_z == 2) {
                    work->f828 = 1;
                } else {
                    work->ctrl.turn.vy = work->dirs[1];
                }
                break;
            }
            work->ctrl.pos.vz = work->cells[work->cell_x][work->cell_z].z;
            work->ctrl.pos.vx = work->cells[work->cell_x][work->cell_z].x;
        }
        if (work->f828 == 0) {
            if (work->f8E8++ >= 3) {
                work->f8E8 = 0;
                if (rand_below(2)) {
                    sound_play_kind(&work->sound_pos, 134, 1);
                } else {
                    sound_play_kind(&work->sound_pos, 130, 1);
                }
            }
            work->gun_mode = 17;
        }
        work->f788 = 0;
        break;
    case 2:
        valthnk_check_fire(work);
        break;
    default:
        if (work->f794 == 1) {
            valthnk_check_fire(work);
        }
        break;
    }
}

// His look round (task 1): on seeing his target, back to his place then and turned to it, else small turns for 26 to
// 29 frames; after 120 far from it, once he faces his way (or after 600), back to his task and gun mode before.
// Not built: kept as assembly until it matches (open-items.md).
void valthnk_look(valcan_work *work)
{
    int a;
    int b;

    if (work->f794 == 1) {
        work->ctrl.attribute |= 0x1000;
        valthnk_restart(work);
    } else if (work->f698 == 0) {
        work->f698 = rand_below(4) + 26;
    }
    if (work->f698 > 0) {
        work->f698--;
        work->ctrl.turn.vy += rand_around(8);
        if (work->f794 == 1) {
            work->f698 = 0;
        }
    }
    if (work->f940 > 120) {
        if (work->phase == 2 || work->phase == 3) {
            a = work->ctrl.turn.vy & 0xFFF;
            b = work->dirs[work->next_way];
        } else {
            a = work->ctrl.turn.vy & 0xFFF;
            b = work->seen_turn;
        }
        a += 4096;
        b = (b & 0xFFF) + 4096;
        if (ABS(a - b) < 256 || work->f940 > 600) {
            work->f940 = 0;
            work->f6C0 = 0;
            work->f698 = 1;
        }
    }
    if (work->f698 == 1) {
        work->ctrl.attribute &= ~0x1000;
        valthnk_clear(work, 16);
        work->task = work->f778;
        work->gun_mode = work->f77C;
        work->f788 = 0;
        work->f6B0 = 0;
        if (work->phase == 2 || work->phase == 3) {
            work->ctrl.turn.vy = work->dirs[work->next_way];
            if (work->phase == 2) {
                work->last_phase = work->phase;
            }
        } else {
            work->ctrl.turn.vy = work->seen_turn;
        }
        work->f6A4 = 0;
    }
}

// Hurt (task 3): sound 138, mode 27 or 29, for 35 frames, in the first 19 blood from a random part every other
// frame; then back to his task and gun mode before.
void valthnk_hurt(valcan_work *work)
{
    if (work->f698 == 0) {
        work->seen_pos = work->ctrl.pos;
        work->f698 = 35;
        sound_play_with(0, 63, 138);
        if (rand_below(2)) {
            work->gun_mode = 29;
        } else {
            work->gun_mode = 27;
        }
    }
    if (work->f698 > 0) {
        work->f698--;
        if (work->f698 >= 16 && !(work->f698 & 1)) {
            valthnk_blood(work, rand_below(8), 2);
        }
        if (work->f698 == 1) {
            work->task = work->f780;
            work->gun_mode = work->f784;
            valthnk_clear(work, 16);
            work->f6B0 = 0;
            work->f6A4 = 0;
            work->f788 = 0;
            if (work->phase == 2 || work->phase == 3) {
                work->ctrl.turn.vy = work->dirs[work->next_way];
                if (work->phase == 2) {
                    work->last_phase = work->phase;
                }
            }
        }
    }
}

// Whether he sees his target, his task's step (0 walking, 1 looking round, 3 hurt), then the gun's.
void valthnk_step(valcan_work *work)
{
    work->f798 = work->f794;
    work->f794 = valthnk_sees(work, 0);
    switch (work->task) {
    case 0:
        work->f8F0 = 0;
        valthnk_walk(work);
        valthnk_sway(work);
        break;
    case 1:
        work->f8F0 = 1;
        valthnk_look(work);
        break;
    case 3:
        work->f8F0 = 0;
        valthnk_hurt(work);
        break;
    }
    valthnk_mode(work);
}

// Each frame: voices (phases 2, 3), his place and target, his sounds' place (a third of the way from a steered Nikita
// to him, else a quarter from the player), step, hits (kind 1 takes 8, kind 2 a third; hurt but on difficulty 3).
void valthnk_think(valcan_work *work)
{
    SVECTOR d;
    int t;

    if (mts_get_vbl_count() - work->f8EC > work->f8E0) {
        work->f8E0 = rand_below(64) + 120;
        work->f8EC = mts_get_vbl_count();
        if ((work->phase == 2 || work->phase == 3) && work->hit_time == -1) {
            sound_play_kind(&work->sound_pos, 135, 1);
        }
    }
    Nik_Blast = 0;
    amissile_blow = 0;
    work->f6C0++;
    work->aim_dist = valcan_distance(work, 0);
    work->start_pos = work->ctrl.pos;
    work->start_rot = work->ctrl.rot;
    valthnk_target(work);
    if (rmissile.guided == 1 && (pads[2].status & 0x10)) {
        d.vx = (work->ctrl.pos.vx - rmissile.pos.vx) / 3;
        d.vy = 0;
        d.vz = (work->ctrl.pos.vz - rmissile.pos.vz) / 3;
        work->sound_pos.vx = rmissile.pos.vx + d.vx;
        work->sound_pos.vy = rmissile.pos.vy;
        work->sound_pos.vz = rmissile.pos.vz + d.vz;
    } else {
        d.vx = (work->ctrl.pos.vx - gamed_player_pos.vx) / 4;
        d.vy = 0;
        d.vz = (work->ctrl.pos.vz - gamed_player_pos.vz) / 4;
        work->sound_pos.vx = gamed_player_pos.vx + d.vx;
        work->sound_pos.vy = gamed_player_pos.vy;
        work->sound_pos.vz = gamed_player_pos.vz + d.vz;
    }
    valthnk_step(work);
    work->f6A4++;
    if (work->aim_dist > 9000) {
        work->f940++;
    }
    if (work->push->damaged & 8) {
        work->push->damaged &= ~8;
    }
    if (work->body->hit_kind == 3 || work->body->hit_kind == 4) {
        if (!(work->body->damaged & 4)) {
            goto clear;
        }
        work->body->damaged &= ~4;
        work->body->life = work->life;
    }
    if ((work->body->damaged & 4) && work->f6B8 == 0) {
        work->radar_range = 0;
        work->radar_width = 0;
        work->f698 = 0;
        if (work->body->taken > 256) {
            work->body->taken = 256;
        }
        switch (work->body->hit_kind) {
        case 1:
            work->life -= 8;
            work->body->life = work->life;
            break;
        case 2:
            work->life -= (short)(work->body->taken / 3);
            work->body->life = work->life;
            break;
        }
        work->f780 = work->task;
        work->f784 = work->gun_mode;
        valthnk_clear(work, 16);
        work->f6B8 = 1;
        if (var_link[1] != 3) {
            work->task = 3;
        } else {
            sound_play_with(0, 63, 138);
        }
        work->hit_time = 90;
        work->f6A4 = 0;
        work->f69C = 0;
        work->f93C = 1;
    }
clear:
    work->body->taken = 0;
    if (work->hit_time > 0) {
        work->hit_time--;
        t = 90 - work->hit_time;
        if (var_link[1] == 3 && t < 30) {
            valthnk_blood(work, rand_below(8), 2);
        }
        work->radar_range = t * 15000 / 90;
        work->radar_width = (t << 10) / 90;
    }
    if (work->hit_time == 0) {
        work->hit_time = -1;
        work->body->damaged &= ~4;
        work->radar_range = 15000;
        work->f6B8 = 0;
        work->radar_width = 1024;
    }
    if (work->life <= 0 && !work->state) {
        valthnk_blood(work, rand_below(8), 2);
        work->state = 1;
    } else {
        valcan_radar(work);
    }
}

// His start: counters cleared, actions 9 then 0, his headings (3072, 1024, 2048, 0 for his ways), his first line and
// turn, phase 0, a voice's time, the route of 21 cells, the alert's phase 4.
void valthnk_init(valcan_work *work)
{
    work->f69C = 0;
    work->route_i = 0;
    work->f690 = 0;
    work->f698 = 0;
    work->f6A4 = 0;
    work->f694 = 0;
    work->f6B8 = 0;
    work->f6B0 = 0;
    work->action = 9;
    GM_ConfigMotionAdjust(&work->obj.head, work->adjust);
    valthnk_clear(work, 16);
    valthnk_set_action(work, 0);
    work->dirs[0] = 3072;
    work->f758 = 0;
    work->dirs[1] = 1024;
    work->dirs[2] = 2048;
    work->dirs[3] = 0;
    valthnk_set_goal(work);
    work->next_way = work->way;
    work->ctrl.rot.vx = 0;
    work->ctrl.rot.vy = work->dirs[work->way];
    work->ctrl.rot.vz = 0;
    work->ctrl.turn.vx = 0;
    work->ctrl.turn.vy = work->dirs[work->way];
    work->ctrl.turn.vz = 0;
    work->f76C = 2800;
    work->last_phase = 0;
    work->f778 = 0;
    work->f77C = 0;
    work->phase = 0;
    work->f788 = 0;
    work->f78C = 0;
    work->f790 = 0;
    work->f794 = 0;
    work->f798 = 0;
    work->state = 0;
    work->f828 = 0;
    work->f830 = 0;
    work->f834 = 0;
    work->f83C = 0;
    work->f840 = 0;
    work->f8F0 = 0;
    work->bar_state = 0;
    work->count = 0;
    work->spin_state = 0;
    work->f920 = 0;
    work->hit_time = -1;
    work->spin = 0;
    work->vbl = 0;
    work->f6C0 = 1000;
    work->f93C = 0;
    work->f940 = 0;
    work->f8DC = 0;
    work->f8E4 = 0;
    work->f8E8 = 0;
    work->f8E0 = rand_below(16) + 40;
    work->f8EC = mts_get_vbl_count();
    work->vbl = mts_get_vbl_count();
    work->f94C = 0;
    work->route[0][0] = 0;
    work->route[0][1] = 3;
    work->route[1][0] = 1;
    work->route[1][1] = 1;
    work->route[2][0] = 2;
    work->route[2][1] = 2;
    work->route[3][0] = 3;
    work->route[3][1] = 3;
    work->route[4][0] = 1;
    work->route[4][1] = 1;
    work->route[5][0] = 0;
    work->route[5][1] = 0;
    work->route[6][0] = 2;
    work->route[6][1] = 2;
    work->route[7][0] = 3;
    work->route[7][1] = 0;
    work->route[8][0] = 2;
    work->route[8][1] = 2;
    work->route[9][0] = 3;
    work->route[9][1] = 3;
    work->route[10][0] = 1;
    work->route[10][1] = 1;
    work->route[11][0] = 2;
    work->route[11][1] = 0;
    work->route[12][0] = 0;
    work->route[12][1] = 3;
    work->route[13][0] = 3;
    work->route[13][1] = 0;
    work->route[14][0] = 0;
    work->route[14][1] = 1;
    work->route[15][0] = 2;
    work->route[15][1] = 2;
    work->route[16][0] = 1;
    work->route[16][1] = 1;
    work->route[17][0] = 0;
    work->route[17][1] = 3;
    work->route[18][0] = 3;
    work->route[18][1] = 2;
    work->route[19][0] = 1;
    work->route[19][1] = 3;
    work->route[20][0] = 3;
    work->route[20][1] = 0;
    work->task = 0;
    work->gun_mode = 0;
    work->radar_range = 15000;
    work->radar_width = 1024;
    valcan_radar(work);
    gamed_alert_phase = 4;
}
