// The radar: the map's walls around the player, the player and the other controls as dots with their cones of
// sight, and in an alert the alert's display (bars, a gauge, a four-digit count), all drawn by the menu actor.
#include "sdk.h"
#include "actor.h"
#include "chanl.h"
#include "control.h"
#include "error.h"
#include "gcl.h"
#include "gte.h"
#include "gvd.h"
#include "hzd.h"
#include "map.h"
#include "prim.h"
#include "sound.h"
#include "util.h"
#include "menuman.h"
#include "menupanel.h"
#include "radar.h"

extern int GM_GameStatus;               // gamed.c's
extern int gamed_flags;
extern int gamed_alert_phase;
extern int gamed_alert_timer;
extern int map_shown;
extern unsigned char digit_segments[10]; // radio.c's: the seven segments of each digit, a bit each


void radar_act(menu_work *work, unsigned long *ot);

static __inline__ void *radar_alloc(menu_prims *prims, int size)
{
    void *p;

    p = prims->next;
    prims->next += size;
    return p;
}

// The scratchpad while the map is drawn.
typedef struct {
    SVECTOR pos;                        // the player's; vy its height for the walls
    int x_min, x_max;
    int z_min, z_max;
    int y_top, y_bottom;
    xz_pair v0, v1;                     // a wall's ends, for the GTE
} radar_scratch;

#define RADAR_SCRATCH ((radar_scratch *)0x1F800000)

int radar_scale = 13;                   // map units per pixel, in 4096ths
int radar_width = 0x5555;               // the map shown, in map units
int radar_height = 0x3FFF;
radar_draw_fn radar_draw_instead = 0;   // drawn in place of the radar

MATRIX radar_matrix;                    // map to radar: the scale, then the player's position taken off

// The map's scale (4096: as normal), and the matrix and size of map shown that follow from it.
void radar_set_scale(int scale)
{
    VECTOR v;
    int t;

    radar_scale = scale * 13 / 4096;
    if (radar_scale <= 0) {
        assertion_failed("radar.c", 107);
    }
    t = 0xD0000 / radar_scale;
    radar_width = t / 3;
    radar_height = t / 4;
    radar_matrix = prim_identity;
    v.vz = radar_scale;
    v.vy = radar_scale;
    v.vx = radar_scale;
    ScaleMatrix(&radar_matrix, &v);
}

// Each cone's colours, by the control's attribute >> 12: at the control, at the far edge.
struct {
    unsigned long apex, edge;
} radar_cone_colors[3] = {
    {0x808000, 0x100000}, {0xA0, 0x10}, {0xA0A0, 0x808}
};

// u, v, w, h in the radar's texture: [2k] the label and [2k + 1] the banner of display k (0 to 3), [8] the
// line under a banner, [9] a digit, [10] the gauge (u, v only).
unsigned char radar_uv[11][4] = {
    {0x80, 0x50, 0x1C, 0x0C}, {0x80, 0x5C, 0x2C, 0x07}, {0x9C, 0x50, 0x1C, 0x0C}, {0x80, 0x63, 0x3A, 0x07},
    {0xB8, 0x50, 0x1C, 0x0C}, {0xB4, 0x5C, 0x2C, 0x07}, {0x8A, 0x6A, 0x3A, 0x0C}, {0x8A, 0x76, 0x3A, 0x07},
    {0xBC, 0x63, 0x24, 0x03}, {0x80, 0x6A, 0x0A, 0x10}, {0xC4, 0x66, 0x1C, 0x16}
};

// The digits' four palettes, 16 colours each (radar_count sets colours 1 to 7, the segments).
unsigned short radar_palette[64] = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0xC210,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0xC210,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0xC210,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0xC210
};

unsigned long radar_colors[4] = {0x182589, 0x184789, 0x182589, 0x338918};

// x, y, w, h of the three tiles of the count's display.
unsigned char radar_tiles[3][4] = {{0x07, 0x1D, 0x37, 0x01}, {0x07, 0x32, 0x37, 0x01}, {0x21, 0x2E, 0x03, 0x02}};

