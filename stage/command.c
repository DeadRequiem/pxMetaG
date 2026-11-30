// The guards' commander: their slots and places, the alert's level and phases and its target, the guards' voices,
// guards out of play coming back, and the guard's camera.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "control.h"
#include "object.h"
#include "message.h"
#include "hzd.h"
#include "map.h"
#include "gcl.h"
#include "gamed.h"
#include "sound.h"
#include "stagesnd.h"
#include "vibrate.h"
#include "util.h"
#include "approach.h"
#include "camera.h"
#include "demoplay.h"
#include "mts_new.h"
#include "watcher.h"
#include "command.h"

extern int GM_GameStatus;
extern int gv_frame_count;
extern int map_shown;
extern int camera_traps;
extern int gamed_player_zone;
extern int gamed_alert_timer_new;
extern gm_object *player_object;
extern SVECTOR gamed_player_pos;
extern SVECTOR noise_pos;
extern SVECTOR zero_vector;
// In each stage's data:
extern int command_alarm_time;          // frames since a '!', from 32 (its sound) down
extern demo_camera command_camera_saved; // the camera when the guard's camera took the view (no reader found)
extern int command_camera_time;         // frames with the guard's camera on
extern int command_player_placed;       // 1 while the player is in one zone
extern int command_end_proc;            // the 'z' option: run once no guard is left in play, or -1
extern short command_option_w;          // the 'w' option
extern short command_loud_on[1];        // 1 in phase 2 until a loud noise is counted
extern int command_level_floor;         // the level's least this frame
extern int command_fDF0;
extern int command_fE2C;
extern unsigned char command_vibrate_a[]; // (1, 1): the small motor on
extern unsigned char command_vibrate_b[]; // (255, 1): the big motor at full
extern char command_reset_text[];       // " c_reset_pos = %d \n"
extern char command_kottida[];          // "kottida !!\n"
extern char command_reset_max_text[];   // "reset max=%d num=%d \n"
extern char command_watch_text[];       // " GM_EnemyWatchCount = [%d] \n"
extern char command_now_zone[];         // " now zone = %d r_zone=%d\n"
extern char command_not_restricted[];   // " ? ? ? Not Restrcted Area [%d] !!!!\n"
extern char command_err_route[];        // " Err Err Err Not Link Route [%d] to [%d] !!!!\n"
extern char command_err_zone[];         // "command:!!!Err No Zone ID In Gcl z%d id%d!!!!!!!!\n"
extern char command_where[];            // "command.c:  Where Is Snake ????\n"
extern char command_noise_text[];       // " COM_NOISEMODE_DIS =%d \n"
extern char command_ranges_text[];      // "eee %d %d %d t %d \n"
extern char command_file[];             // "command.c"

void camera_set_callback(int i, void (*func)(void));

typedef struct {
    actor head;
    int f20;
    int name;
} command_work;

void command_camera(void);

int command_slot_new(watcher_work *work)
{
    int i;

    for (i = 0; i < 8; i++) {
        if (!command.guards[i].work) {
            command.guards[i].work = work;
            command.guards[i].state = 2;
            command_slot_zones[i] = -1;
            return i;
        }
    }
    return -1;
}

void command_claim(int slot, int zone)
{
    command.claims[slot] = zone;
}

int command_claimed(int zone)
{
    int i;

    for (i = 0; i < command.n_guards; i++) {
        if (command.claims[i] == zone) {
            return 1;
        }
    }
    return 0;
}

void command_set_level_floor(int n)
{
    command_level_floor = n;
}

void command_set_alert_phase(int n)
{
    command_alert_phase = n;
}

void command_target_player(void)
{
    command.target_zone = command_player_zone;
    command.target_pos = command_player_pos;
    command.target_map = command_player_map;
    command.target_seen = 1;
}

void command_noise_target(void)
{
    command.target_zone = zone_locate(control_list[0]->map->hzd, &noise_pos, -1);
    command.target_pos = noise_pos;
    command.target_map = map_shown;
}

