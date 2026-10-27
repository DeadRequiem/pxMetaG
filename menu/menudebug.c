// The debug pages: while the game is paused, pad 1's L1 turns through the memory areas, the frame's times, the
// ordering table, the objects and the textures. Nothing calls the routine that draws them in this build.
#include "sdk.h"
#include "actor.h"
#include "chanl.h"
#include "dg.h"
#include "gamed.h"
#include "gvd.h"
#include "mem.h"
#include "pad.h"
#include "menuman.h"
#include "menufont.h"
#include "menudebug.h"
#include "paddrv.h"

extern int GM_GameStatus;               // gamed.c's

extern dg_texture text_table[512];

static __inline__ void *debug_alloc(menu_prims *prims, int size)
{
    void *p;

    p = prims->next;
    prims->next += size;
    return p;
}

int debug_page_mem(menu_work *work, unsigned long *ot);
int debug_page_time(menu_work *work, unsigned long *ot);
int debug_page_ot(menu_work *work, unsigned long *ot);
int debug_page_obj(menu_work *work, unsigned long *ot);
int debug_page_tex(menu_work *work, unsigned long *ot);

// The memory page: each area as a bar 240 wide (y 120, 136, 152), its used stretches green and void ones white, runs
// of one kind joined, and the share used at the right. Returns the lines drawn plus one.
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
int debug_page_mem(menu_work *work, unsigned long *ot)
{
    mem_area *area;
    mem_unit *unit;
    LINE_F2 *l;
    LINE_G4 *g;
    unsigned long color;
    char *addr;
    int count;
    int size;
    int units;
    int used;
    int len;
    int x0;
    int x1;
    int i;
    int top;

    area = mem_areas;
    l = (LINE_F2 *)work->prims->next;
    work->prims->next += sizeof(LINE_F2);
    setlen(l, 3);
    l->x0 = 272;
    l->y0 = 120;
    l->x1 = 272;
    l->y1 = 168;
    *(unsigned long *)&l->r0 = 0xFF0000;
    setcode(l, 0x40);
    addPrim(ot, l);
    count = 1;
    for (i = 0; i < 3; i++, area++) {
        size = area->end - area->start;
        if (size == 0) {
            continue;
        }
        unit = area->unit;
        units = area->units;
        used = 0;
        for (; units > 0; units--, unit++) {
            addr = unit->addr;
            if (unit->state == 0) {
                continue;
            }
            if (unit->state == 1) {
                color = 0xFFFFFF;
                while (unit[1].state == 1 && units >= 3) {
                    unit++;
                    units--;
                }
            } else {
                color = 0xFF00;
                while ((unsigned)unit[1].state >= 2 && units >= 3) {
                    unit++;
                    units--;
                }
            }
            top = i * 16 + 120;
            x0 = (addr - area->start) * 240 / size + 32;
            x1 = (unit[1].addr - area->start) * 240 / size + 32;
            len = unit[1].addr - addr;
            if (count < 256) {
                g = (LINE_G4 *)work->prims->next;
                work->prims->next += sizeof(LINE_G4);
                g->x0 = x0;
                g->y0 = top;
                g->x1 = x1;
                g->y1 = top;
                g->x2 = x1;
                g->y2 = i * 16 + 134;
                g->x3 = x0;
                g->y3 = i * 16 + 134;
                *(unsigned long *)&g->r0 = 0;
                *(unsigned long *)&g->r1 = color;
                *(unsigned long *)&g->r2 = color;
                *(unsigned long *)&g->r3 = 0;
                setLineG4(g);
                addPrim(ot, g);
            }
            used += len;
            count++;
        }
        menu_number_at(work, ot, 300, 168 - (3 - i) * 12, used * 100 / size, 1);
    }
    return count;
}

short debug_time_frames = 0;            // frames summed for the averages, to 128
short debug_time_avg = 0;               // the selected stretch's average
int debug_time_sum = 0;
int debug_time_sel = 0;                 // the stretch shown (pad 2's L1 steps it): 0 the whole frame
short debug_time_frames2 = 0;
short debug_time_avg2 = 0;              // the whole frame's average
int debug_time_sum2 = 0;

