// Traps: the table a stage's trap command (0xD4CB, name_code("trap")) sets, each entry answering events by
// name, code and map, with conditions, and running a script procedure or block when met.
#include "sdk.h"
#include "gcl.h"
#include "hzd.h"
#include "pad.h"
#include "trapcmd.h"
#include "gamed.h"
#include "delay.h"


int trap_status_bits[10] = {            // condition 2: the status bit needed (0: none of 0xFBFEF set)
    0, 0x20, 0x40, 0x08, 0x800, 0x10000, 0x20000, 0x1000, 0x04, 0x01,
};

int trap_buttons[4] = { 0x20, 0x80, 0x40, 0x10 }; // condition 4: the button needed pressed

int trap_count;
trap_entry *trap_table;

static __inline__ int trap_match(int a, int b)
{
    return a == 0 || a == b;
}

static __inline__ int trap_turn(int from, int to)
{
    int d;

    d = (to - from) & 0xFFF;
    if (d > 2048) {
        d = 4096 - d;
    }
    return d;
}

static __inline__ int trap_tests(trap_entry *t, trap_event *ev)
{
    int bits;

    if (!(t->test & 0xF)) {
        return 1;
    }
    if (t->test & 1) {
        if (trap_turn(t->dir, ev->pos.pad) > t->range) {
            return 0;
        }
    }
    if (t->test & 2) {
        bits = trap_status_bits[t->status];
        if (bits) {
            if (!(gamed_flags & bits)) {
                return 0;
            }
        } else if (gamed_flags && (gamed_flags & 0xFBFEF)) {
            return 0;
        }
    }
    if (t->test & 4) {
        if (gamed_flags & 0x80) {
            return 0;
        }
        if (!(pads[0].press & trap_buttons[t->button])) {
            return 0;
        }
    }
    return 1;
}

void trap_set(int unused, trap_entry *table, int n)
{
    trap_count = n;
    trap_table = table;
}

void trap_clear(int maps)
{
    trap_entry *t;
    int n;

    t = trap_table;
    for (n = trap_count; n > 0; n--, t++) {
        if (!(t->maps & maps)) {
            t->flags &= 0x7F;
        }
    }
}

void trap_event_init(trap_event *ev, int name)
{
    int i;
    unsigned short *p;

    ev->name = name;
    ev->code = ev->what = ev->n = 0;
    p = ev->list;
    for (i = 6; i > 0; i--) {
        *p++ = 0;
    }
    ev->pos.vx = ev->pos.vy = ev->pos.vz = 0;
}

// Seven arguments: what, name, code, x, y, z, and kind (0 trap_check, 1 a list, 2 event 0x50AE).
void trap_run(trap_entry *t, trap_event *ev, int code, int kind)
{
    script_args args;
    int values[7];
    int what, name, x, y, z, delay;

    what = ev->what;
    name = ev->name;
    x = ev->pos.vx;
    y = ev->pos.vy;
    z = ev->pos.vz;
    args.argc = 7;
    args.argv = values;
    delay = t->delay;
    values[0] = what;
    values[1] = name;
    values[2] = code;
    values[3] = x;
    values[4] = y;
    values[5] = z;
    values[6] = kind;
    if (delay) {
        delay_new(t->proc, &args, delay);
    } else if (t->test & 0x80) {
        GCL_ExecProc(t->proc, &args);
    } else {
        GCL_ExecBlock((unsigned char *)t->proc, &args);
    }
}

// Event 0x50AE: only entries without conditions; flag 2 also answers the name 0x21CA.
void trap_check_plain(hzd_handler *hzd, trap_event *ev, int mode)
{
    trap_entry *t;
    int n, code;
    int name, ecode, what;

    n = trap_count;
    t = trap_table;
    name = ev->name;
    ecode = ev->code;
    what = ev->what;
    for (n--; n >= 0; t++, n--) {
        if (!trap_match(t->what, what)) {
            continue;
        }
        if (!(t->maps & hzd->maps)) {
            continue;
        }
        if (!trap_match(t->name, name)) {
            if (!(t->flags & 2)) {
                continue;
            }
            if (!trap_match(t->name, 0x21CA)) {
                continue;
            }
        }
        code = ecode;
        if (t->test & 0xF) {
            continue;
        }
        if (mode && trap_tests(t, ev)) {
            if (mode != 1 && !(t->test & 0x40)) {
                continue;
            }
        } else {
            t->flags &= 0x7F;
            code = 0xD5CC;
        }
        if (trap_match(t->code, code)) {
            trap_run(t, ev, code, 2);
        }
    }
}

// With mode 1 or more and the conditions holding, an entry is met: one with conditions runs once until no longer met
// (each time with 0x40), one without with mode 1 (each time with 0x40). Otherwise a met entry runs with code 0xD5CC.
void trap_check(hzd_handler *hzd, trap_event *ev, int mode)
{
    trap_entry *t;
    int n, code;
    int name, ecode, what;

    if (ev->name == 0x50AE) {
        trap_check_plain(hzd, ev, mode);
        return;
    }
    n = trap_count;
    t = trap_table;
    ecode = ev->code;
    what = ev->what;
    name = ev->name;
    for (n--; n >= 0; t++, n--) {
        if (!trap_match(t->what, what)) {
            continue;
        }
        if (!(t->maps & hzd->maps)) {
            continue;
        }
        if (!trap_match(t->name, name)) {
            continue;
        }
        code = ecode;
        if (mode && trap_tests(t, ev)) {
            if (!(t->test & 0xF)) {
                if (mode != 1 && !(t->test & 0x40)) {
                    continue;
                }
            } else {
                if (t->flags & 0x80) {
                    continue;
                }
                if (!(t->test & 0x40)) {
                    t->flags |= 0x80;
                }
            }
        } else {
            if ((t->test & 0xF) && !(t->test & 0x40)) {
                if (!(t->flags & 0x80)) {
                    continue;
                }
            }
            t->flags &= 0x7F;
            code = 0xD5CC;
        }
        if (trap_match(t->code, code)) {
            trap_run(t, ev, code, 0);
        }
    }
}

// Entries whose what is in the event's list and whose code answers code run; mask, if not 0, on their flags.
void trap_check_list(hzd_handler *hzd, trap_event *ev, int mask, int code)
{
    trap_entry *t;
    unsigned short *p;
    int n, k;
    int name;

    n = trap_count;
    t = trap_table;
    name = ev->name;
    for (n--; n >= 0; t++, n--) {
        if (!(t->maps & hzd->maps)) {
            continue;
        }
        if (mask && !(t->flags & mask)) {
            continue;
        }
        if (!trap_match(t->name, name)) {
            continue;
        }
        p = ev->list;
        for (k = ev->n; k > 0; k--, p++) {
            if (trap_match(t->what, *p) && trap_match(t->code, code)) {
                trap_run(t, ev, code, 1);
            }
        }
    }
}

// flags: 0x200 code 0xD5CC, 0x100 code 0x0DD2; its low byte the mask on the entries' flags.
void trap_check_flags(hzd_handler *hzd, trap_event *ev, int flags)
{
    if (flags & 0x200) {
        trap_check_list(hzd, ev, flags, 0xD5CC);
    }
    if (flags & 0x100) {
        trap_check_list(hzd, ev, flags, 0x0DD2);
    }
}

void trap_check_list_any(hzd_handler *hzd, trap_event *ev)
{
    trap_check_list(hzd, ev, 0, 0xD5CC);
}
