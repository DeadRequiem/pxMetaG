// Sky: a panorama picture (the 'm' option's 'i' file) drawn as a screen of quads at the back, the part shown found
// from the camera's direction; with 's' it scrolls sideways by itself.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "prim.h"
#include "chanl.h"
#include "gcl.h"
#include "cache.h"
#include "error.h"
#include "util.h"

// A place in the picture: 4 bytes, by tile number.
typedef struct {
    unsigned char tex;                  // in the textures list
    unsigned char u, v;                 // from the texture's place
    unsigned char pad;
} sphere_tile;

// The picture file ('i').
typedef struct {
    short w, h;                         // in pixels; multiples of the tile size
    short tile_w, tile_h;
    unsigned short *textures;           // count (at most 16), then texture codes
    sphere_tile *tiles;
    unsigned char *map;                 // tile number per tile place, rows of w / tile_w
} sphere_image;

typedef struct {
    actor head;
    dg_prim *prim;
    sphere_image *image;
    dg_texture *tex[16];
    short speed;                        // 's': > 0 frames a pixel, < 0 pixels a frame
} sphere_work;

extern int GM_CurrentMap;
extern int gv_buffer;
// In each stage's data:
extern short sphere_w;                  // the picture's width
extern short sphere_h;                  // and height
extern short sphere_cells_x;            // quads across the screen: 320 / tile_w + 1
extern short sphere_cells_y;            // and down: 224 / tile_h + 1
extern short sphere_cols;               // tiles across the picture
extern short sphere_rows;               // and down it
extern short sphere_tile_w;             // a tile's width
extern short sphere_tile_h;             // and height
extern short sphere_y;                  // 'y': the picture moved down the screen by this
extern unsigned short sphere_count;     // frames, for the scroll
extern char sphere_file[];              // "sphere.c"

// The picture's place at the screen's centre for the camera's direction: x from its turn (the picture's width a
// full turn, leftward), y 285 times its pitch's tangent, less sphere_y.
void sphere_view(MATRIX *eye, SVECTOR *out)
{
    SVECTOR dir;
    int y;
    int c;
    int x;

    y = eye->m[1][2];
    c = 0x1000000 - y * y;
    if (c <= 0) {
        c = 1;
    }
    out->vy = -y * 285 / SquareRoot0(c);
    dir.vx = eye->m[0][2];
    dir.vz = eye->m[2][2];
    x = vec_dir(&dir) * sphere_w / 4096 + 1;
    out->vx = sphere_w - x;
    out->vy -= sphere_y;
}

// The picture's place at the screen's centre (sphere_view), scrolled, then quads laid over the screen from there; the
// picture wraps across, its last row repeats below it, and above its top the quads start lower down.
void sphere_act(sphere_work *work)
{
    SVECTOR pos;
    dg_texture **texs;
    sphere_tile *tiles;
    sphere_tile *t;
    unsigned char *map;
    POLY_FT4 *pack;
    dg_texture *tex;
    int x;
    int y;
    int top;                            // screen rows above the picture's top
    int col;
    int row;
    int xmod;
    int ymod;
    int sx;
    int sy;
    int left;                           // each row starts at this screen x
    int first;                          // and this column
    int idx;
    int i;
    int j;
    int last_tile;
    int last_tex;
    unsigned short tpage;
    unsigned short clut;
    unsigned char tu;
    unsigned char tv;
    unsigned short u0;
    unsigned short u1;
    unsigned short v0;
    unsigned short v1;

    sphere_view(&chanl_channels[1].eye, &pos);
    if (work->speed > 0) {
        pos.vx += (sphere_w - 1) & (sphere_count++ / work->speed);
    } else if (work->speed < 0) {
        pos.vx += (sphere_w - 1) & (-work->speed * sphere_count++);
    }
    if (pos.vx >= sphere_w) {
        pos.vx -= sphere_w;
    }
    x = pos.vx - 160;
    if (x < 0) {
        x += sphere_w;
    }
    y = pos.vy + (sphere_h >> 1) - 112;
    top = 0;
    if (y < 0) {
        top = -y;
        y = 0;
    }
    col = x / sphere_tile_w;
    xmod = x % sphere_tile_w;
    row = y / sphere_tile_h;
    ymod = y % sphere_tile_h;
    sx = -xmod - 160;
    sy = top - (ymod + 112);
    x = col;
    if (x >= sphere_cols) {
        x = 0;
    }
    y = row;
    if (y >= sphere_rows) {
        y = sphere_rows - 1;
    }
    last_tex = -1;
    last_tile = -1;
    pack = (POLY_FT4 *)work->prim->packs[gv_buffer];
    left = sx;
    first = x;
    texs = work->tex;
    tiles = work->image->tiles;
    map = work->image->map;
    for (j = 0; j < sphere_cells_y; j++) {
        sx = left;
        x = first;
        idx = y * sphere_cols + x;
        for (i = 0; i < sphere_cells_x; i++) {
            if (last_tile != map[idx]) {
                last_tile = map[idx];
                t = &tiles[last_tile];
                if (last_tex != t->tex) {
                    last_tex = t->tex;
                    tex = texs[last_tex];
                    tpage = tex->tpage;
                    clut = tex->clut;
                    tu = tex->u;
                    tv = tex->v;
                }
                u0 = tu + t->u;
                u1 = sphere_tile_w + u0;
                v0 = tv + t->v;
                v1 = sphere_tile_h + v0;
                if (u1 > 255) {
                    u1 = 255;
                }
                if (v1 > 255) {
                    v1 = 255;
                }
            }
            x++;
            pack->tpage = tpage;
            pack->clut = clut;
            pack->x0 = pack->x2 = sx;
            pack->y0 = pack->y1 = sy;
            pack->x1 = pack->x3 = sphere_tile_w + sx;
            pack->y2 = pack->y3 = sphere_tile_h + sy;
            pack->u0 = pack->u2 = u0;
            pack->u1 = pack->u3 = u1;
            pack->v0 = pack->v1 = v0;
            pack->v2 = pack->v3 = v1;
            *(unsigned short *)pack = 0xF618;   // its depth, read by order_render: near the back
            sx += sphere_tile_w;
            idx++;
            if (x >= sphere_cols) {
                idx -= sphere_cols;
                x = 0;
            }
            pack++;
        }
        y++;
        sy += sphere_tile_h;
        if (y >= sphere_rows) {
            y--;
        }
    }
}