// The times page: the frame's stretches (each renderer's, from chanl_times) as blue bars along a line 240 wide for 512
// ticks, the drawing's end in red, a scale every 24; the numbers are the selected stretch's time and average, the
// frame's average and its time, and the drawing's end. Returns the lines drawn.
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
int debug_page_time(menu_work *work, unsigned long *ot)
{
    LINE_G4 *g;
    LINE_G2 *l;
    unsigned short *p;
    unsigned short base;
    unsigned short d;
    int count;
    int x;
    int t;
    int n;
    int y;

    count = 0;
    p = (unsigned short *)chanl_times;
    base = *p++;
    x = 0;
    n = chanl_time_count - 1;
    y = 136;
    for (; n > 0; n--) {
        t = (unsigned short)(*p++ - base);
        if (t >= 512) {
            t = 511;
        }
        t = t * 240 / 512;
        count++;
        g = debug_alloc(work->prims, sizeof(LINE_G4));
        g->y1 = 136;
        g->y2 = 150;
        g->y3 = y + 14;
        g->y0 = y;
        y = 136;
        g->x0 = x + 32;
        g->x1 = t + 32;
        g->x2 = t + 32;
        g->x3 = x + 32;
        x = t;
        *(unsigned long *)&g->r0 = 0;
        *(unsigned long *)&g->r1 = 0xFF0000;
        *(unsigned long *)&g->r2 = 0xFF0000;
        *(unsigned long *)&g->r3 = 0;
        setLineG4(g);
        addPrim(ot, g);
    }
    if (pads[1].press & 4) {
        debug_time_sel = (debug_time_sel + 1) % chanl_time_count;
        debug_time_sum = 0;
        debug_time_frames = 0;
    }
    if (debug_time_sel == 0) {
        d = chanl_times[chanl_time_count - 1] - chanl_times[1];
    } else {
        d = chanl_times[debug_time_sel] - chanl_times[debug_time_sel - 1];
        menu_number_at(work, ot, 270, 168, debug_time_sel, 1);
    }
    debug_time_sum += d;
    if (++debug_time_frames >= 128) {
        debug_time_avg = debug_time_sum / debug_time_frames;
        debug_time_frames = 0;
        debug_time_sum = 0;
    }
    menu_number_at(work, ot, 300, 168, debug_time_avg, 1);
    debug_time_sum2 += (unsigned short)(chanl_times[chanl_time_count - 1] - base);
    if (++debug_time_frames2 >= 128) {
        debug_time_avg2 = debug_time_sum2 / debug_time_frames2;
        debug_time_frames2 = 0;
        debug_time_sum2 = 0;
    }
    menu_number_at(work, ot, 240, 168, debug_time_avg2, 1);
    menu_number_at(work, ot, 300, 144, (unsigned short)(chanl_times[chanl_time_count - 1] - base), 1);
    t = (unsigned short)(chanl_draw_end_time - base);
    if (t >= 512) {
        t = 511;
    }
    t = t * 240 / 512;
    y = 152;
    x = 32;
    t += x;
    count++;
    g = debug_alloc(work->prims, sizeof(LINE_G4));
    g->y2 = y + 14;
    g->y3 = y + 14;
    *(unsigned long *)&g->r1 = 255;
    *(unsigned long *)&g->r2 = 255;
    g->x1 = t;
    g->x2 = t;
    g->x0 = x;
    g->y0 = y;
    g->y1 = y;
    g->x3 = x;
    *(unsigned long *)&g->r0 = 0;
    *(unsigned long *)&g->r3 = 0;
    setLineG4(g);
    addPrim(ot, g);
    menu_number_at(work, ot, 300, 156, (unsigned short)(chanl_draw_end_time - base), 1);
    for (x = 0; x <= 240; x += 24) {
        l = debug_alloc(work->prims, sizeof(LINE_G2));
        l->x0 = x + 32;
        l->y0 = 132;
        l->x1 = x + 32;
        l->y1 = 164;
        if (x == 120) {
            *(unsigned long *)&l->r0 = 255;
        } else {
            *(unsigned long *)&l->r0 = 0xFF00;
        }
        count++;
        setlen(l, 4);
        *(unsigned long *)&l->r1 = 0;
        setcode(l, 0x50);
        addPrim(ot, l);
    }
    return count;
}

