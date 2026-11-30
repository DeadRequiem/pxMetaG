// The s10a and s10ar soldiers' commander: a smaller command.c (their slots, the alert's level and phases, the
// farthest reset zone), with message 1 letting the soldiers back with a shake and a voice.
#include "sdk.h"
#include "actor.h"
#include "control.h"
#include "message.h"
#include "hzd.h"
#include "map.h"
#include "gcl.h"
#include "gamed.h"
#include "sound.h"
#include "vibrate.h"
#include "util.h"
#include "camera.h"
#include "strctrl.h"
#include "zako10.h"
#include "zk10com.h"

extern int map_shown;
extern int gamed_player_zone;
extern int gamed_alert_timer_new;
extern SVECTOR gamed_player_pos;
extern SVECTOR noise_pos;
// In each stage's data:
extern SVECTOR zk10com_view_pos;            // set by zk10com_set_view
extern int zk10com_rank_ranges[8];          // a soldier's rank_range by its slot
extern unsigned char zk10com_vibrate_a[];   // (1, 10): the small motor on
extern unsigned char zk10com_vibrate_b[];   // (255, 10): the big motor at full
extern char zk10com_zone_text[];            // "zone=%d "
extern char zk10com_file[];                 // "zk10com.c"

void *asiato_new(void);

typedef struct {
    actor head;
    int f20;
} zk10com_work;

int zk10com_slot_new(zako10_work *work)
{
    int i;

    for (i = 0; i < 8; i++) {
        if (!zk10com.guards[i].work) {
            zk10com.guards[i].work = work;
            zk10com.guards[i].state = 2;
            return i;
        }
    }
    return -1;
}

void zk10com_slot_free(int slot)
{
    zk10com.guards[slot].work = 0;
    zk10com.guards[slot].state = 1;
}

void zk10com_set_level_floor(int n)
{
    zk10com_level_floor = n;
}

void zk10com_set_alert_phase(int n)
{
    zk10com_alert_phase = n;
}

void zk10com_target_player(void)
{
    zk10com.target_zone = zk10com_player_zone;
    zk10com.target_pos = zk10com_player_pos;
    zk10com.target_map = zk10com_player_map;
}

void zk10com_noise_target(void)
{
    zk10com.target_zone = zone_locate(control_list[0]->map->hzd, &noise_pos, -1);
    zk10com.target_pos = noise_pos;
    zk10com.target_map = map_shown;
}

