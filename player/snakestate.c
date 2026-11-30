// The player's states and their routines (0x80053920-0x8005CE24): one state runs each frame (snake_work's
// state, from snake_set_state), with one of its two routines (f9C4, or f9C8 in the first-person view, status
// bit 1); the weapon's press state (f908) and the unique one (f9BC) run as their flags allow. snake_frame is
// the player's frame. Stances (fA22): 0 standing, 1 crouching, 2 lying (snake_stance_heights holds their heights).
// Action lists (actions[n]): the weapon's table, seven lists of action numbers.

#include "sdk.h"
#include "actor.h"
#include "control.h"
#include "object.h"
#include "gamed.h"
#include "gcl.h"
#include "geom.h"
#include "floor.h"
#include "line.h"
#include "util.h"
#include "approach.h"
#include "matrix.h"
#include "camera.h"
#include "motion.h"
#include "target.h"
#include "message.h"
#include "sound.h"
#include "strctrl.h"
#include "pad.h"
#include "stagesnd.h"
#include "snake.h"
#include "light.h"
#include "homing.h"
#include "display.h"
#include "bound.h"
#include "error.h"
#include "vibrate.h"
#include "afterse.h"
#include "bakudan.h"
#include "jirai.h"
#include "rmissile.h"

// A weapon's: the routine that makes its actor, and the state it starts.
typedef struct {
    actor *(*init)(control *ctrl, gm_object_full *obj, int part, int *f910, int b);
    void *state;
} snake_weapon_entry;

SVECTOR snake_psg1_eye = {5, 500, 80, 0};
SVECTOR snake_c4_target_at = {0, 0, 800, 0};
SVECTOR snake_c4_target_offset = {0, 100, -300, 0};
SVECTOR snake_grab_offset = {0, 0, -300, 0};

extern SVECTOR zero_vector;
extern int GM_GameStatus;
extern short gamed_weapon_changed;
// Labels inside var_link, camera_cam, camera_subject and chanl_channels, read only by the functions kept as
// assembly (snake_state_psg1, snake_frame), whose closest C has them so; to be tried as fields at their
// second pass (docs/open-items.md).
typedef struct {
    short l73;
} link73_view;
extern link73_view D_800B75AA;             // var_link[73]

extern unsigned short item_kinds[];
extern actor *(*snake_item_makers[])(control *ctrl, gm_object_full *obj, int part);
void snake_weapon_reload(snake_work *work, int time);
void snake_state_binoculars(snake_work *work, int time);
void snake_state_camera(snake_work *work, int time);
void snake_state_box(snake_work *work, int time);
void snake_state_throw(snake_work *work, int time);
void snake_state_let_go(snake_work *work, int time);
void snake_state_hit_heavy(snake_work *work, int time);
extern int gamed_alert_phase;
// 0 once the action has played to its end (motion_slot.result).
static __inline__ int snake_action_playing(snake_work *work)
{
    return work->body.head.action_state == 0;
}

// Counts fA54 down after the side buttons are let go; flag 0x8000 is cleared when it runs out.
static __inline__ int snake_side_hold(snake_work *work)
{
    if (work->fA54 > 0) {
        if (--work->fA54 == 0) {
            snake_flags_clear(work, 0x8000);
            return 0;
        }
        return 1;
    }
    return 0;
}

// 0 while the weapon's list 4 entry 3 is action 136 or the weapon's press state is snake_weapon_reload: then
// snake_routine_aim does not hand over to snake_state_aim_turn.
static __inline__ int snake_can_turn_state(snake_work *work)
{
    if (work->actions[4][3] == 136 || work->f908 == snake_weapon_reload) {
        return 0;
    }
    return 1;
}

void snake_routine_stand(snake_work *work, int time);
void snake_routine_crouch(snake_work *work, int time);
void snake_routine_lie(snake_work *work, int time);
void snake_routine_walk(snake_work *work, int time);
void snake_routine_crawl(snake_work *work, int time);
void snake_look_default(snake_work *work, int time);
void snake_crawlspace_check(snake_work *work);
void snake_routine_wall_stand(snake_work *work, int time);
void snake_routine_wall_move(snake_work *work, int time);
void snake_routine_wall_crouch(snake_work *work, int time);
void snake_look_wall(snake_work *work, int time);
void camera_trap_check(hzd_handler *hzd, SVECTOR *pos);
void camera_trap_clear(void);
extern short D_800B9F7A;
void snake_routine_psg1(snake_work *work, int time);
void snake_state_aim_walk_start(snake_work *work, int time);
extern short D_800B9F2A;
extern short player_last_rounds;
extern short player_last_weapon;
extern short player_last_ammo;
typedef void (*snake_fn)(snake_work *work, int time);
#define ABS(x) ((x) < 0 ? -(x) : (x))
SVECTOR *snake_wall;
unsigned char *snake_wall_code;
hzd_floor *snake_floor_hits;
extern pad_state snake_no_pad;
extern short snake_stance_heights[];
extern unsigned char snake_vib_hit[];
extern unsigned char snake_vib_hit_2[];
extern unsigned char snake_vib_heavy_hit[];
extern unsigned char snake_vib_heavy_hit_2[];
extern unsigned char snake_vib_death[];
extern unsigned char snake_vib_death_2[];
extern int player_action;
extern int player_action_frame;
extern unsigned long *D_800B4358[2];
int GM_ConfigMotionAdjust(gm_object *obj, SVECTOR *adjust);
int GM_ConfigMotionControl(gm_object *obj, motion_ctrl *m, int name, motion_joint *a_joints, motion_joint *b_joints,
                           control *ctrl, SVECTOR *rots);
void talk_mouth(int name, SVECTOR *rot);
void snake_do_events(snake_work *work);
void snake_bleed(snake_work *work, int n);
int snake_is_idle(snake_work *work);
void snake_view_body(snake_work *work);
extern unsigned char snake_vib_choke[];
extern unsigned char snake_vib_choke_2[];
void snake_state_choke(snake_work *work, int time);
void snake_state_drag(snake_work *work, int time);
void snake_state_choke_end(snake_work *work, int time);
extern snake_hit snake_punch_1;
extern snake_hit snake_punch_2;
extern snake_hit snake_punch_3;
int snake_punch_hit(snake_work *work, snake_hit *h, int kind);
void snake_punch_end(snake_work *work);
extern snake_hit snake_reach_grab;
void snake_routine_hold(snake_work *work, int time);
void snake_routine_choke(snake_work *work, int time);
void snake_state_hold(snake_work *work, int time);
extern snake_hit snake_reach_throw[];
void snake_release_held(snake_work *work, int n);
void snake_routine_punch(snake_work *work, int time);
void snake_turn_to_pad(snake_work *work);
int snake_can_place(snake_work *work, int mask);
void snake_view_reset(snake_work *work);
extern unsigned char snake_vib_psg1[];
extern unsigned char snake_vib_psg1_calm[];
extern short gamed_mag_rounds;
extern short gamed_mag_size;
void anime_magazine_drop(MATRIX *m);
void snake_state_nikita(snake_work *work, int time);
void snake_auto_aim(snake_work *work);
int snake_wall_dir;
hzd_rec *snake_slide_rec;
int snake_place_rec;
void snake_routine_claymore(snake_work *work, int time);
void snake_turn_in_place(snake_work *work);
void snake_routine_stinger(snake_work *work, int time);
void snake_routine_c4_floor(snake_work *work, int time);
void snake_tilt_to_slope(snake_work *work);
void snake_view_from_head(snake_work *work);
void snake_routine_aim(snake_work *work, int time);
void snake_routine_aim_walk_start(snake_work *work, int time);
void snake_routine_aim_walk(snake_work *work, int time);
SVECTOR *snake_slide_wall;
void snake_hit_clear(target *t);
void snake_weapon_change(snake_work *work, int notify);
void snake_item_change(snake_work *work, int notify);
void snake_state_walk(snake_work *work, int time);
void snake_state_crawl(snake_work *work, int time);
void snake_routine_none(snake_work *work, int time);
void snake_state_aim_turn(snake_work *work, int time);
void snake_weapon_raise(snake_work *work, int time);
void snake_state_c4(snake_work *work, int time);
void snake_state_crawlspace_crawl(snake_work *work, int time);
void snake_state_hit(snake_work *work, int time);
void snake_state_box_hit(snake_work *work, int time);
void snake_state_down(snake_work *work, int time);
void snake_state_down_hit(snake_work *work, int time);
void snake_state_down_hit_heavy(snake_work *work, int time);
void snake_state_sneeze(snake_work *work, int time);
void snake_state_box_move(snake_work *work, int time);
void snake_state_box_stop(snake_work *work, int time);
int snake_pad_dir;
int snake_wall_press;
SVECTOR *snake_slide_last;
short snake_pitch_max;
short snake_pitch_min;
int snake_stance_action(snake_work *work, int n);
void snake_routine_box(snake_work *work, int time);
void snake_routine_box_move(snake_work *work, int time);
extern int gamed_noise_frames;
extern SVECTOR noise_pos;
extern unsigned char snake_vib_sneeze[];
extern unsigned char snake_vib_sneeze_2[];
extern unsigned char snake_vib_sneeze_lying[];
extern unsigned char snake_vib_sneeze_lying_2[];
void snake_look_sneeze(snake_work *work, int time);
int snake_blocked_ahead(snake_work *work, SVECTOR *off, int z, int flags, int mask, int dy);
extern int gv_frame_count;
extern int gamed_over_state;
void snake_game_over(snake_work *work, int b);
void snake_crawlspace_land(snake_work *work);
void snake_look_hit(snake_work *work, int time);
void snake_look_box(snake_work *work, int time);
void snake_routine_down(snake_work *work, int time);
extern snake_hit snake_reach_c4;
int snake_reach_target(snake_work *work, snake_hit *h);
void snake_state_c4_target(snake_work *work, int time);
void snake_state_c4_floor(snake_work *work, int time);
void snake_state_grab(snake_work *work, int time);
void snake_routine_crawlspace_lie(snake_work *work, int time);
void snake_look_crawlspace(snake_work *work, int time);
void snake_routine_crawlspace_crawl(snake_work *work, int time);
void snake_routine_crawlspace_pass(snake_work *work, int time);
void snake_weapon_fire(snake_work *work, int time);
void snake_target_on(snake_work *work);
int snake_wall_leave(snake_work *work);
void snake_wall_knock_button(snake_work *work, int n);
void snake_wall_c4_button(snake_work *work, int n);
void snake_routine_walk_start(snake_work *work, int time);
int snake_weapon_button(snake_work *work);
int snake_get_up_button(snake_work *work);
int snake_no_room(snake_work *work, int check, int y1, int y2, int limit);
int snake_floor_slope(snake_work *work, int d);
int snake_action_done(snake_work *work, int n);
int snake_angle_side(int a, int b);
int snake_away_from_wall(snake_work *work, int a);
void snake_lean_turn(snake_work *work, int angle);
void snake_target_off(snake_work *work, int b);
void snake_script_begin(snake_work *work);
void snake_crawlspace_on(snake_work *work);
void snake_crawlspace_off(snake_work *work);
extern int gamed_player_zone;
void *grenade_new_time_bomb(control *ctrl, gm_object *parent, int part, int *flags, int f54); // grenade.c's
void snake_down_get_up(snake_work *work);
void snake_invert_pad(unsigned short *p);
void snake_invert_stick(unsigned char *p);
void snake_state_walk_start(snake_work *work, int time);
void snake_state_lie_down(snake_work *work, int time);
void snake_state_crawlspace_pass(snake_work *work, int time);
int snake_slide_dir;
extern unsigned short weapon_kinds[];
extern snake_weapon_entry snake_weapon_table[];
extern snake_actions snake_weapon_actions[];
extern void *snake_stance_states[];
extern void *snake_wall_states[];
extern void *snake_move_states[];
void snake_first_person_on(snake_work *work);
void snake_first_person_off(snake_work *work);
void snake_cancel(snake_work *work);
void snake_state_wall_move(snake_work *work, int time);
void snake_weapon_grenade(snake_work *work, int time);

// Takes wall i as the one touched (snake_wall, its code byte, its direction); one without code bit 0x40 is also
// the one slid along (snake_slide_wall, its direction and record).
static __inline__ void snake_take_wall(snake_work *work, int i)
{
    snake_wall = &work->ctrl.walls[i];
    snake_wall_code = &work->ctrl.wall_codes[i];
    snake_wall_dir = vec_dir(snake_wall);
    if (!(*snake_wall_code & 0x40)) {
        snake_slide_dir = snake_wall_dir;
        snake_slide_wall = snake_wall;
        snake_slide_rec = work->ctrl.segs[i];
    }
}

// 1 when pos is past either end of the wall seg (measured along it on the ground).
static __inline__ int snake_off_wall(SVECTOR *pos, hzd_rec *seg)
{
    SVECTOR e;
    SVECTOR d;
    int dot;

    d.vx = pos->vx - seg->x0;
    d.vy = pos->vz - seg->z0;
    e.vx = seg->x1 - seg->x0;
    e.vy = seg->z1 - seg->z0;
    dot = e.vx * d.vx + e.vy * d.vy;
    if (dot < 0) {
        return 1;
    }
    return e.vx * e.vx + e.vy * e.vy < dot;
}

// The wall the player is against: 0 or 1, 2 for both (a corner), -1 none; f79C is set to match.
static __inline__ int snake_pick_wall(snake_work *work)
{
    control *ctrl;
    hzd_rec *segs[2];
    int sel;
    int count;
    int i;
    int len0;
    int len1;

    sel = -1;
    ctrl = &work->ctrl;
    if (ctrl->touch == 1) {
        if (!(ctrl->wall_codes[0] & 0x40) && !snake_off_wall(&ctrl->pos, ctrl->segs[0])) {
            sel = 0;
            work->f79C = 1;
        }
    } else {
        count = 0;
        for (i = 0; i < 2; i++) {
            segs[i] = ctrl->segs[i];
            if (!(ctrl->wall_codes[i] & 0x40) && !snake_off_wall(&ctrl->pos, segs[i])) {
                sel = i;
                count++;
                work->f79C = 1;
            }
        }
        if (count >= 2) {
            len0 = vec_length(&ctrl->walls[0]);
            len1 = vec_length(&ctrl->walls[1]);
            if (angle_dist(vec_dir(&ctrl->walls[0]), vec_dir(&ctrl->walls[1])) < 512) {
                work->f79C = 1;
                return !(len0 < len1);
            }
            work->f79C = 2;
            sel = 2;
        }
    }
    return sel;
}

// 0 while a hit cannot knock the player over.
static __inline__ int snake_can_be_knocked(snake_work *work)
{
    if (snake_flags_test(work, 2) || snake_status_test(2) || (work->weapon_kind & 0x200)) {
        return 0;
    }
    return 1;
}

// 0 while the body is not to blink.
static __inline__ int snake_can_blink(snake_work *work)
{
    if (snake_flags_test(work, 1) || snake_status_test(3)) {
        return 0;
    }
    return 1;
}

// 0 while button 0x10 is not to start snake_first_person_on.
static __inline__ int snake_can_look(snake_work *work)
{
    if (rmissile.guided != 0 || snake_flags_test(work, 4) || snake_status_test(2049) ||
        work->f9C8 == snake_routine_none) {
        return 0;
    }
    return 1;
}

// unique.c: the unique press state (f9BC) run with its frame count.
static __inline__ void snake_unique_act(snake_work *work)
{
    if (work->f9BC == 0) {
        assertion_failed("unique.c", 13);
    }
    ((snake_fn)work->f9BC)(work, work->f9C0++);
}

// weapon.c: the weapon's press state (f908) run with its frame count.
static __inline__ void snake_weapon_act(snake_work *work)
{
    if (work->f908 == 0) {
        assertion_failed("weapon.c", 14);
    }
    ((snake_fn)work->f908)(work, work->f90C++);
}

// Never called. Its strings are in the executable (read-only data 0x80012404-0x80012490, small data
// 0x800ADF88-0x800ADF98) where an inline defined here puts them; what it printed with them is not known.
static __inline__ void snake_print(snake_work *work)
{
    printf("pos %d %d %d\n");
    printf("turn %d %d %d\n");
    printf("ceil floor %d %d\n");
    printf("status %4x\n");
    printf("weapon %d\n");
    printf("item %d\n");
    printf("flag %4x\n");
    printf("stance %d\n");
    printf("padto %d\n");
    printf("trap check %d\n");
    printf("pad %x\n");
    printf("kaze \n");
}

// Clears what a hit left on the target (taken life, push, kind, and its damaged bits 0x84).
void snake_hit_clear(target *t)
{
    t->taken = 0;
    t->f2A = 0;
    t->damaged &= ~0x84;
    t->hit_push = zero_vector;
    t->f44 = -1;
    t->hit_kind = 0;
}