// The zone of the commander's map that the 'j' option pairs with key (another map's bits, as the guards' way
// finding passes it): 0 in another map, -1 for none.
int command_pair_zone(int map, int key)
{
    command_pairs *p;
    int i;

    p = &command.pairs;
    if (p->map == map) {
        for (i = 0; i < p->n; i++) {
            if (p->e[i].from == key) {
                return p->e[i].to;
            }
        }
    } else {
        return 0;
    }
    return -1;
}

void command_alarm(SVECTOR *pos, int flags)
{
    command_alarm_pos.vx = pos->vx;
    command_alarm_pos.vy = pos->vy;
    command_alarm_pos.vz = pos->vz;
    command_alarm_flags |= flags | 1;
    if (!command_alarm_time) {
        command_alarm_time = 32;
    }
}

void command_vibrate(void)
{
    if (command_vibrate_time > 0) {
        vibrate_new_pattern(command_vibrate_a, 1);
        vibrate_new_pattern(command_vibrate_b, 2);
        command_vibrate_time--;
    } else {
        command_vibrate_time = 0;
    }
}

void command_alarm_sound(void)
{
    if (command_alarm_time == 32) {
        sound_play_with(0, 63, 83);
    }
    command_alarm_time--;
    if (command_alarm_time < 0) {
        command_alarm_time = 0;
    }
}

void command_claims_clear(void)
{
    int i;

    for (i = 0; i < command.n_guards; i++) {
        command.claims[i] = 255;
    }
}

// The 'j' option's pairs, read from the script after p.
int command_read_pairs(unsigned char *p, command_pairs *pairs)
{
    int n;

    n = 0;
    do {
        pairs->e[n].from = parse_int(parse_next());
        pairs->e[n].to = parse_int(parse_next());
        n++;
    } while (parse_next());
    return n;
}

// The 'v' option's places as zones of map (255 for y 30000 or more), 4 at most.
int command_read_zones(unsigned char *p, short *out, int map)
{
    map_record *m;
    SVECTOR v;
    int n;

    m = map_from_bits(map);
    for (n = 0; (p = parse_next()); n++) {
        if (n >= 4) {
            return n;
        }
        parse_vector(p, (short *)&v);
        if (v.vy < 30000) {
            *out++ = zone_locate(m->hzd, &v, -1) & 0xFF;
        } else {
            *out++ = 255;
        }
    }
    return n;
}

// The reset zone a guard comes back to: from one picked by the frame count, the first more than 10000 from the
// player across the floor (height left out); the first zone if none is.
void command_reset_zone(void)
{
    hzd_zone *z;
    SVECTOR v;
    int n;
    int start;
    int pick;
    int i;
    int k;

    start = gv_frame_count % command.n_reset_zones;
    n = command.n_reset_zones;
    pick = 0;
    for (i = 0; i < n; i++) {
        k = i + start;
        if (k >= n) {
            k -= n;
        }
        z = &command.map->hzd->hzm->zones[command.reset_zones[k]];
        v.vx = z->x;
        v.vy = gamed_player_pos.vy;
        v.vz = z->z;
        if (vec_distance(&v, &gamed_player_pos) > 10000) {
            pick = k;
            break;
        }
    }
    command.reset_next = pick;
    fprintf(1, command_reset_text, pick);
}

int command_tick_mod(int n)
{
    return command.tick % n;
}

// The voices 240 to 247 a guard asks for, as sounds.
void command_voice_240(int *voice)
{
    if (command_flags & 1) {
        *voice = 130;
    } else {
        *voice = 128;
    }
}

void command_voice_241(int *voice)
{
    *voice = 135;
}

void command_voice_242(int *voice)
{
    *voice = 139;
}

void command_voice_243(int *voice)
{
    *voice = 138;
}