void sphere_die(sphere_work *work)
{
    dg_prim *prim;

    prim = work->prim;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
}

// Options: 'c' the quads' colour, 'y' sphere_y, 'm' the picture, 's' the scroll.
int sphere_init(sphere_work *work, int map)
{
    SVECTOR colour;
    dg_prim *prim;
    POLY_FT4 *pack;
    dg_texture **tex;
    int n;
    int i;
    int j;

    GM_CurrentMap = map;
    parse_vector(GCL_GetOption('c'), (short *)&colour);
    sphere_y = parse_int(GCL_GetOption('y'));
    work->image = GV_GetCache(cache_id(parse_int(GCL_GetOption('m')), 'i'));
    if (!work->image) {
        return -1;
    }
    sphere_w = work->image->w;
    sphere_tile_w = work->image->tile_w;
    sphere_h = work->image->h;
    sphere_tile_h = work->image->tile_h;
    sphere_cols = sphere_w / sphere_tile_w;
    sphere_rows = sphere_h / sphere_tile_h;
    if (work->image->textures[0] > 16) {
        assertion_failed(sphere_file, 368);
    }
    if (sphere_w % sphere_tile_w) {
        assertion_failed(sphere_file, 369);
    }
    if (sphere_h % sphere_tile_h) {
        assertion_failed(sphere_file, 370);
    }
    tex = work->tex;
    for (i = 0; i < work->image->textures[0]; i++) {
        *tex++ = text_get(work->image->textures[i + 1]);
    }
    sphere_cells_x = 320 / sphere_tile_w + 1;
    sphere_cells_y = 224 / sphere_tile_h + 1;
    n = sphere_cells_y * sphere_cells_x;
    prim = prim_make(2066, n, 0, 0, 0);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    work->prim = prim;
    if (!prim) {
        return -1;
    }
    for (j = 0; j < 2; j++) {
        pack = (POLY_FT4 *)work->prim->packs[j];
        for (i = 0; i < n; i++) {
            setRGB0(pack, colour.vx, colour.vy, colour.vz);
            setPolyFT4(pack);
            pack++;
        }
    }
    if (GCL_GetOption('s')) {
        work->speed = parse_int(GCL_GetOption('s'));
    } else {
        work->speed = 0;
    }
    return 0;
}

void *sphere_new(int name, int map)
{
    sphere_work *work;

    work = actor_new(7, sizeof(sphere_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)sphere_act, (actor_routine)sphere_die, sphere_file);
        if (sphere_init(work, map) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        sphere_count = 0;
    }
    return work;
}