static __inline__ void snake_noise(int level, int frames, SVECTOR *pos)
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

static __inline__ void snake_step_sound(snake_work *work, int se)
{
    if (snake_status_test(0x1000000)) {
        se = 183;
    }
    sound_play_at(&work->ctrl.pos, se);
}
static __inline__ void snake_hit_sound(snake_work *work, int se)
{
    if (snake_status_test(0x1000000)) {
        se = 182;
    }
    sound_play_at(&work->ctrl.pos, se);
}

static __inline__ int snake_weapon_can_change(snake_work *work)
{
    if (snake_flags_test(work, 16)) {
        return 0;
    }
    if (snake_status_test(4868)) {
        return 0;
    }
    if (!(work->weapon_kind & 0x200) && snake_status_test(1)) {
        return 0;
    }
    if (snake_status_test(0x20000000) || (GM_GameStatus & 0x10000000)) {
        if (weapon_kinds[D_800B7534.weapon] & 0x200) {
            return 0;
        }
    }
    return 1;
}

// Changes the weapon to var_link[14] when it differs or is asked again (gamed_weapon_changed): the old
// actor destroyed, the new one made (snake_weapon_table), its kind bits, ammunition, press state and action
// lists taken, the state set again for the stance. notify: tell the script (callback 3).
void snake_weapon_change(snake_work *work, int notify)
{
    snake_weapon_entry *w;
    actor *a;
    actor *(*init)(control *ctrl, gm_object_full *obj, int part, int *f910, int b);
    int r;
    int kind;

    if (D_800B7534.weapon != work->weapon) {
        gamed_weapon_changed = 1;
    }
    if (!gamed_weapon_changed) {
        return;
    }
    if (!snake_weapon_can_change(work)) {
        return;
    }
    if (!(work->weapon_kind & 0x1000) && D_800B7534.weapon == work->weapon) {
        return;
    }
    a = work->weapon_actor;
    if (a) {
        GV_DestroyActorQuick(a);
    }
    w = &snake_weapon_table[D_800B7534.weapon];
    a = 0;
    init = w->init;
    if (init) {
        a = init(&work->ctrl, &work->body, 4, &work->f910, 1);
        if (!a) {
            r = -1;
            work->weapon_actor = 0;
            goto done;
        }
    }
    if (work->weapon == 3) {
        snake_status_clear(0x200000);
    }
    if (work->f908 == snake_weapon_grenade) {
        snake_status_clear(0x600000);
    }
    work->weapon = D_800B7534.weapon;
    if (notify) {
        GM_CallSystemCallbackProc(3, D_800B7534.weapon);
    }
    work->weapon_kind = weapon_kinds[D_800B7534.weapon];
    if (D_800B7534.weapon >= 0) {
        work->f914 = &D_800B7534.ammo[D_800B7534.weapon];
    }
    work->f908 = w->state;
    work->f90C = 0;
    work->f922 = 0;
    work->f920 = 0;
    work->weapon_actor = a;
    work->actions = (unsigned char **)&snake_weapon_actions[D_800B7534.weapon];
    r = 0;
done:
    if (r < 0) {
        return;
    }
    kind = work->weapon_kind;
    gamed_weapon_changed = 0;
    if (kind & 0x200) {
        snake_first_person_on(work);
    } else if (!snake_status_test(2)) {
        snake_first_person_off(work);
    }
    if (kind & 0x20) {
        snake_set_state(work, work->f908);
        snake_status_clear(0x10000);
    } else {
        if (snake_status_test(2)) {
            snake_set_state(work, snake_state_crawlspace_lie);
        } else if (snake_status_test(0x10000)) {
            if (snake_status_test(16)) {
                snake_set_state(work, snake_state_wall_move);
            } else {
                snake_set_state(work, snake_wall_states[work->fA22]);
            }
        } else if (snake_status_test(16)) {
            snake_set_state(work, snake_move_states[work->fA22]);
        } else {
            snake_set_state(work, snake_stance_states[work->fA22]);
        }
    }
    snake_cancel(work);
}

static __inline__ int snake_item_can_change(snake_work *work)
{
    if (snake_status_test(4)) {
        return 0;
    }
    if (snake_flags_test(work, 32)) {
        return 0;
    }
    if (D_800B7534.item == 11 && work->f908 == snake_weapon_reload) {
        return 0;
    }
    if (snake_status_test(0x20000000) || (GM_GameStatus & 0x50000000) == 0x10000000) {
        if (item_kinds[D_800B7534.item] & 2) {
            return 0;
        }
    }
    return 1;
}

// Changes the item to var_link[15] likewise (snake_item_makers makes its actor; callback 4).
void snake_item_change(snake_work *work, int notify)
{
    actor *(**p)(control *ctrl, gm_object_full *obj, int part);
    actor *(*init)(control *ctrl, gm_object_full *obj, int part);
    actor *a;
    int kind;
    int old_kind;
    int t;
    short item;

    if (!snake_item_can_change(work)) {
        return;
    }
    if (D_800B7534.item == work->item) {
        return;
    }
    kind = item_kinds[var_link[15]];
    if (snake_status_test(768) && (kind & 0x8000)) {
        return;
    }
    a = work->item_actor;
    old_kind = work->item_kind;
    if (a) {
        GV_DestroyActorQuick(a);
    }
    item = D_800B7534.item;
    p = &snake_item_makers[item];
    a = 0;
    if ((kind & 0x8000) && (init = *p) != 0) {
        if (item >= 2 && item <= 4) {
            a = init(&work->ctrl, &work->body, 0);
        } else {
            a = init(&work->ctrl, &work->body, 6);
        }
        if (!a) {
            work->item_actor = 0;
            return;
        }
    }
    snake_status_clear(0x401000);
    work->item = D_800B7534.item;
    if (notify) {
        GM_CallSystemCallbackProc(4, D_800B7534.item);
    }
    work->item_kind = kind;
    work->item_actor = a;
    if (kind & 1) {
        if (D_800B7534.item == 1) {
            snake_set_state(work, snake_state_binoculars);
        } else if (D_800B7534.item == 12) {
            snake_set_state(work, snake_state_camera);
        } else {
            snake_set_state(work, snake_state_box);
            snake_status_set(0x401000);
        }
        snake_status_clear(0x10010);
    } else {
        if (!(work->weapon_kind & 0x200) && (old_kind & 1)) {
            snake_status_clear(16);
            if (snake_status_test(2)) {
                snake_set_state(work, snake_state_crawlspace_lie);
            } else if (snake_status_test(0x10000)) {
                snake_set_state(work, snake_wall_states[work->fA22]);
            } else {
                snake_set_state(work, snake_stance_states[work->fA22]);
            }
        }
        if (work->f8E4 && work->state != snake_state_throw) {
            snake_set_state(work, snake_state_let_go);
        }
    }
    if (kind & 2) {
        snake_first_person_on(work);
        snake_status_set(0x400000);
    } else if (!(work->weapon_kind & 0x200) && !snake_status_test(2)) {
        snake_first_person_off(work);
    }
    t = snake_status_test(16);
    snake_cancel(work);
    if (t) {
        snake_status_set(16);
    }
    if (snake_status_test(768)) {
        snake_status_set(0x400000);
        if (work->state == snake_state_hit_heavy || snake_status_test(512)) {
            snake_flags_set(work, 4);
        }
    }
}

// State: standing still (stance 0).
void snake_state_stand(snake_work *work, int time)
{
    if (time == 0) {
        work->f9C4 = snake_routine_stand;
        work->fA22 = 0;
        work->f9C8 = snake_look_default;
        if (gamed_alert_phase >= 3) {
            snake_set_action(work, work->actions[0][1], 4);
        } else {
            snake_set_action(work, work->actions[0][0], 4);
        }
    }
}

// State: crouching (stance 1); the step sound unless already crouched.
void snake_state_crouch(snake_work *work, int time)
{
    if (time == 0) {
        if (work->fA22 != 1) {
            snake_step_sound(work, 8);
        }
        work->f9C4 = snake_routine_crouch;
        work->f9C8 = snake_look_default;
        snake_set_action(work, work->actions[0][2], 4);
        work->fA28.vy = -128;
    }
    if ((time == 0 && work->fA22 != 0) || (time == 4 && work->fA22 == 0)) {
        snake_status_set(32);
        work->fA22 = 1;
    }
}

// State: lying (stance 2).
void snake_state_lie(snake_work *work, int time)
{
    if (time == 0) {
        work->fA22 = 2;
        work->fA24 = 450;
        work->f9C4 = snake_routine_lie;
        work->f9C8 = snake_look_default;
        snake_status_set(64);
        snake_set_action(work, work->actions[0][3], 4);
    }
}

// State: walking or running (status bit 16).
void snake_state_walk(snake_work *work, int time)
{
    if (time == 0) {
        work->f9C4 = snake_routine_walk;
        work->f9C8 = snake_look_default;
        snake_status_set(16);
        if (gamed_alert_phase >= 3) {
            snake_set_action(work, work->actions[1][7], 4);
        } else {
            snake_set_action(work, work->actions[1][0], 4);
        }
    }
}

// State: crawling (fA50 picks forward or back).
void snake_state_crawl(snake_work *work, int time)
{
    if (time == 0) {
        work->fA24 = 450;
        snake_status_set(16);
        work->f9C4 = snake_routine_crawl;
        work->f9C8 = snake_look_default;
        snake_set_action(work, work->fA50 ? work->actions[1][4] : work->actions[1][3], 4);
        work->fA50 = 0;
    }
    snake_crawlspace_check(work);
}

// State: standing against a wall (status bit 0x10000), turned away from it.
void snake_state_wall_stand(snake_work *work, int time)
{
    if (time == 0) {
        if (!snake_status_test(0x10000)) {
            snake_step_sound(work, 7);
            work->ctrl.turn.vy = snake_slide_dir - 2048;
            snake_status_set(0x10000);
        }
        work->fA24 = (work->weapon != 6) ? 300 : 472;
        work->f9C4 = snake_routine_wall_stand;
        work->fA22 = 0;
        work->f9C8 = snake_look_wall;
        snake_set_action(work, work->actions[0][4], 4);
    }
    camera_trap_check(work->ctrl.map->hzd, &work->ctrl.pos);
    if (work->fA36 < 8 && snake_slide_wall) {
        work->ctrl.step.vx += snake_slide_wall->vx / 8;
        work->ctrl.step.vz += snake_slide_wall->vz / 8;
        work->fA36++;
    }
}

// State: moving along a wall (fA50 the side, 2 or 4).
void snake_state_wall_move(snake_work *work, int time)
{
    int a;

    if (time == 0) {
        snake_status_set(0x10010);
        work->f9C4 = snake_routine_wall_move;
        work->f9C8 = snake_look_wall;
        a = (work->fA50 == 2) ? work->actions[1][5] : work->actions[1][6];
        work->fA24 = 300;
        work->fA50 = 0;
        snake_set_action(work, a, 4);
        work->ctrl.turn.vy = snake_slide_dir - 2048;
    }
    if (work->fA36 < 8 && snake_slide_wall) {
        work->ctrl.step.vx += snake_slide_wall->vx / 8;
        work->ctrl.step.vz += snake_slide_wall->vz / 8;
        work->fA36++;
    }
}

// State: crouching against a wall.
void snake_state_wall_crouch(snake_work *work, int time)
{
    if (time == 0) {
        if (work->fA22 != 1) {
            snake_step_sound(work, 8);
        }
        work->fA22 = 1;
        work->f9C4 = snake_routine_wall_crouch;
        work->f9C8 = snake_look_wall;
        if (!snake_status_test(0x10000)) {
            snake_step_sound(work, 7);
            work->ctrl.turn.vy = snake_slide_dir - 2048;
        }
        snake_status_set(0x10020);
        snake_set_action(work, work->actions[0][5], 4);
        work->fA24 = (work->weapon != 6) ? 300 : 472;
    }
    camera_trap_check(work->ctrl.map->hzd, &work->ctrl.pos);
    if (work->fA36 < 8 && snake_slide_wall) {
        work->ctrl.step.vx += snake_slide_wall->vx / 8;
        work->ctrl.step.vz += snake_slide_wall->vz / 8;
        work->fA36++;
    }
}

// Routine of standing still: the pad's turn and moves, to walking or the wall.
void snake_routine_stand(snake_work *work, int time)
{
    int d;

    if (snake_weapon_button(work)) {
        return;
    }
    if (work->pad->press & 0x40) {
        snake_set_state(work, snake_state_crouch);
        return;
    }
    if (gamed_alert_phase >= 3) {
        snake_set_action(work, work->actions[0][1], 4);
    } else {
        snake_set_action(work, work->actions[0][0], 4);
    }
    if (work->fA34 > 0) {
        work->fA34--;
    }
    if (work->fA34 != 0) {
        return;
    }
    if (snake_pad_dir < 0) {
        return;
    }
    if (snake_wall_press == 1 || (snake_wall_press != 0 && work->f79C == 2)) {
        snake_set_state(work, snake_state_wall_stand);
        return;
    }
    d = angle_dist(work->ctrl.turn.vy, snake_pad_dir);
    if (d > 256) {
        work->fA34 = d / 1024 + 1;
    } else {
        snake_set_state(work, snake_state_walk_start);
    }
    work->ctrl.turn.vy = snake_pad_dir;
}

// Routine of crouching.
void snake_routine_crouch(snake_work *work, int time)
{
    int d;

    if (work->pad->press & 0x40) {
        if (snake_no_room(work, 0, 0, 0, 1100)) {
            return;
        }
        work->ctrl.turn.vy = work->ctrl.rot.vy;
        snake_step_sound(work, 8);
        snake_status_clear(32);
        snake_set_state(work, snake_state_stand);
        return;
    }
    if (work->fA34 > 0) {
        work->fA34--;
    }
    if (work->fA34 != 0) {
        return;
    }
    if (snake_pad_dir < 0) {
        return;
    }
    if (snake_wall_press == 1 || (snake_wall_press != 0 && work->f79C == 2)) {
        snake_set_state(work, snake_state_wall_crouch);
        return;
    }
    d = angle_dist(work->ctrl.turn.vy, snake_pad_dir);
    if (d > 256) {
        work->fA34 = d / 1024 + 1;
    } else {
        snake_set_state(work, snake_state_lie_down);
    }
    work->ctrl.turn.vy = snake_pad_dir;
}

// Routine of lying.
void snake_routine_lie(snake_work *work, int time)
{
    if (work->fA34 > 0) {
        work->fA34--;
    }
    if (snake_get_up_button(work)) {
        return;
    }
    if (work->fA34 != 0) {
        return;
    }
    if (snake_pad_dir < 0) {
        return;
    }
    if (snake_wall_press == 1 || (snake_wall_press != 0 && work->f79C == 2)) {
        if (snake_no_room(work, 0, 0, 0, 1500)) {
            return;
        }
        work->ctrl.turn.vy = work->ctrl.rot.vy;
        snake_status_clear(64);
        snake_status_set(0x10020);
        snake_set_state(work, snake_state_wall_crouch);
        return;
    }
    if (snake_angle_side(work->ctrl.turn.vy, snake_pad_dir) == 3) {
        work->fA50 = 1;
    } else {
        work->fA50 = 0;
    }
    snake_set_state(work, snake_state_crawl);
}

// Routine of walking: turns toward the pad (snake_pad_dir), stops after 5 frames without it.
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
void snake_routine_walk(snake_work *work, int time)
{
    int a;

    if (snake_weapon_button(work)) {
        return;
    }
    if (work->pad->press & 0x40) {
        snake_status_clear(16);
        snake_set_state(work, snake_state_crouch);
        return;
    }
    if (snake_pad_dir < 0) {
        if (++work->fA36 >= 5) {
            snake_status_clear(16);
            snake_set_state(work, snake_state_stand);
            return;
        }
    } else {
        work->fA36 = 0;
    }
    if (snake_wall_press == 1 || (snake_wall_press != 0 && work->f79C == 2)) {
        if (++work->fA34 >= 3) {
            snake_status_clear(16);
            snake_set_state(work, snake_state_wall_stand);
            return;
        }
    } else {
        work->fA34 = 0;
    }
    if (work->fA34 == 0 && snake_pad_dir >= 0) {
        a = snake_away_from_wall(work, snake_pad_dir);
    } else {
        a = snake_pad_dir;
        if (a < 0) {
            a = work->ctrl.turn.vy;
        }
    }
    if (angle_dist(work->ctrl.turn.vy, a) > 1048) {
        snake_status_clear(16);
        snake_set_state(work, snake_state_stand);
        work->ctrl.turn.vy = a;
        return;
    }
    work->ctrl.turn.vy = a;
    snake_lean_turn(work, a);
    if (gamed_alert_phase >= 3) {
        snake_set_action(work, work->actions[1][7], 4);
    } else {
        snake_set_action(work, work->actions[1][0], 4);
    }
}