// The noise and background of alert phases 1 to 3, and none (4).
unsigned long radar_phase_colors[4] = {0x48A000, 0x6E6E, 0xDE, 0x181800};

RECT radar_palette_rect = {992, 382, 32, 2};
unsigned short radar_cluts[4] = {0x5FBE, 0x5FBF, 0x5FFE, 0x5FFF};
unsigned short radar_lit[4] = {0x8C91, 0x8D11, 0x8C91, 0x9A23};
unsigned short radar_unlit[4] = {0x8023, 0x8023, 0x8023, 0};
int radar_gauge_steps = 0;
int radar_gauge_frames = 0;

unsigned char *radar_image;             // resource 41: w at +2, h at +3, the pixels from +4

void radar_set_draw(radar_draw_fn f)
{
    radar_draw_instead = f;
}

// A cone of sight: a shaded triangle and its far edge from (x, y), cone[0] its direction, cone[1] its length,
// cone[2] its width (angles in 4096ths of a turn).
void radar_cone(menu_work *work, unsigned long *ot, unsigned short *cone, int x, int y, unsigned long apex,
                unsigned long edge, int scale)
{
    SVECTOR left, right, mid;
    POLY_G4 *p;
    int len;

    len = cone[1] * scale / 4096 * 3 / 2;
    vec_from_dir(cone[0], len, &mid);
    vec_from_dir(angle_diff(cone[0], cone[2] / 2), len, &left);
    vec_from_dir(angle_diff(cone[0], -cone[2] / 2), len, &right);
    p = radar_alloc(work->prims, sizeof(POLY_G4));
    p->x0 = x - right.vx;
    p->y0 = right.vz + y;
    p->x1 = x;
    p->y1 = y;
    p->x2 = mid.vx + x;
    p->y2 = mid.vz + y;
    p->x3 = x - left.vx;
    p->y3 = left.vz + y;
    setlen(p, 8);
    *(unsigned long *)&p->r1 = apex;
    *(unsigned long *)&p->r0 = edge;
    *(unsigned long *)&p->r2 = edge;
    *(unsigned long *)&p->r3 = edge;
    setcode(p, 0x3A);
    addPrim(ot, p);
}

// The radar's border.
void radar_draw_border(menu_work *work, unsigned long *ot)
{
    int x, y;

    x = work->radar_x;
    y = work->radar_y;
    menu_tile(work->prims, x + 234, y + 15, 1, 53, 0);
    menu_tile(work->prims, x + 234, y + 15, 70, 1, 0);
    menu_tile(work->prims, x + 304, y + 15, 1, 54, 0);
    menu_tile(work->prims, x + 234, y + 68, 70, 1, 0);
}

