// A VR mission's rules: the time (and with 'a' a limit), the goal at 'p', the best three times, a '!' ending the
// mission, and the end: vrover.c's screen after the voice 'o'.
#include "sdk.h"
#include "actor.h"
#include "message.h"
#include "control.h"
#include "gamed.h"
#include "gcl.h"
#include "menuman.h"
#include "sound.h"
#include "strctrl.h"
#include "util.h"
#include "command.h"
#include "vrover.h"
#include "vr.h"

typedef struct {
    actor head;
    int name;
    int state;                          // 0 waiting for 0xB247, 1 running, 2 at the goal, 3 the times wiping out
                                        // (0xEC10), 4 gone, 5 over
    SVECTOR goal;                       // 'p'
    int time;                           // frames; 't' its first value
    int limit;                          // 'a'
    int end_proc;                       // 'e': run at the goal with the time and the best three
    int clear_proc;                     // 's''s second value: run once no guard is left; the goal waits for it
    int limited;                        // 'a' given
    int letters;                        // the times' letters left while wiping
    int turn;                           // towards the last '!'
    int turn_time;                      // frames before the player is turned there and the mission ends
    int dir;                            // 'd': the player's turn at the goal
    TILE tiles[2];                      // behind the times, per buffer
    DR_TPAGE tpages[2];
    unsigned char *time_var;            // 't': the script variable the time is kept in
    unsigned int demo;                  // 'm': "DEMO" blinks; then counts frames
    int voice;                          // 'o': the stream vrover.c plays when the limit runs out, or -1
} vr_work;

extern int GM_CurrentMap;
extern int GM_GameStatus;
extern SVECTOR gamed_player_pos;
extern SVECTOR zero_vector;
extern unsigned long *D_800B4358[2];    // chanl_channels[2].ot
extern int gv_buffer;
// In each stage's data:
extern int vr_end_wait;                 // frames before the end's screen is made; -1 once made
extern int vrover_stream;               // vrover.c's
extern char vr_s_fmt[];                 // "%s"
extern char vr_time_fmt[];              // "%s:%s:%s"
extern char vr_time_text[];             // "time=%d\n"
extern char vr_demo_text[];             // "DEMO"
extern char vr_limit_label[];           // "limit"
extern char vr_time_label[];            // "time"
extern char vr_file[];                  // "vr.c"
extern char vr_no_end_text[];           // "Please Set ENDPROC!\n"

int vr_in_range(int v, int lo, int hi)
{
    return (unsigned int)(v - lo) <= (unsigned int)(hi - lo);
}

// Within 500 across and 1000 up of the goal.
int vr_at_goal(SVECTOR *pos, SVECTOR *goal)
{
    return vr_in_range(pos->vx, goal->vx - 500, goal->vx + 500) &&
           vr_in_range(pos->vz, goal->vz - 500, goal->vz + 500) &&
           vr_in_range(pos->vy, goal->vy - 1000, goal->vy + 1000);
}

void vr_digits(int n, char *out)
{
    out[2] = 0;
    out[1] = n % 10 + '0';
    out[0] = n / 10 % 10 + '0';
}

// "label" and minutes:seconds:hundredths of a time in frames; the hundredths get 0 to 3 more, worked out from the
// last time kept (with 'last', at the goal) or from this one.
// Not built: kept as assembly until it matches (open-items.md).
void vr_draw_time(int time, char *label, int x, int y, vr_work *work, int last)
{
    char hund[8];
    char sec[8];
    char min[8];
    char buf[24];
    int best;
    int shown;
    int h;
    int s;
    int m;
    unsigned char d;
    unsigned char j;

    best = last && (vr_bits & 0x28) != 0x20;
    if ((work->state == 2 || work->state == 3) && best) {
        shown = vr_times[3];
    } else {
        shown = time;
    }
    h = time % 30 * 100 / 30;
    s = time / 30 % 60;
    m = time / 30 / 60;
    d = shown % 30 * 100 / 30 % 10;
    j = (unsigned char)((shown / 30 + d * 29) * (shown % 30 / 3)) >> 1;
    if (d == 6) {
        j &= 3;
    } else {
        j %= 3;
    }
    vr_digits(h + j, hund);
    vr_digits(s, sec);
    vr_digits(m, min);
    if (work->state == 3) {
        menu_text_at(x, y, 16);
        sprintf(buf, vr_s_fmt, label);
        buf[work->letters] = 0;
        menu_printf(vr_s_fmt, buf);
        menu_text_at(x, y + 10, 16);
        sprintf(buf, vr_time_fmt, min, sec, hund);
        buf[work->letters] = 0;
        menu_printf(vr_s_fmt, buf);
        if (--work->letters == 0) {
            work->state = 4;
        }
    } else if (work->state != 4) {
        menu_text_at(x, y, 16);
        menu_printf(vr_s_fmt, label);
        menu_text_at(x, y + 10, 16);
        menu_printf(vr_time_fmt, min, sec, hund);
    }
}