// Routine of crawling.
void snake_routine_crawl(snake_work *work, int time)
{
    int a;
    int fwd;
    int back;

    if (snake_status_test(2)) {
        snake_set_state(work, snake_state_crawlspace_pass);
        snake_target_off(work, 0);
        return;
    }
    if (snake_get_up_button(work)) {
        return;
    }
    if (snake_pad_dir < 0) {
        snake_status_clear(16);
        snake_set_action(work, work->actions[0][3], 4);
        snake_set_state(work, snake_state_lie);
        return;
    }
    if (snake_wall_press == 1 || (snake_wall_press != 0 && work->f79C == 2)) {
        if (snake_no_room(work, 0, 0, 0, 1500)) {
            return;
        }
        work->ctrl.turn.vy = work->ctrl.rot.vy;
        snake_status_clear(80);
        snake_status_set(0x10020);
        snake_set_state(work, snake_state_wall_crouch);
        return;
    }
    fwd = work->actions[1][4];
    back = work->actions[1][3];
    if (work->body.head.action == fwd) {
        a = snake_pad_dir + 2048;
    } else {
        a = snake_pad_dir;
    }
    if (snake_angle_side(work->ctrl.turn.vy, a) == 3) {
        a += 2048;
        snake_set_action(work, (work->body.head.action == back) ? fwd : back, 4);
    }
    work->ctrl.turn.vy = snake_away_from_wall(work, a);
}

// Routine of standing against a wall.
void snake_routine_wall_stand(snake_work *work, int time)
{
    int r;

    if (work->fA34 != 0) {
        work->fA34--;
    }
    if (snake_wall_leave(work)) {
        return;
    }
    if ((work->pad->press & 0x40) && !snake_flags_test(work, 256)) {
        snake_set_state(work, snake_state_wall_crouch);
        return;
    }
    if (snake_wall_press == 2 || snake_wall_press == 4) {
        work->fA50 = snake_wall_press;
        snake_set_state(work, snake_state_wall_move);
    }
    r = snake_slide_dir - 2048;
    if (r != work->ctrl.rot.vy) {
        work->ctrl.turn.vy = r;
        work->fA36 = 0;
    }
    snake_wall_knock_button(work, time);
    snake_wall_c4_button(work, time);
}

// Routine of moving along a wall.
void snake_routine_wall_move(snake_work *work, int time)
{
    int r;
    int a;

    if (work->fA34 != 0) {
        work->fA34--;
    }
    if (snake_wall_leave(work)) {
        return;
    }
    camera_trap_check(work->ctrl.map->hzd, &work->ctrl.pos);
    if ((work->pad->press & 0x40) && !snake_flags_test(work, 256)) {
        snake_status_clear(16);
        snake_set_state(work, snake_state_wall_crouch);
        return;
    }
    if (snake_wall_press == 1) {
        snake_status_clear(16);
        snake_set_state(work, snake_state_wall_stand);
        return;
    }
    r = snake_slide_dir - 2048;
    if (r != work->ctrl.rot.vy || snake_slide_last != snake_slide_wall) {
        work->ctrl.turn.vy = r;
        work->fA36 = 0;
    }
    snake_wall_knock_button(work, time);
    snake_wall_c4_button(work, time);
    if (snake_wall_press == 2) {
        a = work->actions[1][5];
    } else {
        a = work->actions[1][6];
    }
    snake_status_set(16);
    snake_set_action(work, a, 4);
}

// Routine of crouching against a wall.
void snake_routine_wall_crouch(snake_work *work, int time)
{
    int r;

    if (work->fA34 != 0) {
        work->fA34--;
    }
    if (snake_wall_leave(work)) {
        return;
    }
    if ((work->pad->press & 0x40) && !snake_flags_test(work, 256)) {
        if (snake_no_room(work, 0, 0, 0, 1100)) {
            return;
        }
        snake_status_clear(32);
        snake_step_sound(work, 8);
        snake_set_state(work, snake_state_wall_stand);
        return;
    }
    if (!(GM_GameStatus & 0x10)) {
        r = snake_slide_dir - 2048;
        if (r != work->ctrl.rot.vy) {
            work->ctrl.turn.vy = r;
            work->fA36 = 0;
        }
    }
    snake_wall_knock_button(work, time);
    snake_wall_c4_button(work, time);
}

// The routine that does nothing.
void snake_routine_none(snake_work *work, int time)
{
}

// State: starting to walk from standing.
void snake_state_walk_start(snake_work *work, int time)
{
    if (time == 0) {
        work->f9C4 = snake_routine_walk_start;
        work->f9C8 = snake_look_default;
        snake_status_set(16);
        snake_set_action(work, work->actions[1][1], 4);
    }
}

// State: getting down from crouching to lying.
void snake_state_lie_down(snake_work *work, int time)
{
    if (time == 0) {
        work->f9C4 = snake_routine_none;
        work->f9C8 = snake_routine_none;
        snake_flags_set(work, 48);
        snake_set_action(work, work->actions[2][0], 4);
        work->fA22 = 2;
        work->ctrl.skip |= 2;
        snake_status_clear(32);
        snake_status_set(64);
    }
    if (time == 7) {
        work->ctrl.skip &= ~2;
    }
    switch (work->fA34) {
    case 0:
        if (work->body.head.action_state != 0) {
            snake_set_action(work, work->actions[0][3], 4);
            work->fA34 = 1;
        }
        break;
    case 1:
        snake_crawlspace_check(work);
        if (snake_status_test(2)) {
            snake_set_state(work, snake_state_crawlspace_pass);
            snake_target_off(work, 0);
            snake_set_action(work, work->actions[1][3], 4);
        } else {
            snake_flags_clear(work, 48);
            snake_set_state(work, snake_state_lie);
        }
        break;
    }
}

// State: getting up from lying.
void snake_state_get_up(snake_work *work, int time)
{
    if (time == 0) {
        snake_status_clear(64);
        work->f9C4 = snake_routine_none;
        work->f9C8 = snake_routine_none;
        snake_set_action(work, work->actions[2][2], 4);
        snake_step_sound(work, 8);
        snake_flags_set(work, 48);
    }
    if (work->ctrl.height >= 250) {
        work->ctrl.skip |= 8;
    }
    if (work->ctrl.height > 500) {
        work->fA22 = 0;
    }
    if (time == 2) {
        work->ctrl.turn.vx = 0;
    }
    if (time == 7) {
        work->ctrl.skip |= 2;
    }
    if (work->body.head.action_state != 0) {
        work->ctrl.skip &= ~0xA;
        snake_set_state(work, snake_state_stand);
        snake_flags_clear(work, 48);
    }
}

// State: into status bit 2 (24 or 48 frames), then snake_state_crawlspace_lie or lying.
void snake_state_crawlspace_pass(snake_work *work, int time)
{
    int n;

    if (time == 0) {
        work->f9C4 = snake_routine_crawlspace_pass;
        work->f9C8 = snake_routine_none;
        snake_status_set(0x20008000);
        snake_flags_set(work, 48);
        if (snake_status_test(2) || work->body.head.action != work->actions[1][4]) {
            n = 24;
        } else {
            n = 48;
        }
        work->fA34 = n;
    }
    if (time == work->fA34) {
        snake_target_on(work);
        snake_crawlspace_check(work);
        snake_flags_clear(work, 52);
        snake_status_clear(16);
        snake_status_clear(0x20008000);
        if (snake_status_test(2)) {
            snake_set_state(work, snake_state_crawlspace_lie);
        } else {
            snake_set_state(work, snake_state_lie);
        }
    }
}

// State: list 4 entry 3 toward fA50's angle, then snake_state_aim while 0x80 is held, else standing.
void snake_state_aim_turn(snake_work *work, int time)
{
    short t;
    int b;

    if (time == 0) {
        work->f9C4 = snake_routine_none;
        work->f9C8 = snake_routine_none;
        snake_set_action(work, work->actions[4][3], 2);
        snake_flags_set(work, 4);
        snake_status_clear(2048);
        t = work->fA50;
        work->fA50 = 0;
        work->f908 = snake_weapon_raise;
        work->f90C = 0;
        work->f922 = 0;
        work->f920 = 0;
        work->ctrl.turn.vy = t;
        snake_set_override(work, 0, 4, 0);
    }
    b = work->pad->status;
    if (work->body.head.action_state != 0 || !(b & 0x80)) {
        snake_flags_clear(work, 4);
        work->f90C = 0;
        if (b & 0x80) {
            sound_play_at(&work->ctrl.pos, 9);
            snake_status_set(2048);
            snake_set_state(work, snake_state_aim);
            work->f908 = snake_weapon_fire;
            work->f90C = 0;
            work->f922 = 0;
            work->f920 = 0;
        } else {
            snake_set_state(work, snake_state_stand);
        }
    }
}

// Weapon press state: override list 4 entry 0; after 8 frames snake_weapon_fire.
void snake_weapon_raise(snake_work *work, int time)
{
    int mask;

    if (time == 0) {
        if (snake_status_test(16)) {
            mask = 1022;
        } else {
            mask = 0xFFFF;
        }
        snake_set_override(work, work->actions[4][0], 4, mask);
        work->fA34 = 0;
    }
    if (work->pad->release & 0x80) {
        work->fA34 = 1;
    }
    if (work->pad->status & 0x80) {
        work->f922++;
    } else {
        work->f922 = 0;
    }
    if (time == 8) {
        work->f908 = snake_weapon_fire;
        work->f90C = 0;
        work->f922 = 0;
        work->f920 = 0;
    }
}

// The C4's state (kind bit 0x10): snake_state_c4_target with a target in reach (snake_reach_target,
// snake_reach_c4), else snake_state_c4_floor.
void snake_state_c4(snake_work *work, int time)
{
    snake_status_clear(16);
    work->f9C4 = snake_routine_none;
    work->f9C8 = snake_routine_none;
    snake_set_state(work, snake_reach_target(work, &snake_reach_c4) ? snake_state_c4_target : snake_state_c4_floor);
}

// The state of square with no weapon: snake_state_throw while the pad points (snake_pad_dir), else
// snake_state_grab.
void snake_state_unarmed(snake_work *work, int time)
{
    work->f9C4 = snake_routine_none;
    work->f9C8 = snake_routine_none;
    snake_set_state(work, (snake_pad_dir >= 0) ? snake_state_throw : snake_state_grab);
}

// State: action 134, then lying turned around.
void snake_state_turn_over(snake_work *work, int time)
{
    if (time == 0) {
        work->f9C4 = snake_routine_none;
        work->f9C8 = snake_routine_none;
        snake_set_action(work, 134, 4);
        snake_flags_set(work, 0x2000000);
    }
    if (work->body.head.action_state != 0) {
        snake_status_clear(0x400200);
        snake_set_state(work, snake_state_lie);
        snake_set_action(work, work->actions[0][3], 0);
        work->ctrl.turn.vy += 2048;
        work->ctrl.rot.vy = work->ctrl.turn.vy;
        snake_flags_clear(work, 0x2000004);
        snake_target_on(work);
    }
}

// Routine of starting to walk.
void snake_routine_walk_start(snake_work *work, int time)
{
    if (time == 2 && snake_pad_dir >= 0) {
        snake_set_state(work, snake_state_walk);
        return;
    }
    if (work->body.head.action_state != 0) {
        snake_status_clear(16);
        snake_set_state(work, snake_state_stand);
    }
}

// Routine of snake_state_crawlspace_pass.
void snake_routine_crawlspace_pass(snake_work *work, int time)
{
    if (!snake_status_test(2) && time >= 16) {
        snake_status_clear(0x20008000);
        if (snake_get_up_button(work)) {
            snake_target_on(work);
            snake_flags_clear(work, 566);
        }
    }
}

// State: lying with status bit 2 (fA5C.vy 150 above the floor).
void snake_state_crawlspace_lie(snake_work *work, int time)
{
    if (time == 0) {
        work->f9C4 = snake_routine_crawlspace_lie;
        work->f9C8 = snake_look_crawlspace;
        snake_set_action(work, work->actions[0][3], 4);
    }
    work->fA5C.vy = work->ctrl.floor + 150;
}

// State: crawling with status bit 2 (fA5C.vy 250 above the floor).
void snake_state_crawlspace_crawl(snake_work *work, int time)
{
    if (time == 0) {
        snake_status_set(16);
        work->f9C4 = snake_routine_crawlspace_crawl;
        work->f9C8 = snake_look_crawlspace;
    }
    work->fA5C.vy = work->ctrl.floor + 250;
    snake_crawlspace_check(work);
}

// State: a light hit (list 3 entry 0 or 1; lying, entry 8).
void snake_state_hit(snake_work *work, int time)
{
    int a;

    if (time == 0) {
        work->f9C4 = snake_routine_none;
        work->f9C8 = snake_look_hit;
        snake_target_off(work, 0);
        if (work->body_target->life <= 0) {
            sound_play_with(0, 63, 26);
            snake_game_over(work, (work->fA22 == 2) ? 125 : 128);
        }
        if (work->fA22 == 2) {
            snake_set_action(work, work->actions[3][8], 4);
        } else {
            if (gv_frame_count & 1) {
                a = work->actions[3][0];
            } else {
                a = work->actions[3][1];
            }
            work->fA22 = 0;
            snake_set_action(work, a, 4);
        }
    }
    if (work->body.head.action_state != 0) {
        snake_target_off(work, 32);
        snake_status_clear(0x400100);
        snake_set_state(work, snake_stance_states[work->fA22]);
    }
    if (work->fA22 == 2) {
        snake_crawlspace_land(work);
    }
}

// State: a light hit with status bit 4096 (list 6 entry 4).
void snake_state_box_hit(snake_work *work, int time)
{
    if (time == 0) {
        snake_target_off(work, 0);
        work->f9C4 = snake_routine_none;
        work->f9C8 = snake_look_box;
        snake_set_action(work, work->actions[6][4], 4);
        if (work->body_target->life <= 0) {
            sound_play_with(0, 63, 26);
            snake_game_over(work, 128);
        }
    }
    if (work->body.head.action_state != 0) {
        snake_target_off(work, 32);
        snake_status_clear(256);
        snake_set_state(work, snake_state_box);
        snake_flags_clear(work, 32);
    }
}

// State: a heavy hit (list 3 entry 2 or 3), pushed by fA28.
void snake_state_hit_heavy(snake_work *work, int time)
{
    int a;

    if (time == 0) {
        work->f9C4 = snake_routine_none;
        work->fA22 = 0;
        work->f9C8 = snake_look_hit;
        snake_target_off(work, 0);
        if (gv_frame_count & 1) {
            a = work->actions[3][2];
            work->fA50 = 1;
        } else {
            a = work->actions[3][3];
            work->fA50 = 2;
        }
        snake_set_action(work, a, 4);
        if (work->body_target->life <= 0 && gamed_over_state == 0) {
            sound_play_with(0, 63, 26);
            gamed_over_state = -1;
            snake_flags_set(work, 0x80000);
        }
        work->ctrl.skip |= 8;
    }
    if (work->ctrl.height < 500) {
        work->fA22 = 2;
        snake_status_set(64);
    }
    if (work->ctrl.height < 250) {
        work->ctrl.skip &= ~8;
    }
    if (work->body.head.action_state != 0) {
        snake_target_off(work, 32);
        snake_set_state(work, snake_state_down);
        return;
    }
    if (time < 12 && work->fA50 == 1) {
        work->ctrl.turn.vy += 170;
    }
    if (time >= 17) {
        approach_eighth_v(&work->fA28.vx, &zero_vector.vx, 3);
    }
    if ((work->fA50 == 1 && time == 12) || (work->fA50 == 2 && time == 20)) {
        sound_play_kind(&work->ctrl.pos, 51, 1);
    }
    work->ctrl.step.vx = work->fA28.vx;
    work->ctrl.step.vz = work->fA28.vz;
    snake_crawlspace_land(work);
}

// State: down after a heavy hit (list 3 entry 4 or 5).
void snake_state_down(snake_work *work, int time)
{
    if (time == 0) {
        work->f9C4 = snake_routine_down;
        work->f9C8 = snake_look_hit;
        snake_flags_set(work, 16);
        snake_status_set(576);
        snake_status_clear(256);
        work->fA22 = 2;
        snake_set_action(work, (work->fA50 == 1) ? work->actions[3][4] : work->actions[3][5], 4);
        if (work->body_target->life <= 0) {
            snake_game_over(work, (work->fA50 == 1) ? 126 : 127);
        }
        snake_crawlspace_land(work);
    }
}