// The map: the player (blinking) and the other controls shown on the radar, each with its cone if it has one,
// then the walls of the areas shown and those added to the maps' handlers; bright where their height is near
// the player's. alert: the background white, not dark green.
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
void radar_draw_map(menu_work *work, unsigned long *ot, int alert)
{
    control **cp;
    control *c;
    map_record *map;
    TILE_1 *dot;
    TILE_1 *me;
    TILE *t;
    DR_TPAGE *tp;
    unsigned long *list;
    LINE_F2 *line;
    unsigned char *end;
    unsigned short cone[3];
    hzd_handler *h;
    hzd_area *area;
    hzd_rec *rec;
    hzd_rec *walls;
    hzd_rec **wallp;
    unsigned char *flags, *codes;
    int scale, px, pz, n, x, z, k, attr, dy, in, x2, z2, pass, bit, off, mask, w2;
    unsigned long color;
    unsigned long *to;

    if (GM_GameStatus < 0) {
        return;
    }
    cp = control_list;
    c = *cp++;
    RADAR_SCRATCH->pos = c->pos;
    RADAR_SCRATCH->pos.vy = c->fixed_y;
    map = c->map;
    scale = radar_scale;
    if (!map) {
        return;
    }
    px = RADAR_SCRATCH->pos.vx * scale / 4096;
    pz = RADAR_SCRATCH->pos.vz * scale / 4096;
    if (gv_frame_count % 8 >= 2) {
        me = radar_alloc(work->prims, sizeof(TILE_1));
        setlen(me, 2);
        *(unsigned long *)&me->r0 = 0xC8C8C8;
        setcode(me, 0x68);
        me->x0 = 0;
        me->y0 = 0;
        addPrim(ot, me);
        if (gamed_flags & 1) {
            cone[0] = c->rot.vy;
            cone[1] = rcos(c->rot.vx) * 3 * 2048 / 4096;
            cone[2] = 600;
            radar_cone(work, ot, cone, 0, 0, 0x48A000, 0, scale);
        }
        for (n = control_count - 1; n > 0; n--) {
            c = *cp++;
            x = c->pos.vx * scale / 4096 - px;
            z = c->pos.vz * scale / 4096 - pz;
            attr = (unsigned short)c->attribute;
            if (!(attr & 1)) {
                continue;
            }
            if (!(attr & 8) && !(c->map->bits & map_shown)) {
                continue;
            }
            dot = radar_alloc(work->prims, sizeof(TILE_1));
            dot->x0 = x;
            dot->y0 = z;
            if (attr & 0x10) {
                setlen(dot, 2);
                *(unsigned long *)&dot->r0 = 0x80FF00;
                setcode(dot, 0x68);
                addPrim(me, dot);
                x2 = x - 2;
                z2 = z - 2;
                for (k = 0; k < 16; k++) {
                    dot = radar_alloc(work->prims, sizeof(TILE_1));
                    dot->x0 = x2 + rand() % 4;
                    dot->y0 = z2 + rand() % 4;
                    setlen(dot, 2);
                    *(unsigned long *)&dot->r0 = 0x64C800;
                    setcode(dot, 0x68);
                    addPrim(me, dot);
                }
                continue;
            }
            dy = c->pos.vy - RADAR_SCRATCH->pos.vy;
            in = 0;
            if (attr & 0x40) {
                in = (unsigned short)dy < 6000;
                attr |= 4;
            } else if (attr & 0x20 ? (unsigned int)(dy + 2749) < 4749 : (unsigned short)(dy + 2000) < 4000) {
                in = 1;
            }
            if (in) {
                setlen(dot, 2);
                *(unsigned long *)&dot->r0 = 0x64FF;
                setcode(dot, 0x68);
                addPrim(ot, dot);
                if (attr & 4) {
                    radar_cone(work, ot, (unsigned short *)c->radar, x, z, radar_cone_colors[attr >> 12].apex,
                               radar_cone_colors[attr >> 12].edge, scale);
                }
            } else {
                setlen(dot, 2);
                *(unsigned long *)&dot->r0 = 200;
                setcode(dot, 0x68);
                addPrim(me, dot);
            }
        }
        tp = radar_alloc(work->prims, sizeof(DR_TPAGE));
        tp->code[0] = 0xE100043F;
        setlen(tp, 1);
        addPrim(ot, tp);
    }
    list = (unsigned long *)work->prims->next;
    work->prims->next += sizeof(unsigned long);
    *list = 0;
    addPrim(ot, list);
    w2 = radar_width / 2;
    RADAR_SCRATCH->x_min = RADAR_SCRATCH->pos.vx - w2;
    RADAR_SCRATCH->x_max = RADAR_SCRATCH->pos.vx + w2;
    w2 = radar_height / 2;
    RADAR_SCRATCH->z_min = RADAR_SCRATCH->pos.vz - w2;
    RADAR_SCRATCH->z_max = RADAR_SCRATCH->pos.vz + w2;
    RADAR_SCRATCH->y_top = RADAR_SCRATCH->pos.vy + 1000;
    RADAR_SCRATCH->y_bottom = RADAR_SCRATCH->pos.vy - 800;
    line = (LINE_F2 *)work->prims->next;
    end = work->prims->end - 1024;
    radar_matrix.t[0] = -px;
    radar_matrix.t[1] = -pz;
    gte_SetRotMatrix(&radar_matrix);
    gte_SetTransMatrix(&radar_matrix);
    for (pass = 0; pass < 2; pass++) {
        h = 0;
        mask = map_hzd_areas;
        n = map->hzd->hzm->n_areas;
        bit = 1 << n;
        off = n * sizeof(hzd_area);
        for (;;) {
            if (pass == 0) {
                bit >>= 1;
                if (!bit) {
                    break;
                }
                off -= sizeof(hzd_area);
                if (!(mask & bit)) {
                    continue;
                }
                area = (hzd_area *)((char *)map->hzd->hzm->areas + off);
                flags = area->wall_flags;
                n = area->n_walls;
                walls = area->walls;
                codes = flags + n;
            } else {
                h = map_next_hzd(h);
                if (!h) {
                    break;
                }
                wallp = (hzd_rec **)h->walls;
                flags = h->wall_flags;
                codes = flags + h->max_walls;
                n = h->n_walls;
            }
            for (k = n; k > 0; k--, flags++, codes++) {
                if (pass == 0) {
                    rec = walls++;
                } else {
                    rec = *wallp++;
                }
                if (*flags & 0x80) {
                    continue;
                }
                *(long *)&RADAR_SCRATCH->v0 = *(long *)&rec->x0;
                if (RADAR_SCRATCH->x_max < RADAR_SCRATCH->v0.x) {
                    continue;
                }
                *(long *)&RADAR_SCRATCH->v1 = *(long *)&rec->x1;
                if (RADAR_SCRATCH->v1.x < RADAR_SCRATCH->x_min) {
                    continue;
                }
                if (RADAR_SCRATCH->v1.z < RADAR_SCRATCH->v0.z) {
                    if (RADAR_SCRATCH->z_max < RADAR_SCRATCH->v1.z || RADAR_SCRATCH->v0.z < RADAR_SCRATCH->z_min) {
                        continue;
                    }
                } else if (RADAR_SCRATCH->z_max < RADAR_SCRATCH->v0.z || RADAR_SCRATCH->v1.z < RADAR_SCRATCH->z_min) {
                    continue;
                }
                gte_ldvxy0(&RADAR_SCRATCH->v0);
                gte_rtv0tr();
                if ((rec->y0 <= RADAR_SCRATCH->y_top && rec->y0 + rec->h0 >= RADAR_SCRATCH->y_bottom) ||
                    (rec->y1 <= RADAR_SCRATCH->y_top && rec->y1 + rec->h1 >= RADAR_SCRATCH->y_bottom)) {
                    color = (*codes & 0x80) ? 0x404020B4 : 0x4048A000;
                    to = list;
                } else {
                    color = 0x40004000;
                    to = ot;
                }
                gte_stir12(&line->x0);
                gte_ldvxy0(&RADAR_SCRATCH->v1);
                gte_rtv0tr();
                *(unsigned long *)&line->r0 = color;
                line->tag = *to | 0x3000000;
                *to = (unsigned long)line & 0xFFFFFF;
                gte_stir12(&line->x1);
                line++;
                if ((unsigned char *)line > end) {
                    goto full;
                }
            }
        }
    }
full:
    work->prims->next = (unsigned char *)line;
    t = radar_alloc(work->prims, sizeof(TILE));
    t->x0 = -34;
    t->w = 69;
    t->y0 = -26;
    t->h = 52;
    *(unsigned long *)&t->r0 = alert ? 0xFFFF : 0x181800;
    setlen(t, 3);
    setcode(t, 0x62);
    addPrim(ot, t);
    tp = radar_alloc(work->prims, sizeof(DR_TPAGE));
    setlen(tp, 1);
    tp->code[0] = 0xE100041F;
    addPrim(ot, tp);
}