// The ordering table page: channel 1's table of the buffer being drawn, in 16 groups, each a green bar as high as half
// its primitives (176 at most), a blue line for none; the total at the right. Returns the bars drawn.
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
int debug_page_ot(menu_work *work, unsigned long *ot)
{
    unsigned long *table;
    unsigned long *p;
    unsigned long *q;
    LINE_F2 *l;
    LINE_G4 *g;
    int shift;
    int total;
    int count;
    int n;
    int x0;
    int x1;
    int i;

    total = 0;
    count = 0;
    table = chanl_channels[1].ot[1 - gv_buffer];
    shift = chanl_channels[1].bits - 4;
    l = (LINE_F2 *)work->prims->next;
    work->prims->next += sizeof(LINE_F2);
    setlen(l, 3);
    l->x0 = 32;
    l->y0 = 118;
    l->x1 = 272;
    l->y1 = 118;
    *(unsigned long *)&l->r0 = 0x800000;
    setcode(l, 0x40);
    addPrim(ot, l);
    for (i = 0; i < 16; i++) {
        p = table + ((i + 1) << shift);
        q = table + (i << shift);
        n = 0;
        while (q < p || p < table) {
            if (((P_TAG *)p)->len) {
                n++;
            }
            p = (unsigned long *)((*p & 0xFFFFFF) | 0x80000000);
        }
        total += n;
        x0 = i * 15;
        x1 = x0 + 13;
        x0 += 32;
        x1 += 32;
        if (n > 0) {
            n /= 2;
            if (n > 176) {
                n = 176;
            }
            count++;
            g = debug_alloc(work->prims, sizeof(LINE_G4));
            g->y1 = 168 - n;
            g->x0 = x0;
            g->y0 = 168;
            g->x1 = x0;
            g->x2 = x1;
            g->y2 = 168 - n;
            g->x3 = x1;
            g->y3 = 168;
            *(unsigned long *)&g->r0 = 0;
            *(unsigned long *)&g->r1 = 0xFF00;
            *(unsigned long *)&g->r2 = 0xFF00;
            *(unsigned long *)&g->r3 = 0;
            setLineG4(g);
            addPrim(ot, g);
        } else {
            g = debug_alloc(work->prims, sizeof(LINE_G4));
            g->x0 = x0;
            g->y0 = 168;
            g->x1 = x0;
            g->y1 = 168;
            g->x2 = x1;
            g->y2 = 168;
            g->x3 = x1;
            g->y3 = 168;
            *(unsigned long *)&g->r0 = 0;
            *(unsigned long *)&g->r1 = 0xFF0000;
            *(unsigned long *)&g->r2 = 0xFF0000;
            *(unsigned long *)&g->r3 = 0;
            setLineG4(g);
            addPrim(ot, g);
        }
    }
    menu_number_at(work, ot, 272, 156, total, 1);
    return count;
}

// The objects page: channel 1's objects, a blue tick for each and a pixel for each of its parts along a line, runs of
// parts on screen green and off screen red; the totals at the right. Returns the runs drawn.
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
int debug_page_obj(menu_work *work, unsigned long *ot)
{
    dg_obj **queue;
    dg_obj *obj;
    dg_part *part;
    LINE_G2 *l;
    LINE_G4 *g;
    unsigned long color;
    unsigned long last;
    int n_objs;
    int parts;
    int seen;
    int start;
    int count;
    int clipped;
    int total;
    int from;
    int x;
    int y;

    seen = 0;
    start = 0;
    n_objs = chanl_channels[1].objs;
    y = 152;
    queue = (dg_obj **)chanl_channels[1].queue;
    last = 0;
    count = 0;
    clipped = 0;
    total = 0;
    x = 32;
    for (; n_objs > 0; n_objs--) {
        obj = *queue++;
        l = (LINE_G2 *)work->prims->next;
        work->prims->next += sizeof(LINE_G2);
        setlen(l, 4);
        l->y0 = y - 6;
        l->y1 = y + 19;
        *(unsigned long *)&l->r0 = 0xFF0000;
        l->x0 = x;
        l->x1 = x;
        *(unsigned long *)&l->r1 = 0;
        setcode(l, 0x50);
        addPrim(ot, l);
        parts = obj->n_parts;
        if (parts <= 0) {
            continue;
        }
        part = obj->parts;
        do {
            x++;
            seen++;
            if (part->on_screen) {
                color = 0xFF00;
            } else {
                color = 255;
                clipped++;
            }
            if (last == 0) {
                last = color;
            }
            if (color != last) {
                count++;
                from = start + 32;
                start = seen;
                g = debug_alloc(work->prims, sizeof(LINE_G4));
                g->y0 = y;
                g->y1 = 152;
                g->y2 = 165;
                g->y3 = y + 13;
                y = 152;
                *(unsigned long *)&g->r1 = last;
                *(unsigned long *)&g->r2 = last;
                last = color;
                g->x0 = from;
                g->x1 = x;
                g->x2 = x;
                g->x3 = from;
                *(unsigned long *)&g->r0 = 0;
                *(unsigned long *)&g->r3 = 0;
                setLineG4(g);
                addPrim(ot, g);
            }
            part++;
            parts--;
            total++;
        } while (parts > 0);
    }
    if (start != seen) {
        count++;
        g = debug_alloc(work->prims, sizeof(LINE_G4));
        g->x1 = seen + 32;
        g->x2 = seen + 32;
        g->y2 = 165;
        g->y3 = y + 13;
        g->x0 = start + 32;
        g->x3 = start + 32;
        g->y0 = y;
        g->y1 = 152;
        *(unsigned long *)&g->r0 = 0;
        *(unsigned long *)&g->r1 = last;
        *(unsigned long *)&g->r2 = last;
        *(unsigned long *)&g->r3 = 0;
        setLineG4(g);
        addPrim(ot, g);
    }
    menu_text_at(300, 128, 1);
    menu_printf("TOTAL %d\n", total);
    menu_printf("CLIP %d\n", clipped);
    return count;
}