// State: up again after snake_state_down (list 3 entry 6 or 7).
void snake_state_down_rise(snake_work *work, int time)
{
    if (time == 0) {
        work->f9C4 = snake_routine_none;
        work->f9C8 = snake_look_hit;
        snake_set_action(work, (work->fA50 == 1) ? work->actions[3][6] : work->actions[3][7], 4);
        work->fA50 = 0;
    }
    if (work->ctrl.height >= 250) {
        work->ctrl.skip |= 8;
    }
    if (work->ctrl.height > 500) {
        work->fA22 = 0;
    }
    if (time == 2) {
        snake_status_clear(64);
        work->ctrl.turn.vx = 0;
    }
    if (work->body.head.action_state != 0) {
        snake_flags_clear(work, 20);
        snake_target_off(work, 24);
        snake_status_clear(0x400200);
        snake_flags_set(work, 1);
        snake_set_state(work, snake_state_stand);
        work->ctrl.skip &= ~8;
    }
}

// State: a light hit with status bit 512.
void snake_state_down_hit(snake_work *work, int time)
{
    work->f9C4 = snake_routine_down;
    work->f9C8 = snake_look_hit;
    snake_status_clear(256);
    if (work->body_target->life <= 0 && gamed_over_state == 0) {
        sound_play_with(0, 63, 26);
        snake_game_over(work, (work->fA50 == 1) ? 126 : 127);
    } else {
        snake_target_off(work, 32);
    }
    snake_set_state(work, snake_state_down);
}

// State: a heavy hit with status bits 576 (list 3 entry 10 or 11).
void snake_state_down_hit_heavy(snake_work *work, int time)
{
    if (time == 0) {
        work->f9C4 = snake_routine_none;
        work->f9C8 = snake_look_hit;
        snake_target_off(work, 0);
        snake_set_action(work, (work->fA50 == 1) ? work->actions[3][10] : work->actions[3][11], 4);
        if (work->body_target->life <= 0 && gamed_over_state == 0) {
            sound_play_with(0, 63, 26);
            gamed_over_state = -1;
            snake_flags_set(work, 0x80000);
        }
    }
    if (work->body.head.action_state != 0) {
        snake_target_off(work, 32);
        snake_set_state(work, snake_state_down);
        return;
    }
    if (time == 12) {
        snake_status_set(64);
    }
    if (time >= 17) {
        approach_eighth_v(&work->fA28.vx, &zero_vector.vx, 3);
    }
    work->ctrl.step.vx = work->fA28.vx;
    work->ctrl.step.vz = work->fA28.vz;
    snake_crawlspace_land(work);
}

// Unique state (f9BC): override 6 or 7 of list 0 at a wall, its surface's sound (stagesnd_surface_se).
void snake_unique_knock(snake_work *work, int time)
{
    SVECTOR off;
    int dy;
    int x;
    int code;
    int a;

    if (time == 0) {
        snake_status_set(0x20000);
        a = (snake_wall_press == 4) ? work->actions[0][7] : work->actions[0][6];
        GM_ConfigObjectOverride(&work->body.head, a, 0, 4, 1022);
        if ((unsigned int)work->weapon < 2 || work->weapon == 3) {
            dy = (work->fA22 != 0) ? 770 : 1400;
        } else {
            dy = (work->fA22 != 0) ? 350 : 805;
        }
        x = -300;
        off.vz = -150;
        off.vy = 0;
        if (snake_wall_press == 4) {
            x = 300;
        }
        off.vx = x;
        if (snake_blocked_ahead(work, &off, -250, 12, 1, dy)) {
            code = line_hit_code();
            if (((code >> 8) & 7) < 4) {
                afterse_new(stagesnd_surface_se(code, 0), 6);
            }
        }
    }
    if (work->body.head.override_state != 0 || work->body.head.override == 0) {
        snake_set_override(work, 0, 4, 0);
        snake_status_clear(0x20000);
        snake_flags_clear(work, 256);
        work->f9BC = 0;
    }
}

// State: action list 5 (fA34: 0 action, 1 override, 2 rising), vibrations at frame 8.
void snake_state_sneeze(snake_work *work, int time)
{
    int a;
    int b;
    int n;

    if (time == 0) {
        work->f9C4 = snake_routine_none;
        work->f9C8 = snake_look_sneeze;
        if (snake_status_test(64)) {
            a = work->actions[5][1];
        } else {
            a = work->actions[5][0];
        }
        if (snake_status_test(32)) {
            snake_set_override(work, a, 4, 1022);
            work->fA34 = 1;
        } else {
            if (snake_status_test(2)) {
                work->fA34 = 2;
            }
            snake_set_action(work, a, 4);
        }
        snake_flags_set(work, 0x2000000);
    }
    if (time == 8) {
        if (work->fA22 == 2) {
            vibrate_new_pattern(snake_vib_sneeze_lying, 1);
            vibrate_new_pattern(snake_vib_sneeze_lying_2, 2);
        } else {
            vibrate_new_pattern(snake_vib_sneeze, 1);
            vibrate_new_pattern(snake_vib_sneeze_2, 2);
        }
    }
    if ((time == 6 && work->fA22 == 2) || (time == 0 && work->fA22 != 2)) {
        sound_play_kind(&work->ctrl.pos, 19, 1);
        snake_noise(100, 16, &work->ctrl.pos);
    }
    if (time >= 19) {
        b = work->pad->status & 0xF000;
    } else {
        b = 0;
    }
    switch (work->fA34) {
    case 0:
        if (work->body.head.action_state != 0 || b) {
            snake_flags_clear(work, 0x2000000);
            if (snake_status_test(0x10000)) {
                snake_set_state(work, snake_state_wall_stand);
            } else {
                snake_set_state(work, snake_stance_states[work->fA22]);
            }
        }
        break;
    case 1:
        if (work->body.head.override_state != 0 || b) {
            snake_flags_clear(work, 0x2000000);
            snake_set_override(work, 0, 4, 0);
            if (snake_status_test(0x10000)) {
                snake_set_state(work, snake_state_wall_crouch);
            } else {
                snake_set_state(work, snake_state_crouch);
            }
        }
        break;
    case 2:
        work->fA5C.vy = work->ctrl.floor + 150;
        if (time >= 19) {
            n = 40 - time;
            if (n == 0 || b) {
                snake_flags_clear(work, 0x2000000);
                snake_set_state(work, snake_state_crawlspace_lie);
            } else {
                work->fA5C.vy += rand_around(16) * n;
            }
        }
        break;
    }
}

// State: item 1's (the view's pitch from fA26).
void snake_state_binoculars(snake_work *work, int time)
{
    int v;
    int a;

    if (time == 0) {
        work->f9C4 = snake_routine_none;
        work->f9C8 = snake_routine_none;
        if (work->fA22 == 0) {
            a = 135;
        } else {
            a = snake_stance_action(work, work->fA22);
        }
        snake_set_action(work, a, 4);
        snake_status_clear(0x8000);
    }
    v = work->fA26;
    if (v < snake_pitch_min) {
        v = snake_pitch_min;
    } else if (v > snake_pitch_max) {
        v = snake_pitch_max;
    }
    work->ctrl.turn.vx = v;
}

// State: item 12's, as snake_state_binoculars.
void snake_state_camera(snake_work *work, int time)
{
    snake_state_binoculars(work, time);
}

// State: any other item's (stance 0).
void snake_state_box(snake_work *work, int time)
{
    if (time == 0) {
        work->f9C4 = snake_routine_box;
        work->f9C8 = snake_look_box;
        snake_status_clear(96);
        work->fA22 = 0;
        snake_set_action(work, work->actions[6][2], 4);
    }
}

// State: an item's, list 6 entry 3.
void snake_state_box_move(snake_work *work, int time)
{
    if (time == 0) {
        work->f9C4 = snake_routine_box_move;
        work->f9C8 = snake_look_box;
        snake_set_action(work, work->actions[6][3], 4);
        snake_status_set(16);
        GM_ConfigControlInterp(&work->ctrl, 4);
    }
}

// State: an item's, list 6 entry 4, then snake_state_box.
void snake_state_box_stop(snake_work *work, int time)
{
    if (time == 0) {
        work->f9C4 = snake_routine_none;
        work->f9C8 = snake_look_box;
        snake_set_action(work, work->actions[6][4], 4);
    }
    if (work->body.head.action_state != 0) {
        snake_set_state(work, snake_state_box);
    }
}


// State: the script's act (snake_do_events: messages 0x937A and 0xBE0A).
void snake_state_script_act(snake_work *work, int time)
{
    snake_act *act;
    int heights[2];
    int stance;
    int item;
    int weapon;
    int dir;
    int floor;
    int h;

    act = &work->act;
    if (time == 0) {
        work->f9C4 = snake_routine_none;
        work->f9C8 = snake_routine_none;
        snake_script_begin(work);
        snake_status_set(0x20008000);
        if (!(act->flags & 0x400)) {
            if (!(act->flags & 0x4000)) {
                work->fA24 = work->ctrl.radius = work->ctrl.f38 = -1;
            } else {
                work->fA24 = work->ctrl.radius = work->ctrl.f38 = -2;
            }
        }
        snake_target_off(work, 0);
        work->body.head.action = -1;
        snake_set_action(work, act->action, 4);
        dir = act->a2;
        if (dir >= 0) {
            work->ctrl.rot.vy = work->ctrl.turn.vy = dir;
        }
        work->fA34 = -1;
        work->fA36 = -1;
        if (!(act->flags & 0x1000)) {
            if (snake_status_test(4096)) {
                work->fA34 = work->item;
                snake_item_clear(work);
            } else if (work->item_kind & 2) {
                if ((gamed_over_state != 0 || act->fE != 0) && !snake_flags_test(work, 0x10000000)) {
                    snake_status_set(0x4000000);
                } else {
                    work->fA34 = work->item;
                    snake_item_clear(work);
                }
            }
            if (work->weapon_kind & 0x200) {
                if (gamed_over_state != 0 || act->fE != 0) {
                    snake_status_set(0x4000000);
                } else {
                    work->fA36 = work->weapon;
                    snake_weapon_clear(work);
                }
            } else if (work->weapon != -1 && D_800B7534.weapon == -1) {
                snake_weapon_clear(work);
            }
        }
        snake_status_clear(32);
    }
    if ((act->flags & 0x200) && work->ctrl.height < 500) {
        snake_status_set(64);
    } else {
        snake_status_clear(64);
        work->ctrl.turn.vx = 0;
    }
    if (!(act->flags & 2)) {
        work->fA28 = zero_vector;
    }
    if (!(act->flags & 0x4000)) {
        if (!(act->flags & 2)) {
            h = act->height;
            floor = work->ctrl.floor;
            work->ctrl.height = work->body.head.height - (floor - h);
            work->body.head.objs->world.t[1] = work->ctrl.pos.vy = work->ctrl.height + floor;
            DG_GetLightMatrix2(&work->ctrl.pos, work->light);
        }
    } else {
        snake_floor_heights(work->ctrl.map->hzd, &work->ctrl.pos, heights);
        work->ctrl.floor = heights[0];
        work->ctrl.ceiling = heights[1];
    }
    if (work->body.head.action_state != 0) {
        snake_flags_set(work, 0x200000);
        if (!(act->flags & 0x20)) {
            work->ctrl.skip &= ~2;
        }
        if (act->flags & 0x100) {
            work->m.blend = 15;
            work->m.a.repeat = 0;
            work->state = snake_routine_none;
            work->state_time = 0;
            work->fA36 = 0;
            work->fA34 = 0;
        } else {
            snake_status_clear(0x20008040);
            snake_target_on(work);
            stance = act->a6;
            item = work->fA34;
            weapon = work->fA36;
            if (stance < 0) {
                stance = snake_status_test(2) ? 3 : work->fA22;
            }
            if (act->flags & 0x1000) {
                snake_set_state(work, snake_state_box);
                work->fA22 = 0;
            } else {
                if (stance < 3) {
                    if (snake_status_test(2)) {
                        snake_status_clear(2);
                        snake_crawlspace_off(work);
                    }
                    work->fA22 = stance;
                    snake_set_state(work, snake_stance_states[stance]);
                } else {
                    if (!snake_status_test(2)) {
                        work->fA22 = 2;
                        snake_status_set(66);
                        snake_crawlspace_on(work);
                    }
                    snake_set_state(work, snake_state_crawlspace_lie);
                }
                if (!(act->flags & 8)) {
                    if (item >= 0) {
                        D_800B7534.item = item;
                        if (item >= 2 && item < 5) {
                            work->fA22 = 0;
                        }
                    }
                    if (weapon >= 0) {
                        gamed_weapon_changed = 1;
                        D_800B7534.weapon = weapon;
                        if (weapon == 9) {
                            work->fA22 = 2;
                        }
                    }
                }
            }
        }
    }
}

// State: the script's walk to a place (message 28923; walk_route).
void snake_state_script_walk(snake_work *work, int time)
{
    snake_act *act;
    SVECTOR d;
    int zones;
    int hi;
    int lo;
    int stance;
    int action;
    int item;
    int weapon;

    act = &work->act;
    if (time == 0) {
        work->f9C4 = snake_routine_none;
        work->f9C8 = snake_routine_none;
        snake_script_begin(work);
        snake_status_set(0x20008000);
        snake_target_off(work, 0);
        snake_status_clear(96);
        work->route.zone = gamed_player_zone;
        work->route.planned = -1;
        work->route.next = gamed_player_zone;
        walk_set_to(&work->route, work->ctrl.map->hzd, &act->pos);
        zones = zone_locate(work->ctrl.map->hzd, &act->pos, work->route.to_zone);
        hi = (unsigned int)(zones << 16) >> 24;
        lo = zones & 0xFF;
        if (hi == 255 || lo == 255 || hi != lo) {
            act->flags |= 0x200;
        }
        if (act->flags & 0x200) {
            vec_sub(&act->pos, &work->ctrl.pos, &d);
            work->ctrl.turn.vy = vec_dir(&d);
            work->fA24 = work->ctrl.radius = work->ctrl.f38 = -1;
        }
        work->fA34 = -1;
        if (!(act->flags & 0x100) && (snake_status_test(4096) || (work->item_kind & 2))) {
            work->fA34 = work->item;
            snake_item_clear(work);
        }
        work->fA36 = -1;
        if (work->weapon_kind & 0x200) {
            work->fA36 = work->weapon;
            snake_weapon_clear(work);
        }
        if (act->flags & 0x100) {
            stance = 0;
            action = work->actions[6][3];
        } else if (act->flags & 1) {
            stance = 2;
            action = work->actions[1][3];
            snake_status_set(64);
        } else {
            stance = 0;
            action = work->actions[1][0];
        }
        work->fA22 = stance;
        snake_set_action(work, action, 4);
        snake_status_set(16);
    }
    if (!(act->flags & 0x200)) {
        work->route.zone = gamed_player_zone;
        walk_step(&work->route, &work->ctrl);
    }
    approach_angle_quarter_v(&work->ctrl.rot.vx, &work->ctrl.turn.vx, 3);
    approach_angle_quarter_v(&work->ctrl.rot.vx, &work->ctrl.turn.vx, 3);
    if (walk_distance(&work->route, &work->ctrl.pos) < act->pos.pad) {
        snake_target_on(work);
        snake_status_clear(16);
        snake_flags_set(work, 0x200000);
        snake_status_clear(0x20008000);
        if (act->flags & 0x200) {
            work->fA24 = work->ctrl.radius = work->ctrl.f38 = 450;
        }
        if (!(act->flags & 2)) {
            item = work->fA34;
            weapon = work->fA36;
            if (item >= 0) {
                D_800B7534.item = item;
                if (item >= 2 && item < 5) {
                    work->fA22 = 0;
                }
            }
            if (weapon >= 0) {
                gamed_weapon_changed = 1;
                D_800B7534.weapon = weapon;
                if (weapon == 9) {
                    work->fA22 = 2;
                } else if (weapon == 4) {
                    work->fA22 = 0;
                }
            }
        }
        if (!(act->flags & 8)) {
            work->ctrl.skip &= ~2;
        }
        if (act->flags & 1) {
            snake_crawlspace_check(work);
            snake_flags_clear(work, 4);
        }
        if (act->flags & 0x100) {
            snake_set_state(work, snake_state_box_stop);
        } else {
            snake_set_state(work, snake_stance_states[work->fA22]);
        }
        if (act->a4 >= 0) {
            work->ctrl.turn.vy = act->a4;
        }
    }
}