// A half-transparent sprite of the radar's texture: uv its u, v, w, h.
void radar_sprite(SPRT *s, int x, int y, unsigned char *uv, unsigned long color)
{
    s->x0 = x;
    s->y0 = y;
    s->u0 = uv[0];
    s->v0 = uv[1];
    s->w = uv[2];
    s->h = uv[3];
    s->clut = radar_cluts[0];
    setlen(s, 4);
    *(unsigned long *)&s->r0 = color;
    setcode(s, 0x66);
}

// Two bars either side of a sprite, out to the radar's edges, in the sprite's colour.
void radar_side_bars(menu_prims *prims, SPRT *s, unsigned char *uv)
{
    TILE *t, *t2;
    int x;

    t = (TILE *)prims->next;
    x = s->x0;
    prims->next += sizeof(TILE);
    t->x0 = -34;
    t->y0 = s->y0;
    t->w = x - t->x0;
    t->h = uv[3];
    *(unsigned long *)&t->r0 = *(unsigned long *)&s->r0;
    setlen(t, 3);
    setcode(t, 0x62);
    addPrim(prims->ot, t);
    t2 = radar_alloc(prims, sizeof(TILE));
    *t2 = *t;
    t2->x0 = x + uv[2];
    t2->w = 69 - t2->x0;
    addPrim(prims->ot, t2);
}