unsigned char debug_page;               // the page shown (debug_pages), 0 none
short debug_tex_hold;                   // frames before a held direction steps again; -1 when let go
dg_texture *debug_tex;                  // the texture shown

// The textures page: pad 1's left and right step through text_table's textures (10 frames, then every 2), the one
// shown drawn at the screen's centre with its number, code, extra byte, place and size. Returns 0 if there is none.
int debug_page_tex(menu_work *work, unsigned long *ot)
{
    POLY_FT4 *f;
    dg_texture *p;
    unsigned short held;
    int dir;
    int k;
    int x;
    int y;
    int w;
    int h;
    int u;
    int v;

    held = pads[0].status;
    p = debug_tex;
    dir = 0;
    if (held & 0x2000) {
        dir = 1;
    } else if (held & 0x8000) {
        dir = -1;
    } else {
        debug_tex_hold = -1;
    }
    if (dir != 0) {
        if (debug_tex_hold <= 0) {
            for (k = 512; k > 0; k--) {
                p += dir;
                if (p == &text_table[512]) {
                    p -= 512;
                }
                if (p < text_table) {
                    p = &text_table[511];
                }
                if (p->id != 0) {
                    break;
                }
            }
            if (debug_tex_hold < 0) {
                debug_tex_hold = 10;
            } else if (debug_tex_hold == 0) {
                debug_tex_hold = 2;
            }
        }
        debug_tex_hold--;
    }
    if (p->id == 0) {
        return 0;
    }
    debug_tex = p;
    menu_text_at(300, 128, 1);
    menu_printf("No %d\n", p - text_table);
    menu_printf("ID %d\n", p->id);
    menu_printf("COL %d\n", p->extra);
    menu_printf("x %d y %d\n", p->u, p->v);
    menu_printf("w %d h %d\n", p->w + 1, p->h + 1);
    f = (POLY_FT4 *)work->prims->next;
    work->prims->next += sizeof(POLY_FT4);
    setlen(f, 9);
    *(unsigned long *)&f->r0 = 0x808080;
    setcode(f, 0x2C);
    f->clut = p->clut;
    f->tpage = p->tpage;
    w = p->w;
    h = p->h;
    u = p->u;
    v = p->v;
    x = (319 - w) / 2;
    y = (239 - h) / 2;
    f->x0 = x;
    f->y0 = y;
    f->x1 = x + w;
    f->y1 = y;
    f->x2 = x;
    f->y2 = y + h;
    f->x3 = x + w;
    f->y3 = y + h;
    f->u0 = u;
    f->v0 = v;
    f->u1 = u + w;
    f->v1 = v;
    f->u2 = u;
    f->v2 = v + h;
    f->u3 = u + w;
    f->v3 = v + h;
    addPrim(ot, f);
    return 1;
}

int menu_prims_used = 0;                // the menus' primitive bytes the last frame used (menuman.c)

// The pages, by number (0 none), and their names.
debug_page_fn debug_pages[6] = {0, debug_page_mem, debug_page_time, debug_page_ot, debug_page_obj, debug_page_tex};
char *debug_page_names[6] = {"", "mem", "pow", "ply", "obj", "tex"};

// Draws the page shown and its name, with the share of the menus' primitive buffer used; while the game is paused,
// pad 1's L1 turns the pages (the texture page also pauses level 4). With GM_GameStatus 0x1000000 the times page
// alone.
void debug_pages_draw(menu_work *work, unsigned long *ot)
{
    paddrv_buttons(2);
    if (GM_GameStatus & 0x1000000) {
        debug_page_time(work, ot);
        return;
    }
    if (!(gamed_flags & 0x8000) && actor_pause_mask && (pads[0].press & 4)) {
        if (debug_page == 5) {
            actor_pause_mask &= ~4;
        }
        if (++debug_page == 6) {
            debug_page = 0;
        }
        if (debug_page == 5) {
            actor_pause_mask |= 4;
        }
        return;
    }
    if (debug_page == 0) {
        return;
    }
    menu_text_at(300, 8, 1);
    menu_number(menu_prims_used * 100 / 8192);
    menu_text_at(300, 112, 1);
    menu_printf(debug_page_names[debug_page]);
    debug_pages[debug_page](work, ot);
}

void debug_pages_init(menu_work *work)
{
    debug_tex = text_table;
    debug_page = 0;
    debug_tex_hold = -1;
}

void debug_pages_reset(menu_work *work)
{
    debug_page = 0;
}