// State: the script's stance change (message 12856), in steps (act.action).
// Matches from C, but kept as the original assembly: its jump table (0x80012490) is 8-aligned only where
// this file's read-only data starts at snakeutil.c's (one object; see open-items).
void snake_state_script_stance(snake_work *work, int time)
{
    snake_act *act;
    int cur;
    int step;
    int h;
    int item;
    int weapon;
    int a;

    act = &work->act;
    if (time == 0) {
        work->f9C4 = snake_routine_none;
        work->f9C8 = snake_routine_none;
        snake_script_begin(work);
        snake_status_set(0x20008000);
        snake_target_off(work, 0);
        snake_status_clear(96);
        work->fA34 = -1;
        if (snake_status_test(4096) || (work->item_kind & 2)) {
            work->fA34 = work->item;
            snake_item_clear(work);
        }
        work->fA36 = -1;
        if (work->weapon_kind & 0x200) {
            work->fA36 = work->weapon;
            snake_weapon_clear(work);
        }
        if (act->a6 != 2) {
            work->ctrl.turn.vx = 0;
        }
        cur = work->body.head.action;
        if ((cur == work->actions[2][0] && snake_action_playing(work)) ||
            (cur == work->actions[2][2] && snake_action_playing(work))) {
            step = 1;
        } else if ((cur == work->actions[3][6] && snake_action_playing(work)) ||
                   (cur == work->actions[3][7] && snake_action_playing(work)) ||
                   (cur == work->actions[3][2] && !snake_action_playing(work)) ||
                   (cur == work->actions[3][3] && !snake_action_playing(work))) {
            if (cur == work->actions[3][2] && !snake_action_playing(work)) {
                snake_set_action(work, 71, 4);
            }
            if (cur == work->actions[3][3] && !snake_action_playing(work)) {
                snake_set_action(work, 72, 4);
            }
            step = 2;
        } else if (cur == work->actions[3][4] || cur == work->actions[3][5] || cur == work->actions[3][10] ||
                   cur == work->actions[3][11]) {
            step = 3;
        } else if ((cur == work->actions[3][2] && snake_action_playing(work)) ||
                   (cur == work->actions[3][3] && snake_action_playing(work))) {
            step = 4;
        } else {
            step = 0;
        }
        act->action = step;
    }
    h = work->ctrl.height;
    switch (act->a6) {
    case 0:
        if (h > 500) {
            work->fA22 = 0;
        }
        break;
    case 1:
        if (h < 500) {
            work->fA22 = 1;
        }
        break;
    case 2:
        if (h < 500) {
            work->fA22 = 2;
        }
        break;
    }
    switch (act->action) {
    case 1:
        if (work->body.head.action_state == 0) {
            break;
        }
    case 0:
        snake_set_action(work, snake_stance_action(work, work->fA22), 4);
        act->action = 5;
        break;
    case 2:
        if (work->body.head.action_state != 0) {
            snake_set_action(work, snake_stance_action(work, 0), 4);
            work->fA22 = 0;
            act->action = 5;
        }
        break;
    case 3:
        a = (work->fA50 == 1) ? work->actions[3][6] : work->actions[3][7];
        work->fA50 = 0;
        snake_set_action(work, a, 4);
        act->action = 2;
        break;
    case 4:
        if (work->body.head.action_state != 0) {
            snake_set_action(work, (work->fA50 == 1) ? work->actions[3][6] : work->actions[3][7], 4);
            act->action = 2;
        }
        break;
    case 5:
        switch (work->act.a6) {
        case 0:
            switch (work->fA22) {
            case 0:
                if (++work->act.height >= 4) {
                    work->act.height = 0;
                    work->act.action = 6;
                }
                break;
            case 1:
                snake_set_action(work, work->actions[0][0], 4);
                if (++work->act.height == 4) {
                    work->act.height = 0;
                    work->act.action = 6;
                }
                break;
            case 2:
                snake_set_action(work, work->actions[2][2], 4);
                if (work->body.head.action_state != 0) {
                    snake_set_action(work, work->actions[0][0], 4);
                    work->act.action = 6;
                }
                break;
            }
            break;
        case 1:
            switch (work->fA22) {
            case 0:
                snake_set_action(work, work->actions[0][2], 4);
                if (++work->act.height == 4) {
                    work->act.height = 0;
                    work->act.action = 6;
                }
                break;
            case 1:
                if (++work->act.height == 4) {
                    work->act.height = 0;
                    work->act.action = 6;
                }
                break;
            case 2:
                snake_set_action(work, work->actions[2][2], 4);
                if (work->body.head.action_state != 0) {
                    snake_set_action(work, work->actions[0][2], 4);
                    work->fA22 = 0;
                }
                break;
            }
            break;
        case 2:
            switch (work->fA22) {
            case 0:
                snake_set_action(work, work->actions[0][2], 4);
                if (++work->act.height == 4) {
                    work->act.height = 0;
                    work->fA22 = 1;
                }
                break;
            case 1:
                snake_set_action(work, work->actions[2][0], 4);
                if (work->body.head.action_state != 0) {
                    snake_set_action(work, work->actions[0][3], 4);
                    work->act.action = 6;
                }
                break;
            case 2:
                if (++work->act.height == 4) {
                    work->act.height = 0;
                    work->act.action = 6;
                }
                break;
            }
            break;
        }
        break;
    case 6:
        work->fA22 = act->a6;
        if (work->fA22 == 1) {
            snake_status_set(32);
        } else if (work->fA22 == 2) {
            snake_status_set(64);
        }
        snake_target_on(work);
        snake_status_clear(16);
        snake_flags_set(work, 0x200000);
        snake_status_clear(0x20008000);
        if (!(act->flags & 2)) {
            item = work->fA34;
            weapon = work->fA36;
            if (item >= 0) {
                D_800B7534.item = item;
                if (item >= 2 && item < 5) {
                    work->fA22 = 0;
                }
            }
            if (weapon >= 0) {
                gamed_weapon_changed = 1;
                D_800B7534.weapon = weapon;
                if (weapon == 9) {
                    work->fA22 = 2;
                } else if (weapon == 4) {
                    work->fA22 = 0;
                }
            }
        }
        if (!(act->flags & 8)) {
            work->ctrl.skip &= ~2;
        }
        snake_set_state(work, snake_stance_states[work->fA22]);
        if (act->a4 >= 0) {
            work->ctrl.turn.vy = act->a4;
        }
        break;
    }
}

// State: the time bomb thrown away (gamed_flags 0x80000, from the menu): grenade_new_time_bomb into
// weapon_actor, actions 3 and 50, then destroyed (f920 steps).
void snake_state_bomb_discard(snake_work *work, int time)
{
    int v;
    int frame;

    if (time == 0) {
        work->f9C4 = snake_routine_none;
        work->f9C8 = snake_routine_none;
        GM_GameStatus |= 0x10000000;
        snake_script_begin(work);
        work->ctrl.skip &= ~2;
        snake_target_off(work, 0);
        snake_status_clear(96);
        snake_weapon_clear(work);
        snake_item_clear(work);
        work->fA22 = 0;
        snake_set_action(work, 3, 1);
    }
    if (work->weapon_actor == 0) {
        work->weapon_actor = grenade_new_time_bomb(&work->ctrl, &work->body.head, 4, &work->f910, 1);
        work->f920 = 0;
        snake_set_action(work, 60, 4);
        if (work->weapon_actor == 0) {
            return;
        }
    }
    v = 1;
    frame = work->m.a.frame;
    switch (work->f920) {
    case 0:
        if (work->body.head.action_state != 0) {
            snake_set_action(work, 3, 1);
            work->f920 = 1;
        }
        break;
    case 1:
        snake_set_action(work, 50, 1);
        work->f920 = 2;
        break;
    case 2:
        if (frame == 6) {
            v = 3;
            work->f920 = 3;
        }
        break;
    case 3:
        v = 0;
        if (work->body.head.action_state != 0) {
            snake_target_on(work);
            GM_GameStatus &= ~0x10000000;
            GV_DestroyActorQuick(work->weapon_actor);
            work->weapon_actor = 0;
            work->f920 = 0;
            work->act.fC = 0;
            snake_flags_set(work, 0x200000);
            snake_set_state(work, snake_state_stand);
        }
        break;
    }
    work->f910 = v;
}

// Turns by 32 a frame with the pad's left or right.
void snake_pad_turn(snake_work *work)
{
    int s;
    int dir;

    s = work->pad->status;
    if (s & 0xA000) {
        dir = work->ctrl.turn.vy;
        if (s & 0x8000) {
            dir += 32;
        } else {
            dir -= 32;
        }
        work->ctrl.turn.vy = dir;
    }
}

// Routine of snake_state_crawlspace_lie: buttons 0x5000 to crawl (snake_state_crawlspace_crawl), else turning.
void snake_routine_crawlspace_lie(snake_work *work, int time)
{
    int s;

    s = work->pad->status;
    if (s & 0x5000) {
        snake_set_action(work, (s & 0x1000) ? work->actions[1][3] : work->actions[1][4], 4);
        snake_set_state(work, snake_state_crawlspace_crawl);
    } else {
        snake_pad_turn(work);
    }
}

// Routine of snake_state_crawlspace_crawl.
void snake_routine_crawlspace_crawl(snake_work *work, int time)
{
    int s;

    if (!snake_status_test(2)) {
        snake_set_state(work, snake_state_crawlspace_pass);
        snake_target_off(work, 0);
        return;
    }
    s = work->pad->status;
    if (!(s & 0x5000)) {
        snake_status_clear(16);
        snake_set_state(work, snake_state_crawlspace_lie);
        snake_set_action(work, work->actions[0][3], 4);
    } else {
        snake_set_action(work, (s & 0x1000) ? work->actions[1][3] : work->actions[1][4], 4);
        snake_pad_turn(work);
    }
}

// Routine of the down states: snake_down_get_up on any press.
void snake_routine_down(snake_work *work, int time)
{
    if (work->pad->press) {
        snake_down_get_up(work);
    }
}

// Routine of snake_state_box: to snake_state_box_move while the pad points.
void snake_routine_box(snake_work *work, int time)
{
    if (snake_pad_dir >= 0) {
        snake_set_state(work, snake_state_box_move);
    }
}

// Routine of snake_state_box_move.
void snake_routine_box_move(snake_work *work, int time)
{
    if (snake_pad_dir < 0) {
        snake_status_clear(16);
        snake_set_state(work, snake_state_box_stop);
    } else {
        snake_set_action(work, work->actions[6][3], 4);
        snake_status_set(16);
        work->ctrl.turn.vy = snake_pad_dir;
    }
}

// A point to one side of from (off, turned by the control's turn), kept from walls and fA24.
void snake_lean_point(snake_work *work, SVECTOR *from, SVECTOR *out, SVECTOR *off)
{
    MATRIX rot;
    SVECTOR line[2];
    SVECTOR d;
    SVECTOR e;
    int len;
    int n;

    ReadRotMatrix(&rot);
    geom_place(from, &work->ctrl.rot);
    geom_transform(off, off, 1);
    SetRotMatrix(&rot);
    line[0] = *from;
    line[1] = *off;
    if (snake_line_dist(line, work->ctrl.map->hzd, 15, 1) < 0) {
        line[1] = *off;
    }
    vec_sub(&line[1], from, &d);
    len = vec_length(&d);
    n = len - work->fA24;
    if (n <= 0) {
        d = *from;
    } else {
        vec_scale(&d, &e, len, n);
        vec_add(from, &e, &d);
    }
    *out = d;
}

// Buttons 4 and 8: fA5C moves to the point to that side (fA38 or fA40); 1 while held or counting down.
int snake_look_lean(snake_work *work)
{
    SVECTOR a;
    SVECTOR b;
    SVECTOR pos;
    int status;
    int press;
    int release;

    status = work->pad->status;
    press = work->pad->press;
    release = work->pad->release;
    if (status & 0xC) {
        if (press & 8) {
            work->fA52 = 8;
        }
        if (press & 4) {
            work->fA52 = 4;
        }
        if (release & 8) {
            work->fA52 = 4;
        }
        if (release & 4) {
            work->fA52 = 8;
        }
        a = zero_vector;
        b = a;
        b.vx = 1280;
        a.vx = -1280;
        pos = work->fA5C;
        snake_lean_point(work, &pos, &work->fA38, &b);
        snake_lean_point(work, &pos, &work->fA40, &a);
        if (!snake_flags_test(work, 0x8000)) {
            work->fA54 = 8;
            snake_flags_set(work, 0x8000);
            return 1;
        }
        if (work->fA52 & 4) {
            work->fA5C = work->fA38;
        } else if (work->fA52 & 8) {
            work->fA5C = work->fA40;
        }
        return 1;
    }
    return snake_side_hold(work);
}

// First-person pitch from the pad (up and down, the analog stick), kept within the view's limits.
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
void snake_look_pitch(snake_work *work)
{
    int status;
    unsigned char stick;
    int lo;
    int hi;
    int v;
    unsigned char analog;
    unsigned char n;
    int d;
    snake_view *view;

    status = work->pad->status;
    stick = work->pad->raw[3];
    snake_invert_pad((unsigned short *)&status);
    snake_invert_stick(&stick);
    view = &work->view;
    lo = -view->s[3];
    hi = view->s[4];
    if (view->s[0] == 0) {
        v = 0;
        if (work->fA22 == 2) {
            v = work->fA26;
        }
    } else {
        v = work->ctrl.turn.vx;
    }
    if (work->fA22 == 2) {
        if (work->weapon == 9) {
            lo += work->fA26;
            hi += work->fA26;
        } else {
            lo += v;
            hi += v;
        }
    }
    if (lo < snake_pitch_min) {
        lo = snake_pitch_min;
    }
    if (hi > snake_pitch_max) {
        hi = snake_pitch_max;
    }
    analog = snake_flags_test(work, 0x4000);
    d = 1;
    n = 1;
    if (status & 0x1000) {
        if (analog) {
            n = 64 - stick;
            d = 64;
        }
        v -= view->s[5] * n / d;
    } else if (status & 0x4000) {
        if (analog) {
            n = stick + 64;
            d = 63;
        }
        v += view->s[6] * n / d;
    }
    if (v < lo) {
        v = lo;
    }
    if (v > hi) {
        v = hi;
    }
    work->ctrl.turn.vx = v;
}

// First-person turn from the pad (left and right).
void snake_look_turn(snake_work *work)
{
    int status;
    int v;
    unsigned char analog;
    unsigned char n;
    int d;

    status = work->pad->status;
    if (status & 0xA000) {
        v = work->ctrl.turn.vy;
        analog = snake_flags_test(work, 0x4000);
        d = 1;
        n = 1;
        if (status & 0x8000) {
            if (analog) {
                n = 64 - work->pad->raw[2];
                d = 64;
            }
            v += work->view.s[8] * n / d;
        } else {
            if (analog) {
                n = work->pad->raw[2] + 64;
                d = 63;
            }
            v -= work->view.s[7] * n / d;
        }
        work->ctrl.turn.vy = v;
    }
}

// First-person routine while standing: the look, the leaning, button 0x40 to crouch or stand.
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
void snake_look_default(snake_work *work, int time)
{
    int press;
    int se;

    if (snake_status_test(2)) {
        snake_first_person_off(work);
        snake_target_off(work, 0);
        snake_set_state(work, snake_state_crawlspace_pass);
        return;
    }
    press = work->pad->press;
    snake_status_clear(16);
    snake_set_action(work, snake_stance_action(work, work->fA22), 4);
    if (!(work->pad->status & 0x10)) {
        snake_first_person_off(work);
        snake_set_state(work, snake_stance_states[work->fA22]);
        return;
    }
    if (snake_look_lean(work)) {
        return;
    }
    snake_look_pitch(work);
    snake_look_turn(work);
    if (press & 0x40) {
        switch (work->fA22) {
        case 0:
            snake_set_state(work, snake_state_crouch);
            return;
        case 2:
            if (snake_no_room(work, 1, 0, -622, 1500)) {
                return;
            }
        default:
            if (snake_no_room(work, 0, 0, 0, 1500)) {
                return;
            }
            work->ctrl.turn.vy = work->ctrl.rot.vy;
            se = 8;
            snake_status_clear(96);
            if (snake_status_test(0x1000000)) {
                se = 183;
            }
            sound_play_at(&work->ctrl.pos, se);
            snake_set_state(work, snake_state_stand);
            break;
        }
    }
}