// The alert's banner and the line under it at y, blinking (faded towards black by the frame).
void radar_banner(menu_prims *prims, int y, int k)
{
    SPRT *s;
    unsigned char *uv;
    unsigned long color, faded;
    int f, d;

    color = radar_colors[k];
    f = gv_frame_count % 16;
    if (f < 8) {
        d = f << 9;
        gte_ldfcdir(0, 0, 0);
        gte_lddp(d);
        gte_ldrgb(&color);
        gte_dpcs();
        gte_strgb(&faded);
        color = faded;
    }
    uv = radar_uv[k * 2 + 1];
    s = radar_alloc(prims, sizeof(SPRT));
    radar_sprite(s, -uv[2] / 2, y, uv, color);
    addPrim(prims->ot, s);
    radar_side_bars(prims, s, uv);
    y += uv[3];
    uv = radar_uv[8];
    s = radar_alloc(prims, sizeof(SPRT));
    radar_sprite(s, -radar_uv[8][2] / 2, y, uv, color);
    addPrim(prims->ot, s);
    radar_side_bars(prims, s, uv);
}

// The rising gauge of the alert display (k 0 to 3: its colour), one step each 25 frames.
void radar_gauge(menu_prims *prims, int k)
{
    SPRT *s, *s2;
    unsigned char *uv;
    unsigned long color;
    int n, i;

    uv = radar_uv[10];
    color = radar_colors[k];
    n = 5;
    if (radar_gauge_steps < 6) {
        n = radar_gauge_steps;
    }
    s = radar_alloc(prims, sizeof(SPRT));
    s->clut = radar_cluts[0];
    s->x0 = 4;
    s->y0 = n * 2 - 12;
    s->u0 = uv[0];
    s->v0 = uv[1] + radar_gauge_steps % 16;
    s->w = radar_gauge_frames;
    setlen(s, 4);
    s->h = 1;
    *(unsigned long *)&s->r0 = color;
    setcode(s, 0x66);
    addPrim(prims->ot, s);
    for (i = 1; i <= n; i++) {
        s2 = radar_alloc(prims, sizeof(SPRT));
        *s2 = *s;
        s2->y0 = s->y0 - i * 2;
        s2->w = 24;
        s2->v0 = uv[1] + (radar_gauge_steps - i + 16) % 16;
        addPrim(prims->ot, s2);
    }
    if (++radar_gauge_frames >= 25) {
        radar_gauge_frames = 0;
        radar_gauge_steps++;
    }
}