void command_voice_244(int *voice)
{
    *voice = 134;
}

void command_voice_246(int *voice)
{
    switch (command_tick_mod(3)) {
    case 0:
        *voice = 130;
        break;
    case 1:
    case 2:
        *voice = 129;
        break;
    }
}

void command_voice_245(int *voice)
{
    *voice = 133;
}

void command_voice_247(int *voice)
{
    switch (command_tick_mod(2)) {
    case 0:
        fprintf(1, command_kottida);
        *voice = 129;
        break;
    case 1:
        *voice = 0;
        break;
    }
}

int command_voice(int voice)
{
    switch (voice) {
    case 240:
        command_voice_240(&voice);
        break;
    case 241:
        command_voice_241(&voice);
        break;
    case 242:
        command_voice_242(&voice);
        break;
    case 243:
        command_voice_243(&voice);
        break;
    case 244:
        command_voice_244(&voice);
        break;
    case 245:
        command_voice_245(&voice);
        break;
    case 246:
        command_voice_246(&voice);
        break;
    case 247:
        command_voice_247(&voice);
        break;
    }
    return voice;
}

// In phase 2, a sound every 40 frames while a guard is within 6000.
void command_near_sound(void)
{
    if (command.nearest < 6000 && mts_get_vbl_count() - command.sound_vbl > 40) {
        if (command_steps_on[0]) {
            sound_play_kind(&gamed_player_pos, 10, 2);
        }
        command.sound_vbl = mts_get_vbl_count();
    }
}

// The slots by their guards' distance to the player (30000 for one out), and each guard's rank and its range.
void command_sort_guards(command_data *c)
{
    watcher_work *w;
    int dist[8];
    int last;
    int t;
    int i;
    int k;

    dist[0] = 30000;
    for (i = 0; i < c->n_guards; i++) {
        w = c->guards[command.order[i]].work;
        if (w->doing & 0x10000000) {
            dist[i] = 30000;
        } else {
            dist[i] = w->player_dist;
        }
    }
    for (last = c->n_guards - 1; last >= 0; last = t) {
        t = -1;
        for (i = 1; i <= last; i++) {
            if (dist[i - 1] > dist[i]) {
                k = dist[i - 1];
                dist[i - 1] = dist[i];
                dist[i] = k;
                k = command.order[i - 1];
                command.order[i - 1] = command.order[i];
                command.order[i] = k;
                t = i - 1;
            }
        }
    }
    command.nearest = dist[0];
    for (i = 0; i < c->n_guards; i++) {
        w = c->guards[command.order[i]].work;
        w->rank_range = command_rank_ranges[i];
        w->rank = i;
    }
}

// Every 30 frames at most, the voice of the guard nearest the player that has one; the rest are dropped.
void command_voices(command_data *c)
{
    watcher_work *w;
    int best;
    int voice;
    int i;

    command.voice_time--;
    if (command.voice_time < 0) {
        command.voice_time = 0;
    }
    if (command.voice_time <= 0) {
        best = 100000;
        voice = 0;
        for (i = 0; i < c->n_guards; i++) {
            if (c->guards[i].state == 2) {
                w = c->guards[i].work;
                if (w->voice && w->player_dist < best) {
                    voice = w->voice;
                    best = w->player_dist;
                }
                w->voice = 0;
            }
        }
        if (voice) {
            command.voice_time = 30;
            sound_play_at(0, command_voice(voice));
        }
    }
}