// First-person routine against a wall.
void snake_look_wall(snake_work *work, int time)
{
    int status;
    int press;

    status = work->pad->status;
    press = work->pad->press;
    if (!(work->pad->status & 0x10)) {
        snake_first_person_off(work);
        work->fA34 = 2;
        return;
    }
    if (snake_status_test(16)) {
        snake_status_clear(16);
        snake_set_action(work, (work->fA22 == 0) ? work->actions[0][4] : work->actions[0][5], 4);
    }
    if ((press & 0xF000) || !(status & 0xF000)) {
        snake_status_clear(0x10000);
        work->fA24 = 450;
        snake_set_state(work, snake_stance_states[work->fA22]);
        camera_trap_clear();
        return;
    }
    if (snake_look_lean(work)) {
        return;
    }
    if (press & 0x40) {
        if (work->fA22 == 0) {
            snake_set_state(work, snake_state_wall_crouch);
        } else {
            snake_status_clear(32);
            snake_set_state(work, snake_state_wall_stand);
        }
    }
}

// First-person routine with status bit 2.
void snake_look_crawlspace(snake_work *work, int time)
{
    snake_status_clear(16);
    if (!snake_status_test(2)) {
        work->fA52 = 0;
        snake_status_clear(0x8009);
        snake_target_off(work, 0);
        snake_set_state(work, snake_state_crawlspace_pass);
        return;
    }
    snake_set_action(work, work->actions[0][3], 4);
    if (!(work->pad->status & 0x10)) {
        work->fA52 = 0;
        snake_status_clear(0x8009);
        snake_set_state(work, snake_state_crawlspace_lie);
    }
    snake_look_pitch(work);
    snake_look_turn(work);
}

// First-person routine of the hit states: the camera's eye 320 higher.
void snake_look_hit(snake_work *work, int time)
{
    if (!(work->pad->status & 0x10)) {
        snake_first_person_off(work);
    }
    if (work->state == snake_state_down && (work->pad->press & ~0x10)) {
        snake_down_get_up(work);
    }
    camera_subject.v.eye.vy += 320;
    snake_view_from_head(work);
}

// First-person routine with an item.
void snake_look_box(snake_work *work, int time)
{
    snake_status_clear(16);
    if (work->state != snake_state_box && work->body.head.action_state != 0) {
        snake_set_action(work, work->actions[6][2], 4);
    }
    if (!(work->pad->status & 0x10)) {
        snake_first_person_off(work);
        work->ctrl.turn.vx = 0;
    } else {
        snake_look_pitch(work);
        snake_look_turn(work);
    }
}

// First-person routine of snake_state_sneeze.
void snake_look_sneeze(snake_work *work, int time)
{
    if (!(work->pad->status & 0x10)) {
        if (snake_status_test(2)) {
            work->fA52 = 0;
            snake_status_clear(0x8009);
        } else {
            snake_first_person_off(work);
        }
    }
    if (!snake_status_test(2)) {
        snake_view_from_head(work);
    }
}

// State: list 0 entry 1, routine snake_routine_aim.
void snake_state_aim(snake_work *work, int time)
{
    if (time == 0) {
        work->f9C4 = snake_routine_aim;
        work->f9C8 = snake_routine_none;
        snake_set_action(work, work->actions[0][1], 4);
        snake_status_clear(16);
    }
}

// State: list 1 entry 1, routine snake_routine_aim_walk_start.
void snake_state_aim_walk_start(snake_work *work, int time)
{
    if (time == 0) {
        work->f9C4 = snake_routine_aim_walk_start;
        work->f9C8 = snake_routine_none;
        snake_status_set(16);
        snake_set_action(work, work->actions[1][1], 4);
    }
}

// State: list 1 entry 0, routine snake_routine_aim_walk.
void snake_state_aim_walk(snake_work *work, int time)
{
    if (time == 0) {
        work->f9C4 = snake_routine_aim_walk;
        work->f9C8 = snake_routine_none;
        snake_status_set(16);
        snake_set_action(work, work->actions[1][0], 4);
    }
}

// State: list 4 entry 4 (fA34 1 with no ammunition); after 24 frames standing.
void snake_state_nikita(snake_work *work, int time)
{
    if (time == 0) {
        work->f9C4 = snake_routine_none;
        work->f9C8 = snake_routine_none;
        snake_set_action(work, work->actions[4][4], 4);
        snake_set_override(work, 0, 4, 0);
        if (*work->f914 == 0) {
            work->fA34 = 1;
        }
    }
    if (work->body.head.action_state != 0) {
        snake_set_action(work, work->actions[4][0], 4);
    }
    if (work->fA34 != 0) {
        snake_status_clear(0x200000);
    } else if (time < 24) {
        return;
    } else if (time == 24) {
        snake_status_clear(0x200000);
    }
    if (rmissile.guided == 0) {
        snake_flags_clear(work, 4);
        snake_set_state(work, snake_state_stand);
    }
}

// State: the PSG1's view (routine snake_routine_psg1), reached in steps by the stance (fA36).
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
void snake_state_psg1(snake_work *work, int time)
{
    MATRIX m;

    if (time == 0) {
        work->fA40.pad = 0;
        work->fA48.pad = 0;
        work->f9C4 = snake_routine_psg1;
        work->f9C8 = snake_routine_psg1;
        snake_status_clear(16);
        snake_target_off(work, 0);
        D_800B9F7A = 0;
        work->fA1C = 1;
        switch (work->fA22) {
        case 0:
            snake_set_action(work, work->actions[0][2], 4);
            work->fA28.vy = -128;
            work->fA36 = 0;
            break;
        case 1:
            work->fA36 = 1;
            break;
        case 2:
            work->fA36 = 3;
            break;
        }
    }
    if (work->fA36 < 3) {
        snake_status_set(0x8000);
    }
    switch (work->fA36) {
    case 0:
        if (time == 4) {
            work->fA36 = 1;
        }
        break;
    case 1:
        snake_status_set(32);
        work->fA22 = 1;
        snake_set_action(work, work->actions[2][0], 4);
        work->fA36 = 2;
        work->ctrl.skip |= 2;
        break;
    case 2:
        if (work->m.a.frame == 7) {
            work->ctrl.skip &= ~2;
        }
        if (work->body.head.action_state != 0) {
            work->fA36 = 3;
            snake_status_set(64);
            work->fA22 = 2;
        }
        break;
    case 3:
        snake_first_person_on(work);
        snake_status_clear(0x8020);
        snake_target_on(work);
        work->ctrl.turn.vx = work->fA26;
        snake_set_action(work, work->actions[4][0], 4);
        work->fA36 = 4;
        break;
    default:
        geom_set_matrix(&work->body.head.objs->parts[4].world);
        geom_move(&snake_psg1_eye);
        ReadRotMatrix(&m);
        work->fA5C.vx = m.t[0];
        work->fA5C.vy = m.t[1];
        work->fA5C.vz = m.t[2];
        if (snake_status_test(0x800000) && D_800B9F7A != 0) {
            camera_subject.v.eye.vy += rand_below(16) * work->fA20;
        }
        break;
    }
}

// State: list 4 entry 0, routine snake_routine_stinger, stance 0.
void snake_state_stinger(snake_work *work, int time)
{
    if (time == 0) {
        work->f9C4 = snake_routine_stinger;
        work->f9C8 = snake_routine_stinger;
        snake_set_action(work, work->actions[4][0], 4);
        work->fA22 = 0;
        snake_status_clear(0x8060);
    }
}

// State: refused (sound 35) with bakudan_count at 16; else list 4 entry 5, snake_tilt_to_slope each frame.
void snake_state_c4_floor(snake_work *work, int time)
{
    if (time == 0) {
        if (bakudan_count >= 16) {
            snake_flags_clear(work, 4);
            snake_set_state(work, snake_state_stand);
            sound_play_with(0, 63, 35);
            return;
        }
        work->f9C4 = snake_routine_c4_floor;
        work->f9C8 = snake_routine_none;
        snake_set_action(work, work->actions[4][5], 4);
    }
    snake_tilt_to_slope(work);
}

// State: refused with bakudan_count at 16; else moves to f8E4's target and at frame 6 bakudan_new
// on it (as bomb.s calls it), f910 5.
void snake_state_c4_target(snake_work *work, int time)
{
    SVECTOR *v;
    target *t;

    v = &work->f8E8;
    if (time == 0) {
        if (bakudan_count >= 16) {
            snake_flags_clear(work, 4);
            snake_set_state(work, snake_state_stand);
            work->f8E4->damaged &= ~0x40;
            work->f8E4 = 0;
            return;
        }
        work->f9C4 = snake_routine_none;
        work->f9C8 = snake_routine_none;
        snake_set_action(work, work->actions[4][6], 4);
        t = work->f8E4;
        geom_transform(&snake_c4_target_at, v, 1);
        vec_sub(&t->center, v, v);
        v->vx /= 4;
        v->vy /= 4;
        v->vz /= 4;
    }
    if (time < 4) {
        vec_add(&work->ctrl.step, v, &work->ctrl.step);
    }
    if (time == 6) {
        sound_play_at(&work->ctrl.pos, 49);
        bakudan_new((MATRIX *)work->f8E4->c4, &snake_c4_target_offset, 1, 1, work->f8E4);
        work->f910 = 5;
        work->f8E4->damaged &= ~0x40;
        work->f8E4 = 0;
    }
    if (work->body.head.action_state != 0) {
        snake_flags_clear(work, 4);
        snake_set_state(work, snake_state_stand);
    }
}

// Override state of the weapon: f910 3 at frame 6 (stance 0) or 14 (stance 1), snake_place_rec the wall's record.
void snake_unique_c4_wall(snake_work *work, int time)
{
    int stance;

    stance = work->fA22;
    work->ctrl.turn.vy = snake_wall_dir;
    if (time == 0) {
        snake_set_override(work, (stance == 0) ? work->actions[4][6] : work->actions[4][7], 4, 0xFFFF);
    }
    if ((stance == 0 && time == 6) || (stance == 1 && time == 14)) {
        work->f910 = 3;
        snake_place_rec = (int)snake_slide_rec;
    }
    if (work->body.head.override_state != 0 || work->body.head.override == 0) {
        snake_set_override(work, 0, 4, 0);
        snake_flags_clear(work, 256);
        work->f9BC = 0;
    }
}

// State: refused (sound 35) with 64 targets or jirai_count 8; else the parts' extra turns cleared.
void snake_state_claymore(snake_work *work, int time)
{
    int count;
    target *table;
    int i;

    if (time == 0) {
        snake_status_clear(16);
        target_get_table(&count, &table);
        if (jirai_count == 8 || count == 64) {
            snake_set_state(work, snake_state_stand);
            sound_play_with(0, 63, 35);
            snake_flags_clear(work, 4);
            return;
        }
        work->f9C4 = snake_routine_claymore;
        work->f9C8 = snake_routine_none;
        snake_set_action(work, work->actions[4][0], 4);
        for (i = 0; i < 16; i++) {
            work->adjust[i] = zero_vector;
        }
        GM_ConfigMotionAdjust(&work->body.head, work->adjust);
        snake_flags_set(work, 0x2000000);
    }
    snake_tilt_to_slope(work);
}

// Routine of snake_state_aim: turns to snake_pad_dir, or to snake_state_aim_turn (snake_can_turn_state).
void snake_routine_aim(snake_work *work, int time)
{
    int status;
    int d;

    if (!snake_status_test(2048)) {
        snake_set_override(work, 0, 4, 0);
        snake_set_state(work, snake_state_stand);
        return;
    }
    if (snake_pad_dir < 0) {
        snake_set_action(work, work->actions[0][1], 4);
        return;
    }
    status = work->pad->status;
    if (snake_angle_side(work->ctrl.turn.vy, snake_pad_dir) == 3) {
        if (snake_can_turn_state(work)) {
            work->fA50 = snake_pad_dir;
            snake_set_state(work, snake_state_aim_turn);
            return;
        }
    }
    if ((status & 0x40) || (work->weapon_kind & 8)) {
        if (work->fA34 > 0) {
            work->fA34--;
        }
        if (work->fA34 != 0) {
            return;
        }
        d = angle_dist(work->ctrl.turn.vy, snake_pad_dir);
        if (d > 256) {
            work->fA34 = d / 1024 + 1;
        } else {
            snake_set_state(work, snake_state_aim_walk_start);
        }
        work->ctrl.turn.vy = snake_pad_dir;
        return;
    }
    snake_turn_in_place(work);
}

// Routine of snake_state_aim_walk_start.
void snake_routine_aim_walk_start(snake_work *work, int time)
{
    if (time == 2 && snake_pad_dir >= 0) {
        snake_set_state(work, snake_state_aim_walk);
        return;
    }
    if (work->body.head.action_state != 0) {
        snake_status_clear(16);
        snake_set_state(work, snake_state_aim);
    }
}

// Routine of snake_state_aim_walk (5 frames without the pad end it).
void snake_routine_aim_walk(snake_work *work, int time)
{
    int v;

    if (!snake_status_test(2048)) {
        snake_set_override(work, 0, 4, 0);
        snake_set_state(work, snake_state_walk);
        return;
    }
    if (snake_pad_dir < 0 || (!(work->weapon_kind & 8) && !(work->pad->status & 0x40))) {
        if (++work->fA36 >= 5) {
            snake_status_clear(16);
            snake_set_state(work, snake_state_aim);
            return;
        }
    } else {
        work->fA36 = 0;
    }
    if (snake_pad_dir < 0) {
        v = work->ctrl.turn.vy;
    } else {
        v = snake_away_from_wall(work, snake_pad_dir);
    }
    work->ctrl.turn.vy = v;
    snake_lean_turn(work, v);
}

// Turns parts 2, 6 and 7 toward a target (homing_find_within), within 64 of the last pitch a frame.
void snake_auto_aim(snake_work *work)
{
    int dir;
    int pitch;
    int d;

    homing_find_within(&work->body.head.objs->parts[6].world, work->ctrl.rot.vy, &dir, &pitch,
                       work->ctrl.map->bits, work->f890, work->f892);
    d = work->adjust[2].vx - pitch;
    if (d > 64) {
        pitch = work->adjust[2].vx - 64;
    } else if (d < -64) {
        pitch = work->adjust[2].vx + 64;
    }
    work->adjust[2].vx = pitch;
    work->adjust[6].vx = pitch;
    work->adjust[7].vx = pitch * 3 / 2;
    if (snake_pad_dir < 0 && dir >= 0) {
        work->ctrl.turn.vy = dir;
    }
}

// Weapon press state: list 4 entry 1, the magazine filled (gamed_mag_size, gamed_mag_rounds).
void snake_weapon_reload(snake_work *work, int time)
{
    int mask;
    int size;
    int rounds;

    mask = snake_status_test(16) ? 1022 : 0xFFFF;
    if (time == 0) {
        GM_ConfigMotionAdjust(&work->body.head, 0);
        anime_magazine_drop(&work->body.head.objs->parts[4].world);
        snake_set_override(work, work->actions[4][1], 4, mask);
        size = gamed_mag_size;
        rounds = D_800B7534.ammo[work->weapon];
        if (size > 0 && size < rounds) {
            rounds = size;
        }
        gamed_mag_size = size;
        gamed_mag_rounds = rounds;
    }
    snake_set_mask(work, mask);
    if (time == 16) {
        sound_play_at(&work->ctrl.pos, 47);
    }
    if (work->body.head.override_state != 0) {
        if (!(work->pad->status & 0x80)) {
            snake_status_clear(2048);
            snake_set_override(work, 0, 4, 0);
            snake_set_state(work, snake_state_stand);
            work->f908 = snake_weapon_raise;
        } else {
            work->f908 = snake_weapon_fire;
        }
        work->f90C = 0;
        work->f922 = 0;
        work->f920 = 0;
    }
}