// The gauge of alert phase 1: wider (two pieces of 28), one step each 57 frames.
void radar_gauge_wide(menu_prims *prims, int k)
{
    SPRT *s, *piece, *s2, *s3;
    unsigned char *uv;
    unsigned long color;
    int n, i;

    uv = radar_uv[10];
    color = radar_colors[k];
    n = 7;
    if (radar_gauge_steps < 8) {
        n = radar_gauge_steps;
    }
    s = radar_alloc(prims, sizeof(SPRT));
    s->clut = radar_cluts[0];
    s->x0 = -28;
    s->y0 = n * 2 + 4;
    s->u0 = uv[0];
    s->v0 = uv[1] + radar_gauge_steps % 16;
    setlen(s, 4);
    s->h = 1;
    *(unsigned long *)&s->r0 = color;
    setcode(s, 0x66);
    addPrim(prims->ot, s);
    if (radar_gauge_frames >= 29) {
        s->w = 28;
        piece = radar_alloc(prims, sizeof(SPRT));
        *piece = *s;
        piece->v0 = uv[1] + (radar_gauge_steps + 3) % 16;
        piece->w = radar_gauge_frames - 28;
        piece->x0 += 28;
        addPrim(prims->ot, piece);
    } else {
        s->w = radar_gauge_frames;
    }
    for (i = 1; i <= n; i++) {
        s2 = radar_alloc(prims, sizeof(SPRT));
        *s2 = *s;
        s2->y0 = s->y0 - i * 2;
        s2->w = 28;
        s2->v0 = uv[1] + (radar_gauge_steps - i + 16) % 16;
        addPrim(prims->ot, s2);
        s3 = radar_alloc(prims, sizeof(SPRT));
        *s3 = *s2;
        s3->w = 28;
        s3->v0 = uv[1] + (radar_gauge_steps - i + 19) % 16;
        s3->x0 += 28;
        addPrim(prims->ot, s3);
    }
    if (++radar_gauge_frames >= 57) {
        radar_gauge_frames = 0;
        radar_gauge_steps++;
    }
}

// value (0 to 255, 255 as 256) as four digits, 0 to 9999: each digit's seven segments coloured in its own
// palette, then the digits' sprites, three tiles, and the gauge.
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
void radar_count(menu_prims *prims, int value, int k)
{
    TILE *t;
    SPRT *s;
    unsigned short *p;
    unsigned char *tile;
    int i, j, seg, x, y;

    if (value == 255) {
        value = 256;
    }
    value = value * 9999 / 256;
    for (i = 0; i < 4; i++) {
        p = &radar_palette[1 + i * 16];
        seg = digit_segments[value % 10];
        value /= 10;
        for (j = 0; j < 7; j++) {
            if (seg & 1) {
                *p = radar_lit[k];
            } else {
                *p = radar_unlit[k];
            }
            p++;
            seg >>= 1;
        }
    }
    LoadImage(&radar_palette_rect, (unsigned long *)radar_palette);
    tile = radar_tiles[0];
    for (i = 3; i > 0; i--) {
        t = radar_alloc(prims, sizeof(TILE));
        t->x0 = tile[0] - 34;
        t->y0 = tile[1] - 26;
        *(unsigned long *)&t->r0 = radar_colors[k];
        t->w = tile[2];
        t->h = tile[3];
        setlen(t, 3);
        setcode(t, 0x62);
        addPrim(prims->ot, t);
        tile += 4;
    }
    x = -25;
    y = 6;
    for (i = 0; i < 4; i++) {
        s = radar_alloc(prims, sizeof(SPRT));
        radar_sprite(s, x, y, radar_uv[9], 0x80808080);
        s->clut = radar_cluts[3 - i];
        addPrim(prims->ot, s);
        x += 12;
        if (i == 1) {
            x += 5;
        }
    }
    radar_gauge(prims, k);
}

// The alert display's label at x.
void radar_label(menu_prims *prims, int x, int k)
{
    SPRT *s;

    s = radar_alloc(prims, sizeof(SPRT));
    radar_sprite(s, x - 34, -12, radar_uv[k * 2], radar_colors[k]);
    addPrim(prims->ot, s);
}