// A guard out of play: counted down from its slot + 1, then (with resets left) back at a reset zone: in the alert
// while reset_max allows; in phase 0 only with f168 bit 0 (no setter found by address).
void command_guard_step(command_guard *g, int i)
{
    switch (g->reset) {
    case 0:
        if (g->state == 1) {
            g->reset = 1;
            g->count = g->work->slot + 1;
        }
        break;
    case 1:
        if (--g->count == 0 && g->work->resets_left) {
            g->reset = 2;
            g->count = 0;
            command.resets++;
        }
        break;
    case 2:
        switch (command.phase) {
        case 0:
            if (command.f168 & 1) {
                command_reset_zone();
                g->state = 2;
                g->reset = 0;
            }
            break;
        case 1:
            if (command.resets < command.reset_max + 1 || command.reset_max == 255) {
                if (command.resets < 0) {
                    command.resets = 0;
                }
                command_reset_zone();
                g->state = 2;
                g->reset = 0;
                printf(command_reset_max_text, command.reset_max, command.resets);
            }
            break;
        }
        break;
    }
}

int command_max(int a, int b)
{
    if (a < b) {
        a = b;
    }
    return a;
}

// The level: up at once to the guards' highest alert, down 4 a frame; not below the floor set this frame.
void command_level(int top, command_data *c)
{
    if (c->level - top >= 5) {
        c->level -= 4;
    } else {
        c->level = top;
    }
    if (c->level < command_level_floor) {
        c->level = command_level_floor;
    }
    command_set_level_floor(0);
}

// The phases: 0 to 1 at level 255 (the alert, counted in var_link[78]); 1 to 2 once the level is 0; 2 back to 0
// after 300 frames, or to 1 again at 255. The radar's count follows the level, then phase_time.
void command_phase(command_data *c)
{
    int n;
    int least;

    switch (c->phase) {
    case 0:
        command_range = command.ranges.vx;
        command_shoot_range = command_range + 500;
        if (c->level >= 255) {
            c->level = 255;
            stagesnd_alert(3);
            c->phase = 1;
            command.resets = 0;
            command_flags |= 1;
            if (!(command_flags & 2)) {
                var_link[78]++;
                printf(command_watch_text, var_link[78]);
            }
            command_loud_on[0] = 0;
        }
        break;
    case 1:
        command_range = command.ranges.vy;
        command_shoot_range = command_range + 500;
        if (c->level <= 0) {
            stagesnd_alert(2);
            c->phase = 2;
            c->phase_time = 300;
            least = 256;
            if (gamed_alert_timer_new < least) {
                gamed_alert_timer_new = least;
            }
            command_claims_clear();
            command_loud_on[0] = 1;
            return;
        }
        n = c->level;
        if (n > 256) {
            n = 256;
        }
        if (gamed_alert_timer_new < n) {
            gamed_alert_timer_new = n;
        }
        break;
    case 2:
        command_range = command.ranges.vz;
        command_shoot_range = command_range + 500;
        if (--c->phase_time <= 0) {
            stagesnd_alert(0);
            c->phase = 0;
            c->phase_time = 0;
            command_loud_count = 0;
            command_loud_on[0] = 0;
        }
        if (c->level >= 255) {
            c->level = 255;
            stagesnd_alert(3);
            c->phase = 1;
        }
        n = c->phase_time;
        if (n > 256) {
            n = 256;
        }
        if (gamed_alert_timer_new < n) {
            gamed_alert_timer_new = n;
        }
        command_near_sound();
        break;
    }
    command_alert_phase = c->phase;
}

int command_route_cost(hzd_handler *hzd, SVECTOR *a, SVECTOR *b)
{
    int za;
    int zb;

    za = zone_locate(hzd, a, -1);
    zb = zone_locate(hzd, b, -1);
    za &= 0xFF;
    zb &= 0xFF;
    return zone_route_cost(hzd, za, zb);
}

// A noise of 100 is for the guard with the cheapest way to it (under 300), within command_noise_range.
int command_noise_pick(watcher_work *w, int best, int i)
{
    SVECTOR *pos;
    int c;

    pos = &w->ctrl.pos;
    if (command_alert_phase == 1) {
        return best;
    }
    if (gamed_noise_level != 100) {
        return best;
    }
    if (command.guards[i].work->doing & 0x10000028) {
        return best;
    }
    if (vec_distance(&noise_pos, pos) < command_noise_range) {
        c = command_route_cost(w->ctrl.map->hzd, pos, &noise_pos);
        if (c < 300) {
            if (c >= best) {
                return best;
            }
            command_noise_slot = i;
            best = c;
        }
    }
    return best;
}