// Weapon press state: f910 bit 2 on the press (kind bit 1) or the release; empty, f99C 4.
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
void snake_weapon_fire(snake_work *work, int time)
{
    int mask;
    int kind;
    int fire;
    int n;
    int status;
    int release;

    mask = snake_status_test(16) ? 1022 : 0xFFFF;
    kind = work->weapon_kind;
    fire = 0;
    if (time == 0) {
        snake_set_override(work, work->actions[4][0], 4, mask);
        sound_play_at(&work->ctrl.pos, 9);
        fire = work->fA34;
        work->f920 = 0;
        if (kind & 2) {
            GM_ConfigMotionAdjust(&work->body.head, work->adjust);
        }
    }
    snake_set_mask(work, mask);
    if (gamed_mag_rounds == 0 && gamed_mag_size != 0 && D_800B7534.ammo[work->weapon] > 0) {
        work->f908 = snake_weapon_reload;
        work->f90C = 0;
        work->f922 = 0;
        work->f920 = 0;
        return;
    }
    if (kind & 2) {
        snake_auto_aim(work);
    }
    status = work->pad->status;
    release = work->pad->release;
    n = 1;
    if (kind & 1) {
        if (status & 0x80) {
            fire = 1;
        }
    } else if (release & 0x80) {
        fire = 1;
    }
    if ((GM_GameStatus & 0x10000000) || snake_status_test(0x20000000) || display_hold > 0) {
        fire = 0;
    }
    if (fire) {
        n |= 2;
    }
    work->f910 = n;
    switch (work->f920) {
    case 0:
        if (n & 2) {
            if (*work->f914 == 0) {
                work->f99C = 4;
                if (kind & 1) {
                    work->f920 = 2;
                    break;
                }
            }
            work->f920 = 1;
            snake_set_override(work, work->actions[4][4], 2, mask);
            if (kind & 0x80) {
                snake_status_clear(2064);
                if (rmissile.on != 0) {
                    sound_play_with(0, 63, 35);
                    work->f910 &= ~2;
                    snake_set_override(work, 0, 4, 0);
                    snake_set_state(work, snake_state_stand);
                    return;
                }
                snake_flags_set(work, 4);
                snake_status_set(0x200000);
                snake_set_state(work, snake_state_nikita);
                return;
            }
        }
        break;
    case 1:
        if (work->body.head.override_state != 0) {
            if (!(kind & 1)) {
                work->f920 = 0;
                snake_set_override(work, work->actions[4][0], 2, mask);
            } else if (*work->f914 == 0) {
                work->f99C = 4;
                work->f920 = 2;
                snake_set_override(work, work->actions[4][0], 2, mask);
            }
        }
        break;
    case 2:
        work->f910 = n & ~2;
        break;
    }
    if (!(status & 0x80)) {
        if (++work->f922 >= 5 || (kind & 1)) {
            work->f908 = snake_weapon_raise;
            work->f90C = 0;
            work->f922 = 0;
            work->f920 = 0;
            GM_ConfigMotionAdjust(&work->body.head, 0);
            snake_status_clear(2048);
        }
    } else {
        work->f922 = 0;
    }
}

// Routine of the PSG1: its reload, the view's speeds, the sway from the root turn, a vibration
// every 32 frames (48 while var_link[73] counts) and sound 10 two frames later.
void snake_routine_psg1(snake_work *work, int time)
{
    int n;
    int rounds;
    short keys;
    SVECTOR *rot;
    int a;
    int cur;
    int size;
    int rx;
    int ry;

    if (work->fA36 < 3) {
        return;
    }
    n = 1;
    if (work->fA30 != 0) {
        if (--work->fA30 != 4) {
            return;
        }
        sound_play_at(&work->ctrl.pos, 47);
        rounds = D_800B7534.ammo[9];
        size = 5;
        if (size < rounds) {
            rounds = size;
        }
        gamed_mag_size = size;
        gamed_mag_rounds = rounds;
    }
    if (gamed_mag_rounds == 0 && D_800B7534.ammo[9] > 0) {
        work->fA30 = 24;
        return;
    }
    if ((work->pad->release & 0x80) && !(GM_GameStatus & 0x10000000) && !snake_status_test(0x20000000) &&
        display_hold == 0) {
        n |= 2;
        if (*work->f914 == 0) {
            work->f99C = 4;
        }
    }
    work->f910 = n;
    keys = work->pad->status & 0xF000;
    if (keys != 0) {
        n = 1;
        if (work->fA48.pad == keys) {
            if (snake_flags_test(work, 0x4000)) {
                n = 3;
            } else {
                if (work->fA40.pad < 10000) {
                    work->fA40.pad++;
                }
                if (work->fA40.pad >= 17) {
                    n = 3;
                }
            }
        } else {
            work->fA40.pad = 0;
            work->fA48.pad = keys;
        }
        work->view.s[0] = 1;
        work->view.s[3] = 120;
        work->view.s[4] = 120;
        work->view.s[5] = n;
        work->view.s[6] = n;
        work->view.s[7] = n;
        work->view.s[8] = n;
        snake_look_pitch(work);
        snake_look_turn(work);
        snake_view_reset(work);
    } else {
        work->fA48.pad = 0;
        work->fA40.pad = 0;
    }
    rot = work->body.head.objs->rots;
    rx = rot->vx;
    ry = rot->vy;
    if (work->body.head.action == 122) {
        work->ctrl.turn.vy += ry - work->f920;
        work->ctrl.turn.vx += rx - work->f922;
    }
    work->f920 = ry;
    work->f922 = rx;
    if (var_link[73] > 0) {
        if (time % 48 == 0) {
            vibrate_new_pattern(snake_vib_psg1_calm, 2);
            work->fA31 = 2;
        } else if (work->fA31 != 0 && --work->fA31 == 0) {
            sound_play_with(0, 63, 10);
        }
    } else if ((time & 31) == 0) {
        vibrate_new_pattern(snake_vib_psg1, 2);
        work->fA31 = 2;
    } else if (work->fA31 != 0 && --work->fA31 == 0) {
        sound_play_with(0, 63, 10);
    }
    cur = work->body.head.action;
    a = work->actions[4][0];
    if (cur == a) {
        if (++work->fA34 == 90) {
            work->fA34 = 0;
            if (var_link[73] <= 0) {
                var_link[13] &= ~4;
                snake_set_action(work, 122, 4);
            }
        }
    } else if (work->body.head.action_state != 0 || (var_link[13] & 4)) {
        snake_set_action(work, a, 4);
    }
}

// Routine of snake_state_stinger: f910 3 on a release with ammunition, else sound 4.
void snake_routine_stinger(snake_work *work, int time)
{
    int n;

    n = 1;
    if ((work->pad->release & 0x80) && !(GM_GameStatus & 0x10000000) && !snake_status_test(0x20000000)) {
        if (*work->f914 > 0) {
            n = 3;
        } else {
            sound_play_at(&work->ctrl.pos, 4);
            work->f99C = 4;
        }
    }
    work->f910 = n;
    if (work->pad->status & 0xF000) {
        work->view.s[0] = 1;
        work->view.s[3] = 512;
        work->view.s[4] = 512;
        work->view.s[5] = 32;
        work->view.s[6] = 32;
        work->view.s[7] = 32;
        work->view.s[8] = 32;
        snake_look_pitch(work);
        snake_look_turn(work);
        snake_view_reset(work);
    }
}

// Weapon press state: override list 4 entry 4; at its frame 7 f910 3; held past frame 12 it starts again.
void snake_weapon_grenade(snake_work *work, int time)
{
    int mask;
    int n;
    int frame;

    mask = snake_status_test(16) ? 1022 : 0xFFFF;
    if (time == 0) {
        snake_set_override(work, work->actions[4][0], 4, mask);
        work->f920 = 0;
        sound_play_at(&work->ctrl.pos, 44);
    }
    snake_set_mask(work, mask);
    n = 1;
    frame = work->m.b.frame;
    switch (work->f920) {
    case 0:
        if (work->body.head.override_state != 0) {
            snake_set_override(work, work->actions[0][0], 1, mask);
            work->f920 = 1;
        }
        break;
    case 1:
        if (!(work->pad->status & 0x80) && display_hold == 0) {
            snake_set_override(work, work->actions[4][4], 1, mask);
            work->f920 = 2;
        }
        break;
    case 2:
        if (frame == 7) {
            n = 3;
            work->f920 = 3;
        }
        break;
    case 3:
        n = 0;
        if (frame >= 12 && (work->pad->status & 0x80)) {
            work->f90C = 0;
            return;
        }
        if (work->body.head.override_state != 0) {
            snake_set_override(work, 0, 4, 0);
            snake_status_clear(0x600800);
        }
        break;
    }
    work->f910 = n;
}

// Routine after snake_state_c4_floor: snake_can_place(128) on a release, list 4 entry 8 on success.
void snake_routine_c4_floor(snake_work *work, int time)
{
    int r;

    work->f910 = 1;
    if (time < 10) {
        return;
    }
    r = work->fA34;
    if (r == 0) {
        snake_turn_to_pad(work);
    }
    if (!(work->pad->status & 0x80) && r == 0 && display_hold == 0) {
        r = snake_can_place(work, 128);
        if (r == 1) {
            snake_set_action(work, work->actions[4][8], 1);
            work->fA34 = 1;
            work->f910 |= 2;
        } else if (r == 2) {
            sound_play_with(0, 63, 35);
        }
    }
    if ((r == 1 && work->body.head.action_state != 0) || r == 2) {
        snake_flags_clear(work, 4);
        snake_set_state(work, snake_state_stand);
    }
    work->fA28.vy = -100;
}

// Routine after snake_state_claymore: f928 shown at part 4 with its v moving; snake_can_place(64) on a release.
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
void snake_routine_claymore(snake_work *work, int time)
{
    int r;
    int v;
    int u;
    int i;
    int u2;
    dg_texture *tex;
    POLY_GT4 *pk;

    work->f910 = 1;
    if (time < 10) {
        return;
    }
    r = work->fA34;
    if (r == 0) {
        snake_turn_to_pad(work);
        work->f928->groups = dg_shown_groups;
        work->f928->flags &= ~0x100;
        geom_read_matrix_2(&work->f928->world);
        if (!(work->pad->status & 0x80) && display_hold == 0) {
            r = snake_can_place(work, 64);
            if (r == 1) {
                snake_set_action(work, work->actions[4][4], 1);
                work->fA34 = 1;
                work->f910 |= 2;
            } else if (r == 2) {
                sound_play_with(0, 63, 35);
            }
        }
    }
    v = gv_frame_count & 0x3F;
    if (v > 32) {
        v = 64 - v;
    }
    pk = (POLY_GT4 *)work->f928->packs[gv_frame_count & 1];
    tex = work->f924;
    u = tex->u;
    u2 = u + 63;
    v += tex->v;
    for (i = 0; i < 2; i++) {
        pk->u0 = u;
        pk->v0 = v;
        pk->u1 = u2;
        pk->v1 = v;
        pk->u2 = u;
        pk->v2 = v;
        pk->u3 = u2;
        pk->v3 = v;
        pk++;
    }
    if ((r == 1 && work->body.head.action_state != 0) || r == 2) {
        snake_flags_clear(work, 0x2000004);
        work->f928->flags |= 0x100;
        snake_set_state(work, snake_state_stand);
        GM_ConfigMotionAdjust(&work->body.head, 0);
        for (i = 0; i < 16; i++) {
            work->adjust[i] = zero_vector;
        }
    }
    work->fA28.vy = -100;
}

// State: list 4 entry 4 or 5 by the reach (snake_reach_target, snake_reach_throw); moves toward f8E4's target.
void snake_state_throw(snake_work *work, int time)
{
    snake_hit *h;
    int far;
    int action;
    target *t;
    SVECTOR *v;

    if (time == 0) {
        h = snake_reach_throw;
        far = 0;
        work->f9C4 = snake_routine_none;
        work->f9C8 = snake_routine_none;
        action = work->actions[4][4];
        if (!snake_reach_target(work, h)) {
            h++;
            action = work->actions[4][5];
            if (!snake_reach_target(work, h)) {
                work->fA34 = 1;
                far = 1;
                action = work->actions[0][1];
            }
        }
        snake_status_clear(16);
        snake_set_action(work, action, 4);
        work->f8F8 = work->ctrl.rot;
        work->f8F8.vy += 2048;
        v = &work->f8E8;
        if (!far) {
            t = work->f8E4;
            geom_transform(&h->pos, v, 1);
            vec_sub(&t->center, v, v);
            v->vx /= 4;
            v->vy /= 4;
            v->vz /= 4;
        } else {
            *v = zero_vector;
        }
    }
    if (time < 4) {
        vec_add(&work->ctrl.step, &work->f8E8, &work->ctrl.step);
    }
    if (work->body.head.action_state != 0 || (work->fA34 == 1 && time == 4)) {
        snake_release_held(work, 2);
        snake_flags_clear(work, 4);
        snake_set_state(work, snake_state_stand);
    }
}

// State: list 4 entry 2, routine snake_routine_punch.
void snake_state_punch(snake_work *work, int time)
{
    if (time == 0) {
        work->f9C4 = snake_routine_punch;
        work->f9C8 = snake_routine_none;
        snake_status_clear(16);
        snake_set_action(work, work->actions[4][2], 1);
        work->fA34 = 0;
        snake_flags_set(work, 48);
    }
}

// State: f8E4's target placed in front (snake_grab_offset) when in reach (snake_reach_grab).
void snake_state_grab(snake_work *work, int time)
{
    int far;
    SVECTOR *v;
    target *t;
    int action;

    if (time == 0) {
        work->f900 = 0;
        work->f9C4 = snake_routine_none;
        work->f9C8 = snake_routine_none;
        snake_status_clear(16);
        far = 0;
        work->fA50 = 0;
        if (!snake_reach_target(work, &snake_reach_grab)) {
            far = 1;
            work->fA34 = 1;
        }
        v = &work->f8E8;
        if (!far) {
            t = work->f8E4;
            t->f2A--;
            geom_place(&t->center, &work->ctrl.rot);
            geom_transform(&snake_grab_offset, v, 1);
            geom_place(&work->ctrl.pos, &work->ctrl.rot);
            vec_sub(v, &work->ctrl.pos, v);
            v->vx /= 4;
            v->vy /= 4;
            v->vz /= 4;
            action = work->actions[6][0];
        } else {
            *v = zero_vector;
            action = work->actions[0][1];
        }
        snake_set_action(work, action, 4);
    }
    if (time < 4) {
        work->f900++;
        vec_add(&work->ctrl.step, &work->f8E8, &work->ctrl.step);
        return;
    }
    if (work->fA34 != 0) {
        snake_flags_clear(work, 4);
        snake_set_state(work, snake_state_stand);
    } else {
        work->body_target->size.vx = 150;
        snake_set_state(work, snake_state_hold);
    }
}

// State: list 6 entry 0; the target's hit_kind set to it.
void snake_state_hold(snake_work *work, int time)
{
    int action;

    if (time == 0) {
        work->f9C4 = snake_routine_hold;
        work->f9C8 = snake_routine_none;
        action = work->actions[6][0];
        snake_set_action(work, action, 4);
        work->f8E4->hit_kind = action;
    }
}

// State: list 4 entry 6 on a press; the target's hit_kind set to it.
void snake_state_choke(snake_work *work, int time)
{
    int action;

    if (time == 0 || (work->pad->press & 0x80)) {
        work->body.head.action = -1;
        work->f9C4 = snake_routine_choke;
        work->f900 = 0;
        work->f9C8 = snake_routine_none;
        action = work->actions[4][6];
        snake_set_action(work, action, 4);
        work->f8E4->hit_kind = action;
    }
}

// State: list 4 entry 7; the target's taken 5 and f2A lowered.
void snake_state_choke_end(snake_work *work, int time)
{
    target *t;
    int action;

    if (time == 0) {
        t = work->f8E4;
        action = work->actions[4][7];
        work->f9C4 = snake_routine_none;
        work->f9C8 = snake_routine_none;
        snake_set_action(work, action, 4);
        t->hit_kind = action;
        t->taken = 5;
        t->f2A--;
        work->fA50 = 0;
    }
    if (work->body.head.action_state != 0) {
        snake_release_held(work, 2);
        snake_set_state(work, snake_state_stand);
        snake_flags_clear(work, 4);
    }
}

// State: list 6 entry 1 while button 0x80 is held and the target lives (90 frames).
void snake_state_drag(snake_work *work, int time)
{
    int action;
    int n;

    if (time == 0) {
        work->f9C4 = snake_routine_none;
        work->f9C8 = snake_routine_none;
        action = work->actions[6][1];
        snake_status_set(16);
        snake_set_action(work, action, 4);
        work->f8E4->hit_kind = action;
    }
    n = ++work->f900;
    if (snake_pad_dir < 0 || !(work->pad->status & 0x80) || work->f8E4->life <= 0 || n >= 90 ||
        work->f8E4->attacked == 0) {
        snake_status_clear(16);
        snake_set_state(work, snake_state_hold);
    } else {
        work->ctrl.turn.vy = snake_pad_dir + 2048;
    }
}

// State: list 6 entry 6, then standing.
void snake_state_let_go(snake_work *work, int time)
{
    if (time == 0) {
        work->f9C4 = snake_routine_none;
        work->f9C8 = snake_routine_none;
        snake_set_action(work, work->actions[6][6], 4);
    }
    if (work->body.head.action_state != 0) {
        snake_set_state(work, snake_state_stand);
    }
}

// Standing again, flags 52 cleared.
void snake_punch_end(snake_work *work)
{
    snake_set_state(work, snake_state_stand);
    snake_flags_clear(work, 52);
}