// In an alert (phase 1 to 3; 0: none), the alert's display in place of the map, then a screen of noise lines
// and the background over it in the phase's colour.
void radar_draw_alert(menu_work *work, unsigned long *ot, int phase, int timer)
{
    DR_TPAGE *tp, *tp2;
    LINE_F2 *l;
    TILE *t;
    unsigned int r;
    int y, k;

    switch (phase) {
    case 1:
        LoadImage(&radar_palette_rect, (unsigned long *)radar_palette);
        radar_label(work->prims, 6, 3);
        radar_gauge_wide(work->prims, 3);
        radar_banner(work->prims, -25, 3);
        break;
    case 0:
        phase = 4;
        break;
    default:
        k = 3 - phase;
        radar_count(work->prims, timer, k);
        radar_label(work->prims, 9, k);
        radar_banner(work->prims, -25, k);
        break;
    }
    tp = radar_alloc(work->prims, sizeof(DR_TPAGE));
    tp->code[0] = 0xE100045F;
    setlen(tp, 1);
    addPrim(ot, tp);
    r = rand() << 16 | rand();
    for (y = 0; y < 52;) {
        l = radar_alloc(work->prims, sizeof(LINE_F2));
        l->y0 = y - 26;
        l->y1 = y - 26;
        l->x0 = r % 138 - 69;
        l->x1 = l->x0 + (r >> 8) % 69 + 8;
        y += 4 + ((r >> 24) & 7);
        *(unsigned long *)&l->r0 = radar_phase_colors[phase - 1];
        setlen(l, 3);
        setcode(l, 0x42);
        addPrim(ot, l);
        r = r << 25 | r >> 7;
    }
    t = radar_alloc(work->prims, sizeof(TILE));
    t->x0 = -34;
    t->w = 69;
    t->y0 = -26;
    t->h = 52;
    *(unsigned long *)&t->r0 = radar_phase_colors[phase - 1];
    setlen(t, 3);
    setcode(t, 0x62);
    addPrim(ot, t);
    tp2 = radar_alloc(work->prims, sizeof(DR_TPAGE));
    setlen(tp2, 1);
    tp2->code[0] = 0xE100041F;
    addPrim(ot, tp2);
}

// The radar's texture (resource 41) to VRAM at (992, 336).
void radar_load_image(void)
{
    RECT r;

    r.x = 992;
    r.y = 336;
    r.w = radar_image[2];
    r.h = radar_image[3];
    LoadImage(&r, (unsigned long *)(radar_image + 4));
}

void radar_get_image(void)
{
    radar_image = menu_res_image(41);
    radar_load_image();
}

// The radar's drawing environment for a buffer, 69 by 52 at its place, its origin at the centre.
void radar_set_env(menu_work *work, int buf)
{
    DRAWENV env;

    if (buf == 0) {
        chanl_default_env(&env, work->radar_x + 235, work->radar_y + 16, 69, 52);
        env.ofs[0] = work->radar_x + 269;
        env.ofs[1] = work->radar_y + 42;
    } else {
        chanl_default_env(&env, work->radar_x + 555, work->radar_y + 16, 69, 52);
        env.ofs[0] = work->radar_x + 589;
        env.ofs[1] = work->radar_y + 42;
    }
    work->radar_clip = env.clip;
    env.isbg = 0;
    SetDrawEnv(&work->radar_env[buf], &env);
}

