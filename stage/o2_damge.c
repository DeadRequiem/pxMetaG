// O2 damage: while losing, the O2 goes down a frame (slower with the gas mask), then the life; otherwise the O2 comes
// back; while hurt the life goes down too. At no life it runs the 'e' procedure and ends the game.
#include "sdk.h"
#include "actor.h"
#include "gcl.h"
#include "message.h"
#include "sound.h"
#include "snake.h"
#include "gamed.h"
#include "stageutil.h"

typedef struct {
    actor head;
    int map;
    int name;
    int o2_frac;                        // O2 lost, in 4096ths, below one
    int o2_rate;                        // the 'o' option's first value
    int life_frac;
    int life_rate;                      // the 'o' option's second value: lost a frame with no O2, in 4096ths
    int hurt_rate;                      // the 'h' option
    int mask;                           // the 'm' option (1)
    int refill_frac;
    int refill_rate;                    // the 'r' option
    int losing;                         // losing O2, else getting it back
    int hurt;
    int count;                          // frames losing life
    int proc;                           // the 'e' option: run at the game's end, with 0xEF61 or 0xB9AA
} o2_damge_work;

extern int GM_GameStatus;
extern short gamed_o2;                  // gamed.c's
extern int gamed_over_state;            // gamed.c's
void gamed_game_over(void);             // gamed.c's
// In each stage's data:
extern char o2_damge_file[];            // "o2_damge.c"
// Runs proc, if not 0, with one argument.
void o2_damge_proc_run_arg(int proc, int arg)
{
    script_args args;
    int value;

    value = arg;
    if (proc) {
        args.argc = 1;
        args.argv = &value;
        GCL_ExecProc(proc, &args);
    }
}


void o2_damge_act(o2_damge_work *work)
{
    message *msg;
    int n;
    int damage;
    int hit;
    int div;
    int t;
    int life;

    damage = 0;
    hit = 0;
    n = message_receive(work->name, &msg);
    for (; n > 0; n--, msg++) {
        switch (msg->data[0]) {         // words not found for these codes
        case 0x6FE7:
            work->losing = 1;
            break;
        case 0x92E5:
            work->losing = 0;
            break;
        case 0x4E29:
            work->hurt = 1;
            break;
        case 0x9A5E:
            work->hurt = 0;
            break;
        case 0xFAA5:
            work->o2_rate = msg->data[1];
            work->life_rate = msg->data[2];
            break;
        case 0xD8E7:
            work->hurt_rate = msg->data[1];
            break;
        case 0x344B:
            work->mask = msg->data[1];
            break;
        }
    }
    if (gamed_over_state) {
        return;
    }
    if (work->losing) {
        if (var_link[15] == 7) {
            div = work->mask;
        } else {
            div = 1;
        }
        t = work->o2_frac + work->o2_rate / div;
        div = t >> 12;                  // now the O2 lost
        work->o2_frac = t & 0xFFF;
        gamed_o2 -= div;
        if (gamed_o2 < 0) {
            damage = work->life_rate;
            gamed_o2 = 0;
            hit = 1;
        }
    } else {
        t = work->refill_frac + work->refill_rate;
        work->refill_frac = t & 0xFFF;
        gamed_o2 += t >> 12;
        if (gamed_o2 > 1024) {
            gamed_o2 = 1024;
        }
    }
    if (work->hurt) {
        hit = 1;
        damage += work->hurt_rate;
    }
    if (var_link[11] <= 0) {
        return;
    }
    life = work->life_frac;
    life += damage;
    damage = life >> 12;                // now the life lost
    if (hit && (++work->count & 15) == 0) {
        sound_play_at(0, 106);
        GM_GameStatus |= 0x2000000;
    }
    var_link[11] -= damage;
    work->life_frac = life & 0xFFF;
    if (var_link[11] > 0 || gamed_over_state || snake_ration_ready()) {
        return;
    }
    o2_damge_proc_run_arg(work->proc, (gamed_flags & 0x40) ? 0xEF61 : 0xB9AA);
    gamed_game_over();
}

void o2_damge_die(o2_damge_work *work)
{
}

int o2_damge_init(o2_damge_work *work, int name, int map)
{
    if (GCL_GetOption('o')) {
        work->o2_rate = parse_int(parse_next());
        work->life_rate = parse_int(parse_next());
    }
    work->hurt_rate = option_int0('h');
    work->mask = option_int('m', 1);
    work->refill_rate = option_int0('r');
    work->proc = option_int0('e');
    if (GCL_GetOption('i')) {
        work->losing = parse_int(parse_next());
        work->hurt = parse_int(parse_next());
    }
    work->life_frac = 0;
    work->o2_frac = 0;
    work->refill_frac = 0;
    return 0;
}

void *o2_damge_new(int name, int map)
{
    o2_damge_work *work;

    work = actor_new(5, sizeof(o2_damge_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)o2_damge_act, (actor_routine)o2_damge_die, o2_damge_file);
        if (o2_damge_init(work, name, map) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        work->map = map;
        work->name = name;
    }
    return work;
}
