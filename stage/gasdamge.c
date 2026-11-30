// Gas damage: in a frame gasdamge_gas asks for it, O2 is lost (slower with the gas mask), then the life; the O2
// comes back unless the word says so. The word is cleared each frame; nothing in these stages sets it.
#include "sdk.h"
#include "actor.h"
#include "gcl.h"
#include "stageutil.h"

typedef struct {
    actor head;
    int map;
    int name;
    int o2_frac;                        // O2 lost, in 4096ths, below one
    int o2_rate;                        // the 'o' option
    int life_frac;
    int life_rate;                      // the 'h' option: life lost a frame with no O2, in 4096ths
    int mask;                           // the 'm' option: the O2 rate's divisor with the gas mask (item 7) on
    int refill_frac;
    int refill_rate;                    // the 'r' option
} gasdamge_work;

extern short gamed_o2;                  // gamed.c's
// In each stage's data:
extern int gasdamge_gas;                // a frame's ask: not 0 to lose O2; bit 1 the O2 back at an eighth, bit 2 not
extern char gasdamge_file[];            // "gasdamge.c"

void gasdamge_act(gasdamge_work *work)
{
    int div;
    int t;
    int flags;
    int life;

    if (gasdamge_gas) {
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
            gamed_o2 = 0;
            life = work->life_frac + work->life_rate;
            var_link[11] -= life >> 12;
            work->life_frac = life & 0xFFF;
        }
    }
    flags = gasdamge_gas;
    if (!(flags & 2)) {
        t = work->refill_frac;
        div = work->refill_rate;        // now the rate
        if (flags & 1) {
            div >>= 3;
        }
        t += div;
        work->refill_frac = t & 0xFFF;
        gamed_o2 += t >> 12;
        if (gamed_o2 > 1024) {
            gamed_o2 = 1024;
        }
    }
    gasdamge_gas = 0;
}

void gasdamge_die(gasdamge_work *work)
{
    gasdamge_gas = 0;
}

int gasdamge_init(gasdamge_work *work, int name, int map)
{
    work->o2_rate = option_int0('o');
    work->life_rate = option_int0('h');
    work->mask = option_int0('m');
    work->refill_rate = option_int0('r');
    work->life_frac = 0;
    work->o2_frac = 0;
    work->refill_frac = 0;
    return 0;
}

void *gasdamge_new(int name, int map)
{
    gasdamge_work *work;

    work = actor_new(5, sizeof(gasdamge_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)gasdamge_act, (actor_routine)gasdamge_die, gasdamge_file);
        if (gasdamge_init(work, name, map) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        work->map = map;
        work->name = name;
    }
    return work;
}