// Routine of snake_state_punch: hits at frames 4, 11 and 22 (snake_punch_hit), each with a sound and a
// noise; press bit 0x20 again to go on.
void snake_routine_punch(snake_work *work, int time)
{
    int dir;
    int pitch;

    if (time == 0) {
        homing_find_within(&work->body.head.objs->parts[6].world, work->ctrl.rot.vy, &dir, &pitch,
                           work->ctrl.map->bits, 2000, 1024);
        if (dir >= 0) {
            work->ctrl.turn.vy = dir;
        }
    }
    if (time == 4) {
        snake_punch_hit(work, &snake_punch_1, 3);
        snake_hit_sound(work, 56);
        snake_noise(4, 2, &work->ctrl.pos);
    }
    if (time == 6) {
        if (!(work->fA34 & 0x20)) {
            snake_punch_end(work);
            return;
        }
        work->fA34 &= ~0x20;
    }
    if (time == 11) {
        snake_punch_hit(work, &snake_punch_2, 3);
        snake_hit_sound(work, 56);
        snake_noise(4, 2, &work->ctrl.pos);
    }
    if (time == 13) {
        if (!(work->fA34 & 0x20)) {
            snake_punch_end(work);
            return;
        }
        work->fA34 = 0;
    }
    if (time == 22) {
        snake_punch_hit(work, &snake_punch_3, 4);
        snake_hit_sound(work, 57);
        snake_noise(4, 2, &work->ctrl.pos);
    }
    if (work->body.head.action_state == 0) {
        work->fA34 |= work->pad->press;
        if (!(work->pad->press & 0x40)) {
            return;
        }
    }
    snake_punch_end(work);
}

// Routine of snake_state_hold: let go after 90 frames or without the target; press 0x80 to snake_state_choke.
void snake_routine_hold(snake_work *work, int time)
{
    target *t;
    int n;
    int press;
    int status;

    t = work->f8E4;
    n = ++work->f900;
    if (t->life <= 0 || n >= 90 || t->attacked == 0) {
        snake_release_held(work, 2);
        snake_set_state(work, snake_state_let_go);
        snake_flags_clear(work, 4);
        return;
    }
    press = work->pad->press;
    status = work->pad->status;
    if (press & 0x80) {
        snake_set_state(work, snake_state_choke);
        return;
    }
    if (!(status & 0x80)) {
        if (++work->fA34 >= 9) {
            snake_release_held(work, 2);
            snake_set_state(work, snake_state_let_go);
            snake_flags_clear(work, 4);
        }
        return;
    }
    work->fA34 = 0;
    if (snake_pad_dir >= 0) {
        snake_set_state(work, snake_state_drag);
    }
}

// Routine of snake_state_choke: each press lowers f2A; at 10 (fA50) snake_state_choke_end.
void snake_routine_choke(snake_work *work, int time)
{
    if (time == 0 || (work->pad->press & 0x80)) {
        work->f8E4->f2A--;
        if (++work->fA50 >= 10) {
            vibrate_new_pattern(snake_vib_choke, 1);
            vibrate_new_pattern(snake_vib_choke_2, 2);
            snake_set_state(work, snake_state_choke_end);
            return;
        }
    }
    if (work->body.head.action_state != 0 || work->f8E4->attacked == 0) {
        snake_set_state(work, snake_state_hold);
    }
}

// The player's frame: walls, pad, hits, the script's events, the state and its routines, the
// weapon's and the unique press states, the messages' status bits.
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
void snake_frame(snake_work *work)
{
    int h;
    int t;
    void *f;

    work->f798 = work->ctrl.height;
    h = work->body.head.height;
    work->ctrl.height = h;
    if (h < 500) {
        h = 500;
    }
    if (h > 700) {
        h = 700;
    }
    work->body_target->size.vy = h;
    if (work->fA28.vy < 0 && work->ctrl.level_hit != 0) {
        work->fA28.vy = 0;
    }
    work->fA28.vy -= 32;
    if (snake_status_test(128)) {
        return;
    }
    if (snake_status_test(0x20000000)) {
        work->pad = &snake_no_pad;
    }
    work->f910 = 0;
    work->ctrl.turn.vz = 0;
    snake_flags_clear(work, 0x4000);
    {
        pad_state *pad;
        unsigned char *b;
        int i;

        pad = work->pad;
        if (pad->analog != 0 && (pad->status & 0xF000)) {
            b = &pad->raw[2];
            for (i = 0; i < 2; i++, b++) {
                if (*b < 64 || *b > 192) {
                    snake_flags_set(work, 0x4000);
                    break;
                }
            }
        }
    }
    {
        SVECTOR *old;
        int n;
        int dir;

        old = snake_slide_wall;
        snake_wall = 0;
        snake_wall_press = 0;
        snake_slide_rec = 0;
        snake_slide_wall = 0;
        snake_wall_dir = -1;
        snake_slide_dir = -1;
        snake_slide_last = old;
        work->f79C = 0;
        snake_pad_dir = work->pad->dir;
        n = work->ctrl.touch;
        dir = snake_pad_dir;
        if (n > 0) {
            snake_take_wall(work, 0);
            if (dir >= 0) {
                int sel;

                if (n != 1) {
                    int d1;
                    int a;

                    d1 = vec_dir(&work->ctrl.walls[1]);
                    a = angle_dist(dir, snake_wall_dir);
                    if (angle_dist(dir, d1) < a) {
                        snake_take_wall(work, 1);
                    }
                }
                sel = snake_pick_wall(work);
                if (sel == -1) {
                    snake_slide_wall = 0;
                    snake_slide_dir = sel;
                } else {
                    int a;

                    if (sel != 2) {
                        snake_slide_wall = &work->ctrl.walls[sel];
                        snake_slide_dir = vec_dir(snake_slide_wall);
                        snake_slide_rec = work->ctrl.segs[sel];
                    }
                    a = angle_diff_signed(dir, snake_slide_dir);
                    if (a >= -896 && a <= 896) {
                        snake_wall_press = 1;
                        if (a >= 0) {
                            if (a > 256) {
                                snake_wall_press = 4;
                            }
                        } else if (a < -256) {
                            snake_wall_press = 2;
                        }
                    }
                }
            }
        }
    }
    if (!snake_status_test(64)) {
        work->fA26 = 0;
    } else if (snake_floor_hits == 0 || snake_floor_hits->box.h0 == 2) {
        work->fA26 = 0;
        if (!snake_status_test(1)) {
            work->ctrl.turn.vx = 0;
        }
    } else {
        int v;

        v = snake_floor_slope(work, 750);
        if (ABS(v - work->fA26) < 16) {
            v = work->fA26;
        }
        work->fA26 = v;
        if (!snake_status_test(1)) {
            work->ctrl.turn.vx = v;
        }
    }
    if (snake_flags_test(work, 0x200000)) {
        int bits;
        int n;
        message *m;

        bits = work->act.flags;
        if (work->act.fC != 0) {
            int a;

            work->fA24 = work->ctrl.radius = work->ctrl.f38 = 450;
            if (!(bits & 0x4002)) {
                int floor;

                h = work->act.height;
                floor = work->ctrl.floor;
                work->ctrl.height = work->body.head.height - (floor - h);
                work->body.head.objs->world.t[1] = work->ctrl.pos.vy = work->ctrl.height + floor;
                DG_GetLightMatrix2(&work->ctrl.pos, work->light);
            } else if (!(bits & 0x100)) {
                work->ctrl.height = snake_stance_heights[work->fA22];
            }
            work->body.head.height = work->ctrl.height;
            a = work->act.a4;
            if (a >= 0) {
                if (angle_dist(a, work->ctrl.rot.vy) > 1536) {
                    work->ctrl.rot.vy = a;
                }
                work->ctrl.turn.vy = a;
            }
            if (!(bits & 0x80)) {
                GM_ConfigMotionControl(&work->body.head, &work->m, 0x992D, work->a_joints, work->b_joints, &work->ctrl,
                                       work->rots);
                work->body.head.action = -1;
            }
            if (bits & 0x800) {
                snake_set_action(work, snake_stance_action(work, work->fA22), 0);
            }
            work->act.fC = 0;
        }
        for (n = work->n_messages, m = work->messages; n > 0; n--, m++) {
            if (m->data[0] == 0x937A || m->data[0] == 28923 || m->data[0] == 12856 || m->data[0] == 0xBE0A) {
                goto found;
            }
        }
        snake_status_clear(4);
    found:
        snake_flags_clear(work, 0x8200000);
    }
    if (snake_status_test(0x800000)) {
        int n;

        n = work->fA20;
        if (n != 0) {
            n--;
            if (n > 0) {
                if (snake_can_blink(work)) {
                    if (n & 3) {
                        work->body.head.objs->flags &= ~0x80;
                    } else {
                        work->body.head.objs->flags |= 0x80;
                    }
                }
                if (D_800B9F7A != 0 && (!snake_can_be_knocked(work) || (work->item_kind & 2)) &&
                    !snake_flags_test(work, 1)) {
                    D_800B9F2A += rand_around(16) * n;
                }
            } else {
                snake_target_on(work);
            }
            work->fA20 = n;
        } else {
            if (snake_status_test(0x4000000)) {
                work->body.head.objs->flags &= ~0x80;
            }
            if (D_800B9F7A != 0) {
                work->body.head.objs->flags |= 0x80;
            } else {
                work->body.head.objs->flags &= ~0x80;
            }
        }
    } else {
        target *tg;

        tg = work->body_target;
        if (tg->damaged & 6) {
            int kind;
            int heavy;

            kind = tg->hit_kind;
            if (kind == 1 || kind == 3 || kind == 8) {
                heavy = 0;
            } else {
                heavy = 1;
            }
            if (snake_can_be_knocked(work) && (heavy || !(work->item_kind & 2))) {
                work->ctrl.skip &= ~2;
                snake_status_clear(0x210020);
                snake_flags_clear(work, 48);
                snake_flags_clear(work, 256);
                work->f9BC = 0;
                work->fA24 = 450;
                if ((work->weapon_kind & 4) && snake_status_test(2048) && work->f920 != 3) {
                    work->f910 |= 9;
                }
                snake_cancel(work);
                if (work->f908 == snake_weapon_reload) {
                    work->f908 = snake_weapon_raise;
                    work->f90C = 0;
                    work->f922 = 0;
                    work->f920 = 0;
                }
                snake_status_set(0x400100);
                if (!heavy) {
                    if (snake_status_test(512)) {
                        snake_flags_set(work, 4);
                        snake_set_state(work, snake_state_down_hit);
                    } else if (snake_status_test(4096)) {
                        snake_flags_set(work, 32);
                        snake_set_state(work, snake_state_box_hit);
                    } else {
                        snake_set_state(work, snake_state_hit);
                    }
                    sound_play_with(0, 63, 24);
                    vibrate_new_pattern(snake_vib_hit, 1);
                    vibrate_new_pattern(snake_vib_hit_2, 2);
                } else {
                    work->fA28 = tg->hit_push;
                    work->fA28.vx /= 2;
                    work->fA28.vy /= 4;
                    work->fA28.vz /= 2;
                    if (snake_status_test(576)) {
                        if (!snake_status_test(512)) {
                            work->fA50 = 1;
                        }
                        snake_set_state(work, snake_state_down_hit_heavy);
                    } else {
                        snake_set_state(work, snake_state_hit_heavy);
                    }
                    if (work->item_kind & 1) {
                        snake_item_clear(work);
                    }
                    sound_play_with(0, 63, 25);
                    vibrate_new_pattern(snake_vib_heavy_hit, 1);
                    vibrate_new_pattern(snake_vib_heavy_hit_2, 2);
                    snake_first_person_off(work);
                    snake_flags_set(work, 4);
                }
                snake_bleed(work, kind);
            } else {
                snake_target_off(work, 32);
                if (tg->taken > 0) {
                    snake_bleed(work, tg->hit_kind);
                }
                if (kind == 1 || kind == 3) {
                    sound_play_with(0, 63, 24);
                    vibrate_new_pattern(snake_vib_hit, 1);
                    vibrate_new_pattern(snake_vib_hit_2, 2);
                } else {
                    sound_play_with(0, 63, 25);
                    vibrate_new_pattern(snake_vib_heavy_hit, 1);
                    vibrate_new_pattern(snake_vib_heavy_hit_2, 2);
                }
                if (tg->life <= 0 && (gamed_over_state == 0 || gamed_over_state == -1)) {
                    int se;

                    if (snake_status_test(66)) {
                        se = 125;
                    } else {
                        se = 128;
                        work->ctrl.rot.vx = 0;
                        work->ctrl.turn.vx = 0;
                    }
                    if (snake_status_test(512)) {
                        se = (work->fA50 == 1) ? 126 : 127;
                    }
                    sound_play_with(0, 63, 26);
                    snake_game_over(work, se);
                }
            }
            snake_hit_clear(tg);
            if (D_800B9F7A != 0) {
                work->ctrl.turn.vy += rand_around(512);
            }
        } else if (tg->damaged & 0x80) {
            snake_hit_clear(tg);
        }
    }
    if (var_link[13] & 1) {
        if (!(GM_GameStatus & 0xD0000000) && !snake_status_test(0x20000000) && work->fA58 < 900) {
            work->fA58++;
        }
        if (snake_is_idle(work) && work->fA58 == 900) {
            work->fA58 = 0;
            snake_set_state(work, snake_state_sneeze);
        }
    }
    snake_weapon_change(work, 1);
    snake_item_change(work, 1);
    if (!snake_status_test(4868) && !(work->item_kind & 2) && (work->weapon_kind & 0x4000) && *work->f914 == 0) {
        *work->f914 = -1;
        D_800B7534.weapon = -1;
        work->f908 = snake_state_unarmed;
        work->f90C = 0;
        work->f922 = 0;
        work->f920 = 0;
        gamed_weapon_changed = 1;
        work->weapon_kind = weapon_kinds[-1];
        work->f914 = 0;
        snake_status_clear(0x600000);
    }
    snake_do_events(work);
    if (snake_status_test(8192)) {
        if ((work->body.head.action == 128 && work->m.a.frame == 49) ||
            (work->body.head.action == 127 && work->m.a.frame == 72)) {
            vibrate_new_pattern(snake_vib_death, 1);
            vibrate_new_pattern(snake_vib_death_2, 2);
            if (work->body.head.action == 128) {
                sound_play_kind(&work->ctrl.pos, 51, 1);
            }
        }
        if (work->n_messages == 0 && !snake_status_test(4) && strctrl_status() != 2) {
            GM_StreamPlayStop();
            snake_flags_set(work, 0x40000);
            gamed_over_state = 1;
        }
    } else if (gamed_over_state > 0) {
        GM_GameStatus |= 0x10000000;
        if (gamed_over_state == 2) {
            snake_flags_set(work, 0x80000);
            snake_status_set(8192);
            snake_target_off(work, 0);
            gamed_over_state = -1;
        }
    }
    snake_view_body(work);
    t = work->state_time;
    work->state_time = t + 1;
    ((snake_fn)work->state)(work, t);
    if (snake_status_test(1)) {
        f = work->f9C8;
    } else {
        f = work->f9C4;
    }
    ((snake_fn)f)(work, t);
    if ((work->weapon_kind & 0x40) && snake_status_test(2048)) {
        snake_weapon_act(work);
    }
    if (snake_flags_test(work, 256)) {
        snake_unique_act(work);
    }
    work->ctrl.radius = approach_quarter(work->ctrl.radius, work->fA24);
    work->ctrl.step.vy = work->fA28.vy;
    if ((work->pad->press & 0x10) && snake_can_look(work)) {
        snake_first_person_on(work);
        snake_status_set(8);
    }
    if (strctrl_status() == 2) {
        if (snake_action_done(work, 1) >= 0) {
            work->m.a.repeat = 1;
        }
        talk_mouth(8650, &work->adjust[6]);
        if (work->body.head.objs->adjust == 0 && work->m.a.repeat == 1) {
            vec_add(&work->rots[6], &work->adjust[6], &work->rots[6]);
        }
    }
    player_action = work->body.head.action;
    player_action_frame = work->m.a.frame;
    D_800B7534.f20 = work->fA22;
    if (D_800B75AA.l73 > 0) {
        D_800B75AA.l73--;
    }
    snake_status_clear(0x42040000);
    {
        int n;
        unsigned short *p;

        for (n = work->ctrl.event.n, p = work->ctrl.event.list; n > 0; n--, p++) {
            if (*p == 14174) {
                snake_status_set(0x40000000);
            } else if (*p == 0xF715) {
                snake_status_set(0x2000000);
            }
        }
    }
    if (work->f99C != 0) {
        int i;

        i = gv_frame_count & 1;
        addPrim(D_800B4358[i], &work->f94C[i]);
        work->f99C--;
    }
    player_last_weapon = work->weapon;
    player_last_ammo = *work->f914;
    player_last_rounds = gamed_mag_rounds;
}
