// Countdown: a time limit drawn in place of the radar and counted down as it is drawn ('t' seconds, else 10000
// frames); at 0, or when it ends first, its 'p' procedure runs with the seconds left.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "gcl.h"
#include "radar.h"
#include "radio.h"

extern int gv_frame_count;

// In each stage's data:
extern int countdwn_time;               // frames left
extern int countdwn_proc;               // 'p', or -1
extern dg_texture *countdwn_tex0;       // code 0xA0F4 (word not found)
extern dg_texture *countdwn_tex1;       // code 0xA1BC (word not found)
extern radio_digits countdwn_look_b;    // the seconds' and minutes' digits
extern radio_digits countdwn_look_a;    // the hundredths' digits
extern unsigned char countdwn_digit_x[6];   // 3, 13, 27, 37, 51, 59
extern unsigned char countdwn_digit_y[6];   // 32, 32, 32, 32, 35, 35
extern unsigned char countdwn_dots[8];      // the two colons' dots, x and y: 24, 36, 24, 43, 48, 37, 48, 44
extern unsigned char countdwn_bars[2][4];   // x, y, w, h: 1, 29, 67, 1 and 1, 50, 67, 1
extern char countdwn_file[];            // "countdwn.c"

// A texture's quad at (x, y), shaded the same on all three colours, half-transparent.
void countdwn_draw_tex(menu_prims *prims, int x, int y, int shade, dg_texture *tex)
{
    POLY_FT4 *p;
    int u0;
    int u1;
    int v0;
    int v1;

    p = (POLY_FT4 *)prims->next;
    prims->next += sizeof(POLY_FT4);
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
    setRGB0(p, shade, shade, shade);
    p->x0 = x;
    p->y0 = y;
    p->x1 = x + tex->w;
    p->y1 = y;
    p->x2 = x;
    p->y2 = y + tex->h;
    p->x3 = x + tex->w;
    p->y3 = y + tex->h;
    setlen(p, 9);
    setcode(p, 0x2E);
    addPrim(prims->ot, p);
}

// The procedure run once, with the seconds left as its one argument.
void countdwn_run_proc(void)
{
    script_args args;
    int argv[1];

    if (countdwn_proc >= 0) {
        args.argc = 1;
        args.argv = argv;
        argv[0] = countdwn_time / 30;
        GCL_ForceExecProc(countdwn_proc, &args);
        countdwn_proc = -1;
    }
}

// In the radar's place each frame, a frame off the time (the procedure at 0): minutes, seconds and hundredths, two
// colons lit in the second half of each second, two bars, the textures (the first dimming), on a red tile.
// Not built: kept as assembly until it matches (open-items.md).
void countdwn_draw(menu_work *work, unsigned long *ot)
{
    TILE *t;
    DR_TPAGE *tp;
    radio_digits *look;
    unsigned char *bar;
    int left;
    int base;
    unsigned long color;
    int shade;
    int n;
    int tens;
    int i;

    left = countdwn_time * 100 / 30;
    if (countdwn_time > 0) {
        if (--countdwn_time == 0) {
            countdwn_run_proc();
        }
    }
    for (i = 0; i < 8; i += 2) {
        t = (TILE *)work->prims->next;
        work->prims->next += sizeof(TILE);
        t->x0 = countdwn_dots[i] - 34;
        t->y0 = countdwn_dots[i + 1] - 26;
        t->w = 1;
        t->h = 2;
        color = 0x182589;
        if (left % 100 < 50) {
            color = 0x818;
        }
        setlen(t, 3);
        *(unsigned long *)&t->r0 = color;
        setcode(t, 0x62);
        addPrim(ot, t);
    }
    look = &countdwn_look_a;
    base = 100;
    for (i = 5; i >= 0; i -= 2) {
        n = left % base;
        tens = n / 10;
        left /= base;
        radio_draw_digit(work->prims, countdwn_digit_x[i] - 34, countdwn_digit_y[i] - 26, n % 10, look, 1);
        radio_draw_digit(work->prims, countdwn_digit_x[i - 1] - 34, countdwn_digit_y[i - 1] - 26, tens, look, 1);
        look = &countdwn_look_b;
        base = 60;
    }
    bar = countdwn_bars[0];
    for (i = 2; i > 0; i--) {
        t = (TILE *)work->prims->next;
        work->prims->next += sizeof(TILE);
        t->x0 = bar[0] - 34;
        t->y0 = bar[1] - 26;
        t->w = bar[2];
        t->h = bar[3];
        *(unsigned long *)&t->r0 = 0x182589;
        setlen(t, 3);
        setcode(t, 0x62);
        addPrim(ot, t);
        bar += 4;
    }
    tp = (DR_TPAGE *)work->prims->next;
    work->prims->next += sizeof(DR_TPAGE);
    tp->code[0] = 0xE100045F;
    setlen(tp, 1);
    addPrim(ot, tp);
    shade = gv_frame_count % 16;
    if (shade < 8) {
        shade = 128 - shade * 16;
    } else {
        shade = 128;
    }
    countdwn_draw_tex(work->prims, -34, -25, shade, countdwn_tex0);
    countdwn_draw_tex(work->prims, -33, -13, 128, countdwn_tex1);
    t = (TILE *)work->prims->next;
    work->prims->next += sizeof(TILE);
    setlen(t, 3);
    t->x0 = -34;
    t->w = 69;
    t->y0 = -26;
    t->h = 52;
    *(unsigned long *)&t->r0 = 222;
    setcode(t, 0x62);
    addPrim(ot, t);
    tp = (DR_TPAGE *)work->prims->next;
    work->prims->next += sizeof(DR_TPAGE);
    setlen(tp, 1);
    tp->code[0] = 0xE100041F;
    addPrim(ot, tp);
}

// The frames left, as other code reads and sets it (in s18a, Liquid's and one other unit).
int countdwn_get_time(void)
{
    return countdwn_time;
}

void countdwn_set_time(int time)
{
    countdwn_time = time;
}

void countdwn_die(actor *work)
{
    radar_set_draw(0);
    countdwn_run_proc();
}

void countdwn_act(actor *work)
{
}

void *countdwn_start(int time, int proc)
{
    actor *work;

    countdwn_time = time;
    countdwn_proc = proc;
    countdwn_tex0 = text_get(0xA0F4);
    countdwn_tex1 = text_get(0xA1BC);
    work = actor_new(5, sizeof(actor));
    if (work) {
        actor_set_routines(work, countdwn_act, countdwn_die, countdwn_file);
        radar_set_draw(countdwn_draw);
    }
    return work;
}

void *countdwn_new(void)
{
    int time;
    int proc;

    time = 10000;
    proc = -1;
    if (GCL_GetOption('t')) {
        time = parse_next_int() * 30;
    }
    if (GCL_GetOption('p')) {
        proc = parse_next_int();
    }
    return countdwn_start(time, proc);
}