// The zone of the commander's map that the 'j' option pairs with key (zk10thnk.c's keys are other maps' bits): 0
// in another map, -1 for none.
int zk10com_pair_zone(int map, int key)
{
    command_pairs *p;
    int i;

    p = &zk10com.pairs;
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

// The 'j' option's pairs, read from the script after p.
int zk10com_read_pairs(unsigned char *p, command_pairs *pairs)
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

int zk10com_parse_shorts(unsigned char *p, short *out)
{
    int n;

    n = 0;
    while ((p = parse_next())) {
        *out++ = parse_int(p);
        n++;
    }
    return n;
}

// The reset zone farthest from the player across the floor (height left out).
void zk10com_reset_zone(void)
{
    hzd_zone *z;
    SVECTOR v;
    int best;
    int pick;
    int d;
    int i;

    best = 0;
    pick = 0;
    for (i = 0; i < zk10com.n_reset_zones; i++) {
        z = &zk10com.map->hzd->hzm->zones[zk10com.reset_zones[i]];
        v.vx = z->x;
        v.vy = gamed_player_pos.vy;
        v.vz = z->z;
        d = vec_distance(&v, &gamed_player_pos);
        if (best < d) {
            best = d;
            pick = i;
        }
    }
    zk10com.reset_next = pick;
}

// The slots by their soldiers' distance to the player, and each soldier's rank_range by its slot.
void zk10com_sort_guards(zk10com_data *c)
{
    zako10_work *w;
    int dist[8];
    int last;
    int t;
    int i;
    int k;

    for (i = 0; i < c->n_guards; i++) {
        w = c->guards[zk10com.order[i]].work;
        dist[i] = w->player_dist;
    }
    for (last = c->n_guards - 1; last >= 0; last = t) {
        t = -1;
        for (i = 1; i <= last; i++) {
            if (dist[i - 1] > dist[i]) {
                k = dist[i - 1];
                dist[i - 1] = dist[i];
                dist[i] = k;
                k = zk10com.order[i - 1];
                zk10com.order[i - 1] = zk10com.order[i];
                zk10com.order[i] = k;
                t = i - 1;
            }
        }
    }
    for (i = 0; i < c->n_guards; i++) {
        w = c->guards[zk10com.order[i]].work;
        w->rank_range = zk10com_rank_ranges[zk10com.order[i]];
    }
}

// A soldier out of play: after a frame, back at the reset zone in phase 0 with fAE8 bit 0, or in the alert while
// fewer than 255 have gone out and it has no zone ('n').
void zk10com_guard_step(zk10com_guard *g, int i)
{
    zako10_work *w;
    int reset;

    switch (reset = g->reset) {
    case 0:
        if (g->state == 1) {
            g->reset = 1;
            g->count = 1;
            zk10com.resets++;
        }
        break;
    case 1:
        if (--g->count <= 0) {
            g->reset = 2;
            g->count = 0;
        }
        break;
    case 2:
        switch (zk10com.phase) {
        case 0:
            if (zk10com_fAE8 & 1) {
                zk10com_reset_zone();
                g->state = reset;
                g->reset = 0;
            }
            break;
        case 1:
            w = g->work;
            if (zk10com.resets < 255 && w->zone == 255) {
                zk10com_reset_zone();
                g->state = reset;
                g->reset = 0;
            }
            break;
        }
        break;
    }
}

int zk10com_max(int a, int b)
{
    if (a < b) {
        a = b;
    }
    return a;
}

// The level: up at once to the soldiers' highest alert, down 4 a frame; not below the floor set this frame.
void zk10com_level(int top, zk10com_data *c)
{
    if (c->level - top >= 5) {
        c->level -= 4;
    } else {
        c->level = top;
    }
    if (c->level < zk10com_level_floor) {
        c->level = zk10com_level_floor;
    }
    zk10com_set_level_floor(0);
}

// The phases: 0 to 1 at level 255 (with sound 42); 1 to 2 once the level is 0; 2 back to 0 after 300 frames, or to
// 1 again at 255. The radar's count follows the level, then phase_time.
void zk10com_phase(zk10com_data *c)
{
    int n;

    switch (c->phase) {
    case 0:
        if (c->level >= 255) {
            c->phase = 1;
            c->level = 255;
            sound_play_with(0, 63, 42);
            zk10com.resets = 0;
        }
        break;
    case 1:
        if (c->level <= 0) {
            c->phase = 2;
            c->phase_time = 300;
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
        if (--c->phase_time <= 0) {
            c->phase = 0;
            c->phase_time = 0;
        }
        if (c->level >= 255) {
            c->level = 255;
            c->phase = 1;
            zk10com.resets = 0;
        }
        n = c->phase_time;
        if (n > 256) {
            n = 256;
        }
        if (gamed_alert_timer_new < n) {
            gamed_alert_timer_new = n;
        }
        break;
    }
    zk10com_alert_phase = c->phase;
}

void zk10com_voices(void)
{
}

int zk10com_count_noise(void)
{
    return 0;
}

void zk10com_guards_act(zk10com_work *work)
{
    int top;
    int i;

    zk10com_voices();
    zk10com_count_noise();
    top = 0;
    for (i = 0; i < zk10com.n_guards; i++) {
        if (zk10com.guards[i].state == 2) {
            top = zk10com_max(top, zk10com.guards[i].work->alert);
        } else if (zk10com.guards[i].state == 1) {
            zk10com_guard_step(&zk10com.guards[i], i);
        }
    }
    zk10com_level(top, &zk10com);
    zk10com_phase(&zk10com);
    zk10com_sort_guards(&zk10com);
    zk10com_fAE8 = 0;
}

// The player's place while it is in one zone (both bytes of its zone address alike, not 255).
void zk10com_track_player(void)
{
    int zone;

    zone = gamed_player_zone;
    if ((zone & 0xFF) == ((zone >> 8) & 0xFF) && (zone & 0xFF) != 255) {
        zk10com_player_pos = gamed_player_pos;
        zk10com_player_zone = zone;
        zk10com_player_map = map_shown;
    }
}

// Each proc listed after p, run; how many.
int zk10com_run_procs(unsigned char *p)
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

// The first word of the first message to the commander this frame, or -1 when none came.
int zk10com_message(void)
{
    message *msg;

    if (message_receive(zk10com.name, &msg) <= 0) {
        return -1;
    }
    return msg->data[0];
}

// Message 1 lets the soldiers back (zako10_check_back): the pad shakes and the 'b' voice starts if none is playing;
// 31 frames on, a voice stream waiting is started.
void zk10com_back_step(void)
{
    switch (zk10com_back) {
    case 0:
        if (zk10com_message() == 1) {
            zk10com_back = 1;
            vibrate_new_pattern(zk10com_vibrate_a, 1);
            vibrate_new_pattern(zk10com_vibrate_b, 2);
            if (strctrl_status() == -1) {
                VoxStream(zk10com_vox, 0x40000000);
            }
            zk10com.back_time = 0;
        }
        break;
    case 1:
        if (zk10com.back_time >= 31 && strctrl_status() == 1) {
            strctrl_start();
        }
        break;
    case 2:
        break;
    }
    zk10com.back_time++;
}

void zk10com_act(zk10com_work *work)
{
    zk10com_back_step();
    zk10com_track_player();
    zk10com_guards_act(work);
    zk10com.tick++;
}

void zk10com_die(zk10com_work *work)
{
}

// No caller found by its address.
void zk10com_set_view(SVECTOR *v)
{
    zk10com_view_pos = *v;
    camera_cam.shake = 2;
    camera_cam.frames = 4;
}

// 'v' the reset zones, 'f' (read, not kept), 'j' the pairs (key, zone), 'b' the voice, 'n' 'c' 's' procs to run (the
// soldiers by 'n').
// Not built: kept as assembly until it matches (open-items.md).
void zk10com_init(zk10com_work *work, int name, int map)
{
    unsigned char *p;
    int i;

    zk10com_back = 0;
    zk10com.target_seen = 0;
    zk10com.level = 0;
    zk10com.name = name;
    for (i = 0; i < 8; i++) {
        zk10com.guards[i].count = 0;
        zk10com.guards[i].state = 0;
        zk10com.guards[i].reset = 0;
        zk10com.guards[i].work = 0;
    }
    for (i = 7; i >= 0; i--) {
        zk10com.order[i] = i;
    }
    zk10com.tick = 0;
    zk10com.phase = 0;
    zk10com_alert_phase = 0;
    zk10com_level_floor = 0;
    zk10com.map = map_from_bits(map);
    if ((p = GCL_GetOption('v'))) {
        zk10com.n_reset_zones = zk10com_parse_shorts(p, zk10com.reset_zones);
    } else {
        zk10com.n_reset_zones = 1;
        zk10com.reset_zones[0] = 0;
    }
    for (i = 0; i < zk10com.n_reset_zones; i++) {
        fprintf(1, zk10com_zone_text, zk10com.reset_zones[i]);
    }
    zk10com.reset_next = 0;
    if ((p = GCL_GetOption('f'))) {
        parse_int(p);
    }
    zk10com_fB00 = 1;
    asiato_new();
    if ((p = GCL_GetOption('j'))) {
        zk10com.pairs.n = zk10com_read_pairs(p, &zk10com.pairs);
    } else {
        zk10com.pairs.n = 1;
        zk10com.pairs.e[0].from = 0;
        zk10com.pairs.e[0].to = 0;
    }
    zk10com.pairs.map = map;
    if (GCL_GetOption('b')) {
        zk10com_vox = parse_int(parse_next());
    } else {
        zk10com_vox = 0;
    }
    zk10com.n_guards = 0;
    if ((p = GCL_GetOption('n'))) {
        zk10com.n_guards = zk10com_run_procs(p);
    }
    zk10com.n_c = 0;
    if ((p = GCL_GetOption('c'))) {
        zk10com.n_c = zk10com_run_procs(p);
    }
    zk10com.n_s = 0;
    if ((p = GCL_GetOption('s'))) {
        zk10com.n_s = zk10com_run_procs(p);
    }
    zk10com_fAEC = 0;
}

void *zk10com_new(int name, int map)
{
    zk10com_work *work;

    work = actor_new(4, sizeof(zk10com_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)zk10com_act, (actor_routine)zk10com_die, zk10com_file);
        zk10com_init(work, name, map);
    }
    return work;
}