void command_guards_act(command_work *work)
{
    watcher_work *w;
    int best;
    int top;
    int i;

    best = 30000;
    i = 0;
    top = 0;
    command_noise_slot = -1;
    command.n_in_play = 0;
    for (; i < command.n_guards; i++) {
        if (command.guards[i].state == 2) {
            w = command.guards[i].work;
            top = command_max(top, w->alert);
            best = command_noise_pick(w, best, i);
            if (!w->out) {
                command.n_in_play++;
            }
        } else if (command.guards[i].state == 1) {
            command_guard_step(&command.guards[i], i);
        }
    }
    command_voices(&command);
    command_level(top, &command);
    command_phase(&command);
    command_sort_guards(&command);
    if (!command.n_in_play) {
        command_alarm_flags |= 2;
        if (command_end_proc >= 0) {
            GCL_ExecProc(command_end_proc, 0);
            command_end_proc = -1;
        }
    }
    command.f168 = 0;
}

// 1 when z's map is one of the guard's 'j' maps, where it may not go. wtthink_restricted is the same function.
int command_restricted(watcher_work *work, hzd_zone *z)
{
    int i;

    for (i = 0; i < work->n_j; i++) {
        if (z->map_z == work->j[i]) {
            return 1;
        }
    }
    return 0;
}

// The last zone on the way from the guard's to r_zone before one that is restricted.
int command_last_open(watcher_work *work, int r_zone)
{
    hzd_handler *hzd;
    hzd_zone *z;
    SVECTOR pos;
    int now;
    int next;
    int to;

    hzd = work->ctrl.map->hzd;
    now = zone_locate(hzd, &work->ctrl.pos, -1);
    now &= 0xFF;
    z = &hzd->hzm->zones[now];
    pos.vx = z->x;
    pos.vy = z->y;
    pos.vz = z->z;
    to = (r_zone & 0xFF) | ((r_zone & 0xFF) << 8);
    for (;;) {
        printf(command_now_zone, now, r_zone);
        next = zone_step(hzd, (now & 0xFF) | ((now & 0xFF) << 8), to, &pos);
        if (next == now) {
            if (now == r_zone) {
                printf(command_not_restricted, now);
            } else {
                printf(command_err_route, now, r_zone);
            }
            return now;
        }
        z = &hzd->hzm->zones[next];
        if (command_restricted(work, z)) {
            return now;
        }
        pos.vx = z->x;
        pos.vy = z->y;
        pos.vz = z->z;
        now = next;
    }
}

// A slot's place at zone, in the guard's map.
void command_slot_set(watcher_work *work, int zone, int slot)
{
    hzd_zone *bad;
    hzd_zone *z;
    map_record *map;

    command_slot_zones[slot] = zone | zone << 8;
    z = &work->ctrl.map->hzd->hzm->zones[zone];
    bad = z;
    command_slot_points[slot].vx = z->x;
    command_slot_points[slot].vy = z->y;
    command_slot_points[slot].vz = z->z;
    if ((map = map_find_zone(1 << z->map_z))) {
        command_slot_maps[slot] = map->bits;
    } else {
        printf(command_err_zone, zone, bad->map_z);
    }
}