void vr_messages(vr_work *work)
{
    message *msg;
    int n;

    n = message_receive(work->name, &msg);
    for (; n > 0; n--) {
        if (msg->data[0] == 0xB247) {
            work->state = 1;
        }
        if (msg->data[0] == 0xEC10) {
            work->state = 3;
            work->letters = 10;
        }
        msg++;
    }
}

// At the goal: the time less var_link[17] times 's''s first value, kept among the best three if it is one (compared
// as unsigned with the kept times' sizes), the rank (3: none) into vr_bits, and 'e' run with the time and the three.
void vr_goal(vr_work *work)
{
    script_args args;
    int argv[4];
    unsigned int t;
    unsigned int i;

    gamed_player_control->turn.vy = work->dir;
    printf(vr_time_text, work->time);
    t = work->time;
    t -= var_link[17] * (vr_bits >> 8);
    i = 2;
    if (abs(vr_times[2]) < t) {
        i = 3;
    } else {
    next:
        if (i != 0) {
            vr_times[i] = vr_times[i - 1];
            i--;
            if (abs(vr_times[i]) >= t) {
                goto next;
            }
            i++;
        }
    }
    if (i < 3) {
        vr_times[i] = t;
    }
    args.argc = 4;
    args.argv = argv;
    argv[0] = work->time;
    argv[1] = vr_times[0];
    argv[2] = vr_times[1];
    argv[3] = vr_times[2];
    vr_times[3] = t;
    vr_bits |= i * 2;
    GCL_ExecProc(work->end_proc, &args);
}

void vr_show_demo(vr_work *work)
{
    if (!(++work->demo / 15 & 1)) {
        menu_text_color(148, 148, 148);
        menu_text_at(20, 192, 16);
        menu_printf(vr_demo_text);
    }
}

// The end: after vr_end_wait's frames, once no stream plays (status 1 is stopped), vrover.c's screen; with 't', mode
// 1 when the limit ran out, else the time's variable. Everything at level 4 ends if it cannot be made.
void vr_end(vr_work *work)
{
    void *ok;
    int wait;

    wait = vr_end_wait;
    if (wait == 0) {
        return;
    }
    if (wait > 0) {
        if (wait == 1) {
            if (strctrl_status() == -1) {
                if (vr_bits & 0x20) {
                    if (work->time == work->limit) {
                        ok = vrover_new(1, 0);
                    } else {
                        ok = vrover_new(0, work->time_var);
                    }
                } else {
                    ok = vrover_new(0, 0);
                }
                if (ok) {
                    vr_end_wait = -1;
                } else {
                    actor_kill_levels(4);
                }
            } else if (strctrl_status() == 1) {
                GM_StreamPlayStop();
            }
        } else {
            vr_end_wait = wait - 1;
        }
    }
}

void vr_over(vr_work *work)
{
    if (!vr_end_wait) {
        work->state = 5;
        if (vr_bits & 0x20) {
            GCL_SetVar(work->time_var, work->time);
        }
        vr_end_wait = 4;
        GM_CallSystemCallbackProc(0, 0);
        GM_GameStatus |= 0x86000;
    }
}