// The radar each frame, unless it is turned off (gamed_flags bit 2, var_link[2] bit 0x800) outside an alert:
// its border, then radar_draw_instead if set; or, opening (radar_timer) or open, the map; or the alert's
// display.
void radar_draw(menu_work *work, unsigned long *ot)
{
    DR_AREA *area;
    POLY_G4 *p;
    DR_TPAGE *tp;
    RECT clip;
    int phase, t;

    phase = gamed_alert_phase;
    t = gamed_alert_timer;
    if (phase >= 4) {
        phase = 0;
    }
    if (phase == 0 && !radar_draw_instead) {
        if (gamed_flags & 2) {
            return;
        }
        if (var_link[2] & 0x800) {
            return;
        }
    }
    radar_draw_border(work, ot);
    addPrim(ot, &work->env_copy[gv_buffer]);
    if (radar_draw_instead) {
        radar_draw_instead(work, ot);
    } else {
        if (phase == 0 && (GM_GameStatus & 0x800001)) {
            phase = 1;
        }
        switch (phase) {
        case 0:
            t = work->radar_timer;
            if (t > 0) {
                t -= 24;
                if (t == 69) {
                    sound_play_with(0, 63, 14);
                }
                clip = work->radar_clip;
                if (t >= 0) {
                    radar_draw_alert(work, ot, 0, 0);
                    clip.w = t;
                    clip.x += 69 - t;
                    area = radar_alloc(work->prims, sizeof(DR_AREA));
                    SetDrawArea(area, &clip);
                    addPrim(ot, area);
                }
                p = radar_alloc(work->prims, sizeof(POLY_G4));
                p->x0 = 11 - t;
                p->y0 = -26;
                p->x1 = 35 - t;
                p->y1 = -26;
                p->x2 = 11 - t;
                p->y2 = clip.h - 26;
                p->x3 = 35 - t;
                p->y3 = clip.h - 26;
                setlen(p, 8);
                *(unsigned long *)&p->r1 = 0x48A000;
                *(unsigned long *)&p->r3 = 0x48A000;
                *(unsigned long *)&p->r0 = 0;
                *(unsigned long *)&p->r2 = 0;
                setcode(p, 0x3A);
                addPrim(ot, p);
                tp = radar_alloc(work->prims, sizeof(DR_TPAGE));
                tp->code[0] = 0xE100043F;
                setlen(tp, 1);
                addPrim(ot, tp);
                radar_draw_map(work, ot, 0);
                clip = work->radar_clip;
                if (t >= 0) {
                    clip.w = 69 - t;
                }
                area = radar_alloc(work->prims, sizeof(DR_AREA));
                SetDrawArea(area, &clip);
                addPrim(ot, area);
                work->radar_timer -= 2;
            } else {
                radar_draw_map(work, ot, 0);
                radar_gauge_steps = 0;
                radar_gauge_frames = 0;
            }
            break;
        case 1:
        case 2:
        case 3:
            work->radar_timer = 93;
            if (phase == 1 && work->radar_phase == 0) {
                sound_play_with(0, 63, 120);
            }
            radar_draw_alert(work, ot, phase, t);
            break;
        }
        work->radar_phase = phase;
    }
    addPrim(ot, &work->radar_env[gv_buffer]);
}

// The radar's menu routine: slides it up out of view (GM_GameStatus 0x200000, then 0x400000 hidden) or back
// down (0x100000), and draws it unless hidden (0x400000 or 0x800).
void radar_act(menu_work *work, unsigned long *ot)
{
    int y;

    if (!work->radar_on || work->open) {
        return;
    }
    if (GM_GameStatus & 0x200000) {
        y = work->radar_y - 16;
        if (y < -63) {
            GM_GameStatus = (GM_GameStatus | 0x400000) & ~0x200000;
            y = -64;
        }
    } else if (GM_GameStatus & 0x100000) {
        GM_GameStatus &= ~0x400000;
        y = work->radar_y + 16;
        if (y >= 0) {
            y = 0;
            GM_GameStatus &= ~0x100000;
        }
    } else {
        y = 0;
    }
    if (GM_GameStatus & 0x400800) {
        work->radar_y = -64;
    } else {
        work->radar_y = y;
        radar_set_env(work, gv_buffer);
        radar_draw(work, ot);
    }
}

// The menu's set-up of the radar: its routine (3), on, at its place.
void radar_init(menu_work *work)
{
    work->routines[3] = radar_act;
    work->radar_on = 1;
    work->radar_x = 0;
    work->radar_y = 0;
    work->active |= 8;
    radar_set_env(work, 0);
    radar_set_env(work, 1);
    work->env_copy[0] = work->env[0];
    work->env_copy[1] = work->env[1];
    radar_get_image();
    radar_draw_instead = 0;
    radar_set_scale(4096);
}

void radar_die(menu_work *work)
{
    work->active &= ~8;
}