// The player's place while in one zone, and each slot's place at it where the guard's 'j' does not restrict
// it; a slot with no place yet gets the player's zone, or the last open one before it.
void command_track_player(void)
{
    watcher_work *w;
    int pz;
    int a;
    int b;
    int ok;
    int i;

    pz = gamed_player_zone;
    a = pz & 0xFF;
    b = (pz >> 8) & 0xFF;
    if (a == b && a != 255) {
        command_player_pos = gamed_player_pos;
        command_player_zone = pz;
        command_player_map = map_shown;
    }
    if (a == 255 || b == 255) {
        command_player_placed = 0;
    } else {
        command_player_placed = 1;
    }
    for (i = 0; i < command.n_guards; i++) {
        w = command.guards[i].work;
        if (a == b && a != 255) {
            ok = 0;
            if (!w->n_j || !command_restricted(w, &w->ctrl.map->hzd->hzm->zones[a])) {
                ok = 1;
            }
            if (ok) {
                command_slot_zones[i] = gamed_player_zone;
                command_slot_points[i] = gamed_player_pos;
                command_slot_maps[i] = map_shown;
            }
        }
        if (command_slot_zones[i] == -1) {
            if (a != 255) {
                if (command_restricted(w, &w->ctrl.map->hzd->hzm->zones[a])) {
                    command_slot_set(w, command_last_open(w, a), i);
                } else {
                    command_slot_set(w, a, i);
                }
            } else {
                printf(command_where);
            }
        }
    }
}

// Runs the procs listed after p; returns how many.
int command_run_procs(unsigned char *p)
{
    int proc;
    int n;

    n = 0;
    while (p) {
        proc = parse_int(p);
        p = parse_next();
        GCL_ExecProc(proc, 0);
        n++;
    }
    return n;
}

void command_messages(command_work *work)
{
    message *m;
    int n;

    n = message_receive(work->name, &m);
    for (; n > 0; n--, m++) {
        switch (m->data[0]) {
        case 0x2761:
            command_steps_on[0] = 1;
            break;
        case 0xED7F:
            command_steps_on[0] = 0;
            break;
        }
    }
}

// In phase 2, the first loud noise.
void command_count_noise(void)
{
    if (command_loud_on[0] && gamed_noise_level == 255) {
        command_loud_on[0] = 0;
        command_loud_count++;
    }
}

void command_act(command_work *work)
{
    if (GM_CheckMessage(work, work->name, 0x3223)) {
        GV_DestroyActor(&work->head);
        return;
    }
    command_messages(work);
    command_camera();
    command_track_player();
    command_count_noise();
    command_guards_act(work);
    command_vibrate();
    command_alarm_sound();
    command.tick++;
}

void command_die(command_work *work)
{
}

void command_camera_callback(void)
{
    if (player_object->objs->on_screen == 2) {
        camera_cam.len = approach_eighth(camera_cam.len, 4000);
    }
}

// With the guard's camera on (command_flags 0x1000), from its fifth frame: the camera kept and its view moved
// in while the player is wholly on screen.
void command_camera(void)
{
    int n;

    if (command_flags & 0x1000) {
        if (command_camera_time >= 5 && !(camera_cam.flags & 3)) {
            command_camera_saved = *(demo_camera *)&camera_cam;
            if (!camera_traps) {
                n = 128;
            } else {
                n = 64;
            }
            camera_cam.flags |= 2 | n;
            camera_set_callback(1, command_camera_callback);
        }
        command_camera_time++;
    }
}

void command_camera_on(void)
{
    if (!(command_flags & 0x1000)) {
        command_flags |= 0x1000;
        command_camera_time = 0;
        GM_GameStatus |= 0x10000000;
    }
}

void command_camera_off(void)
{
    if (command_flags & 0x1000) {
        command_flags &= ~0x1000;
        GM_GameStatus &= ~0x10000000;
        camera_set_callback(1, 0);
        command_camera_time = 0;
        camera_cam.flags &= ~2;
    }
}