void vr_act(vr_work *work)
{
    SVECTOR d;
    int buf;

    if (work->state == 0 || work->state == 2) {
        vr_messages(work);
    }
    if (work->limited) {
        menu_text_color(148, 148, 148);
        vr_draw_time(work->limit, vr_limit_label, 20, 20, work, 0);
        if ((work->limit - work->time) / 30 < 10) {
            if ((work->limit - work->time) % 30 == 29 && work->state == 1) {
                sound_play_with(0, 63, 185);
            }
            if ((work->limit - work->time) / 15 & 1) {
                menu_text_color(148, 0, 0);
            }
        }
        vr_draw_time(work->time, vr_time_label, 20, 40, work, 1);
        if (work->state != 3 && work->state != 4) {
            buf = gv_buffer;
            addPrim(D_800B4358[buf], &work->tiles[buf]);
            addPrim(D_800B4358[buf], &work->tpages[buf]);
        }
    }
    if (work->limited && work->state == 1) {
        if (work->limit == ++work->time) {
            sound_play_with(0, 63, 186);
            vrover_stream = work->voice;
            vr_over(work);
        }
    }
    if ((command_alarm_flags & 1) && !work->turn_time) {
        d.vx = command_alarm_pos.vx - gamed_player_pos.vx;
        d.vy = command_alarm_pos.vy - gamed_player_pos.vy;
        d.vz = command_alarm_pos.vz - gamed_player_pos.vz;
        work->turn = ratan2(d.vx, d.vz);
        work->turn_time = 6;
        work->state = 5;
        GM_GameStatus |= 0x10000000;
    }
    if ((command_alarm_flags & 2) && work->clear_proc) {
        GCL_ExecProc(work->clear_proc, 0);
        work->clear_proc = 0;
    }
    if (work->turn_time && --work->turn_time == 0) {
        gamed_player_control->turn.vy = work->turn;
        vr_over(work);
    }
    if (work->state == 1 && !work->clear_proc) {
        if (vr_at_goal(&gamed_player_pos, &work->goal)) {
            vr_goal(work);
            work->state = 2;
        }
    }
    vr_end(work);
    if (work->demo) {
        vr_show_demo(work);
    }
}

void vr_die(vr_work *work)
{
}

// A dark semi-transparent box behind the times.
void vr_init_tile(TILE *p)
{
    setlen(p, 3);
    setcode(p, 0x60);
    setRGB0(p, 0, 0, 0);
    p->x0 = 15;
    p->y0 = 15;
    p->w = 70;
    p->h = 50;
    setSemiTrans(p, 1);
}

int vr_init(vr_work *work, int map, SVECTOR *pos)
{
    GM_CurrentMap = map;
    work->goal = *pos;
    work->turn_time = 0;
    vrover_stream = -1;
    vr_init_tile(&work->tiles[0]);
    vr_init_tile(&work->tiles[1]);
    setlen(&work->tpages[0], 1);
    setlen(&work->tpages[1], 1);
    work->tpages[0].code[0] = 0xE1000400;
    work->tpages[1].code[0] = 0xE1000400;
    return 0;
}

// Without 'e' the mission is not made.
void *vr_new(int name, int map)
{
    vr_work *work;
    SVECTOR pos;
    unsigned char *p;

    work = actor_new(5, sizeof(vr_work));
    vr_end_wait = 0;
    if (work) {
        actor_set_routines(&work->head, (actor_routine)vr_act, (actor_routine)vr_die, vr_file);
        vr_bits = 0;
        if ((p = GCL_GetOption('p'))) {
            parse_vector(p, (short *)&pos);
        } else {
            pos = zero_vector;
        }
        if ((p = GCL_GetOption('d'))) {
            work->dir = parse_int(p);
        }
        if ((p = GCL_GetOption('s'))) {
            vr_bits |= 0x10;
            vr_bits |= parse_int(p) << 8;
            work->clear_proc = parse_int(parse_next());
        } else {
            work->clear_proc = 0;
        }
        if (!(p = GCL_GetOption('e'))) {
            printf(vr_no_end_text);
            GV_DestroyActor(&work->head);
            return 0;
        }
        work->end_proc = parse_int(p);
        if ((p = GCL_GetOption('a'))) {
            work->limited = 1;
            work->limit = parse_int(p);
            work->state = 0;
            if ((p = GCL_GetOption('r'))) {
                vr_times[0] = parse_int(p);
                vr_times[1] = parse_int(parse_next());
                vr_times[2] = parse_int(parse_next());
                vr_bits |= 8;
            }
        } else {
            work->limited = 0;
            work->state = 1;
        }
        work->time_var = GCL_GetOption('t');
        if ((p = work->time_var)) {
            work->time = parse_int(p);
            vr_bits |= 0x20;
        } else {
            work->time = 0;
        }
        if (GCL_GetOption('m')) {
            work->demo = 1;
        } else {
            work->demo = 0;
        }
        if ((p = GCL_GetOption('o'))) {
            work->voice = parse_int(p);
        } else {
            work->voice = -1;
        }
        if (vr_init(work, map, &pos) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        work->name = name;
        command_alarm_flags = 0;
    }
    return work;
}