// The options: 'v' reset zones, 'b' reset_max, 'l' ranges, 'y' noise range, 't' the alert's fall (1: 3, 2: 2,
// else 4), 'w', 'z' the end proc, 'a' flags, 'j' zone pairs; 'n' and 'm' the guards' procs, 'c' and 's' more.
void command_init(command_work *work, int name, int map)
{
    unsigned char *p;
    int i;

    work->name = name;
    command_player_pos = zero_vector;
    command_fE2C = 0;
    command.level = 0;
    command.nearest = 0;
    command_steps_on[0] = 1;
    command_loud_count = 0;
    command.target_seen = 0;
    command_player_zone = 0;
    command_player_map = map;
    command_vibrate_time = 0;
    command_alarm_time = 0;
    command_alarm_flags = 0;
    command_camera_time = 0;
    for (i = 0; i < 8; i++) {
        command.guards[i].count = 0;
        command.guards[i].state = 0;
        command.guards[i].reset = 0;
        command.guards[i].work = 0;
    }
    for (i = 0; i < 8; i++) {
        command.order[i] = i;
        command.f20[i] = 0;
        command.claims[i] = 255;
    }
    command.tick = 0;
    command.phase = 0;
    command_alert_phase = 0;
    command_level_floor = 0;
    command.map = map_from_bits(map);
    if ((p = GCL_GetOption('v'))) {
        command.n_reset_zones = command_read_zones(p, command.reset_zones, map);
    } else {
        command.n_reset_zones = 1;
        command.reset_zones[0] = 0;
    }
    command.reset_max = 5;
    if ((p = GCL_GetOption('b'))) {
        command.reset_max = parse_int(p);
    }
    command.ranges.vx = 4000;
    command.ranges.vy = 4000;
    command.ranges.vz = 4000;
    if ((p = GCL_GetOption('l'))) {
        parse_vector(p, (short *)&command.ranges);
    }
    command_noise_range = 8000;
    if ((p = GCL_GetOption('y'))) {
        command_noise_range = parse_int(p);
    }
    printf(command_noise_text, command_noise_range);
    command.ranges.pad = 0;
    if ((p = GCL_GetOption('t'))) {
        command.ranges.pad = parse_int(p);
    }
    switch (command.ranges.pad) {
    case 0:
        command_alert_fall = 4;
        break;
    case 1:
        command_alert_fall = 3;
        break;
    case 2:
        command_alert_fall = 2;
        break;
    default:
        command_alert_fall = 4;
        break;
    }
    printf(command_ranges_text, command.ranges.vx, command.ranges.vy, command.ranges.vz, command_alert_fall);
    command.reset_next = 0;
    command.f16C = 0;
    command.sound_vbl = 0;
    command.voice_time = 30;
    command_fDF0 = 0;
    command_option_w = 0;
    command_range = command.ranges.vx;
    command_shoot_range = command.ranges.vx + 500;
    if ((p = GCL_GetOption('w'))) {
        command_option_w = parse_int(p);
    }
    if ((p = GCL_GetOption('z'))) {
        command_end_proc = parse_int(parse_next());
    } else {
        command_end_proc = -1;
    }
    command_flags = 0;
    if ((p = GCL_GetOption('a'))) {
        command_flags |= parse_int(p);
    }
    if ((p = GCL_GetOption('j'))) {
        command.pairs.n = command_read_pairs(p, &command.pairs);
    } else {
        command.pairs.n = 1;
        command.pairs.e[0].from = 0;
        command.pairs.e[0].to = 0;
    }
    command.pairs.map = map;
    command.n_guards = 0;
    if ((p = GCL_GetOption('n'))) {
        command.n_guards = command_run_procs(p);
    }
    if ((p = GCL_GetOption('m'))) {
        command.n_guards += command_run_procs(p);
    }
    command.n_c = 0;
    if ((p = GCL_GetOption('c'))) {
        command.n_c = command_run_procs(p);
    }
    command.n_s = 0;
    if ((p = GCL_GetOption('s'))) {
        command.n_s = command_run_procs(p);
    }
}

void *command_new(int name, int map)
{
    command_work *work;

    work = actor_new(4, sizeof(command_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)command_act, (actor_routine)command_die, command_file);
        command_init(work, name, map);
    }
    return work;
}
