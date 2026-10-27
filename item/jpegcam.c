// The camera (0x80065998-0x80067514): in the first-person view, the head's goggles model, a turn and zoom by the pad,
// and a photo: the screen's picture encoded in 16 by 16 blocks (colour to Y, Cb and Cr, an 8 by 8 DCT, quantized
// and packed), smaller each try until it fits, checked for a ghost, and saved to the memory card.

#include "sdk.h"
#include "actor.h"
#include "control.h"
#include "object.h"
#include "dg.h"
#include "bound.h"
#include "chanl.h"
#include "camera.h"
#include "display.h"
#include "geom.h"
#include "line.h"
#include "gvd.h"
#include "gamed.h"
#include "gcl.h"
#include "mem.h"
#include "menuman.h"
#include "pad.h"
#include "sound.h"
#include "util.h"
#include "card.h"
#include "datasave.h"
#include "itemutil.h"
#include "sight.h"

typedef struct {
    actor head;
    control *ctrl;
    gm_object *body;
    gm_object obj;                      // the goggles on the head while the view is first-person
    short saved[2];                     // the body's part 6 (itemutil_part6_set)
    pad_state *pad;
    SVECTOR start;                      // the player's rot when it was made
    SVECTOR rot;                        // the view's turn
    int state;                          // frames; while shooting, the shot's step
    int sound_count;
    map_record *map;
    int shooting;
    int f74;
    int f78;
    int size;                           // bytes packed
    int pos;                            // where the next byte goes in buf
    char *scratch;                      // working memory for the encoding
    unsigned char *buf;                 // the photo
    int total;                          // the photo's size, last try
    actor *sight;                       // sight.c's view
    int goggles;                        // 1 once the goggles are on
    int frames;                         // to 16
} jpegcam_work;

void jpegcam_make_title(char *title, card_port *dir, int hours, int minutes);
void jpegcam_entry_text(char *buf, ds_entry *e);
void jpegcam_make_body(char *buf);

ds_kind jpegcam_kind = {'C', 4, 0, 2, "SAVE PHOTO", jpegcam_make_title, jpegcam_entry_text, jpegcam_make_body};
signed char jpegcam_zigzag[64] = {
    0, 1, 8, 16, 9, 2, 3, 10, 17, 24, 32, 25, 18, 11, 4, 5, 12, 19, 26, 33, 40, 48, 41, 34, 27, 20, 13, 6, 7, 14, 21,
    28, 35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23, 30, 37, 44, 51, 58, 59, 52, 45, 38, 31, 39, 46, 53, 60, 61,
    54, 47, 55, 62, 63,
};
signed char jpegcam_quant[64] = {
    2, 16, 19, 22, 26, 27, 29, 34, 16, 16, 22, 24, 27, 29, 34, 37, 19, 22, 26, 27, 29, 34, 34, 38, 22, 22, 26, 27,
    29, 34, 37, 40, 22, 26, 27, 29, 32, 35, 40, 48, 26, 27, 29, 32, 35, 40, 48, 58, 26, 27, 29, 34, 38, 46, 56, 69,
    27, 29, 35, 38, 46, 56, 69, 83,
};
// The DCT's basis, cos * 64 by row.
signed char jpegcam_dct_table[8][8] = {
    {45, 45, 45, 45, 45, 45, 45, 45}, {63, 53, 35, 12, -12, -35, -53, -63},
    {59, 24, -24, -59, -59, -24, 24, 59}, {53, -12, -63, -35, 35, 63, 12, -53},
    {45, -45, -45, 45, 45, -45, -45, 45}, {35, -63, 12, 53, -53, -12, 63, -35},
    {24, -59, 59, -24, -24, 59, -59, 24}, {12, -35, 53, -63, 63, -53, 35, -12},
};
SVECTOR jpegcam_line[2] = {{0, 0, 0, 0}, {0, 0, 3200, 0}};

extern int GM_GameStatus;               // gamed.c's
extern int GM_Photocode;                // the ghost photo's code here, or 0
extern int gamed_over_state;                  // the game ending (gamed.c's)
extern SVECTOR photo_ghost_pos;              // the point a ghost photo must show
extern gm_object *player_object;
extern short snake_pitch_max;                // the player's look limits (snake.c's)
extern short snake_pitch_min;
extern unsigned char *jpegcam_data;     // the photo to save, and its size and header (by the save screen)
extern int jpegcam_size;
extern int jpegcam_header;
extern signed char jpegcam_dct_t[8][8]; // jpegcam_dct_table turned over

void snake_invert_pad(unsigned short *p);

// The save file's title: "MGS PHOTO" and the first number from 1 to 16 no photo on the card has, in full-width
// characters; the number is kept in the kind.
void jpegcam_make_title(char *title, card_port *dir, int hours, int minutes)
{
    char num[5];
    int used;
    int i;
    int bit;

    used = 0;
    ds_name[12] = 'C';
    for (i = 0; i < dir->n_files; i++) {
        if (!strncmp(dir->files[i].name, ds_name, 13)) {
            used |= 1 << (dir->files[i].name[18] - 64);
        }
    }
    for (i = 1; i < 17; i++) {
        bit = 1 << i;
        if (!(used & bit)) {
            break;
        }
    }
    num[2] = num[0] = 0x82;
    num[4] = 0;
    jpegcam_kind.number = i;
    num[1] = i / 10 + 0x4F;
    num[3] = i % 10 + 0x4F;
    sprintf(title, "%s%s%s%s", "\x82l\x82" "f\x82r", "\x81@", "\x82o\x82g\x82n\x82s\x82n", num);
}

void jpegcam_entry_text(char *buf, ds_entry *e)
{
    sprintf(buf, "PHOTO %02d\n", e->name[6] - 64);
}

// The header word (the ghost's code in its low byte) and the photo.
void jpegcam_make_body(char *buf)
{
    jpegcam_header = (jpegcam_header & 0xFF) | 0x80808000;
    printf("save header = %x\n", jpegcam_header);
    mem_copy((char *)&jpegcam_header, buf, 4);
    mem_copy((char *)jpegcam_data, buf + 4, jpegcam_size);
}

void jpegcam_init_dct(jpegcam_work *work)
{
    int i;
    int j;

    for (i = 0; i < 8; i++) {
        for (j = 0; j < 8; j++) {
            jpegcam_dct_t[j][i] = jpegcam_dct_table[i][j];
        }
    }
}

// 256 15-bit pixels to bytes, the high five bits first: 4 bytes a pixel.
void jpegcam_unpack(unsigned short *src, unsigned char *dst)
{
    int i;

    for (i = 0; i < 256; i++) {
        dst[2] = (src[i] << 3) & 0xF8;
        dst[1] = (src[i] >> 2) & 0xF8;
        dst[0] = (src[i] >> 7) & 0xF8;
        dst += 4;
    }
}

// 256 pixels to Y (less 128), Cb and Cr, the first byte weighed as red; jpegcam_unpack puts blue there
// (docs/open-items.md).
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
void jpegcam_ycbcr(unsigned char *rgb, signed char *y, signed char *cb, signed char *cr)
{
    int i;
    int r;
    int g;
    int b;

    for (i = 0; i < 256; i++) {
        r = rgb[0];
        g = rgb[1];
        b = rgb[2];
        *y++ = (r * 299 + g * 587 + b * 114) / 1000 - 128;
        *cb++ = (r * -1687 - g * 3313 + b * 5000) / 10000;
        *cr++ = (r * 5000 - g * 4187 - b * 813) / 10000;
        rgb += 4;
    }
}

// A 16 by 16 block's four 8 by 8 quarters.
void jpegcam_split(signed char *src, signed char *a, signed char *b, signed char *c, signed char *d)
{
    signed char *p;
    int i;
    int j;

    for (i = 0, p = d; i < 8; i++) {
        for (j = 0; j < 8; j++) {
            a[j] = src[j];
            b[j] = src[j + 8];
            c[j] = src[j + 128];
            p[j] = src[j + 136];
        }
        p += 8;
        c += 8;
        b += 8;
        src += 16;
        a += 8;
    }
}

// Cb and Cr at half size, each from four. Output row i is made from rows i and i + 1, not 2i and 2i + 1
// (docs/open-items.md).
void jpegcam_subsample(signed char *cb, signed char *cr, signed char *cb8, signed char *cr8)
{
    signed char *p;
    signed char *q;
    signed char *r;
    signed char *s;
    int i;
    int j;
    int sum1;
    int sum2;

    for (i = 0; i < 8; i++) {
        p = cb + i * 16;
        q = p + 16;
        r = cr + i * 16;
        s = r + 16;
        for (j = 0; j < 8; j++) {
            sum1 = p[0] + p[1] + q[0] + q[1];
            sum2 = r[0] + r[1] + s[0] + s[1];
            *cb8 = sum1 / 4;
            *cr8 = sum2 / 4;
            p += 2;
            q += 2;
            r += 2;
            s += 2;
            cb8++;
            cr8++;
        }
    }
}

// An 8 by 8 block's DCT, through the scratch memory.
void jpegcam_dct(jpegcam_work *work, signed char *block, int *out)
{
    signed char (*b)[8];
    int (*tmp)[8];
    int *t;
    int i;
    int j;
    int k;
    int sum;

    b = (signed char (*)[8])block;
    tmp = (int (*)[8])work->scratch;
    tmp += 32;
    t = tmp[0];
    for (i = 0; i < 8; i++) {
        for (j = 0; j < 8; j++) {
            *t = 0;
            for (k = 0; k < 8; k++) {
                *t += b[i][k] * jpegcam_dct_t[k][j];
            }
            t++;
        }
    }
    for (i = 0; i < 8; i++) {
        for (j = 0; j < 8; j++) {
            sum = 0;
            for (k = 0; k < 8; k++) {
                sum += jpegcam_dct_table[i][k] * tmp[k][j];
            }
            *out++ = sum >> 14;
        }
    }
}

// In zigzag order, each divided by its quantizer (all but the first, times q and over 16).
void jpegcam_quantize(int *in, int *out, int q)
{
    int i;
    int k;
    signed char *zz;

    *out++ = in[0] / jpegcam_quant[0];
    zz = jpegcam_zigzag + 1;
    for (i = 1; i < 64; i++, zz++) {
        k = *zz;
        *out++ = (in[k] << 4) / (jpegcam_quant[k] * q);
    }
}

// A byte into buf.
static __inline__ void jpegcam_put(jpegcam_work *work, int byte)
{
    work->buf[work->pos++] = byte;
}

// A block's values packed into buf: the first with q in two bytes; then each value after a run of zeros, in one
// byte for a run below 7 and a value from -8 to 6, else in two (0x8000, the run, the value + 256); 15 ends it.
// The last two values (62 and 63) are never packed (docs/open-items.md). Returns the values packed and the end.
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
int jpegcam_pack(jpegcam_work *work, int *coef, int q)
{
    unsigned int code;
    int i;
    int n;
    int run;
    int v;
    int w;
    int end;

    end = 62;
    code = (coef[0] & 0x3FF) | (q << 10);
    n = 1;
    jpegcam_put(work, code >> 8);
    jpegcam_put(work, code);
    work->size += 2;
    for (i = 1; i < end; i++, n++) {
        run = 0;
        while (coef[i] == 0 && i < end) {
            run++;
            i++;
        }
        if (i == end) {
            break;
        }
        v = coef[i];
        if (run < 7 && (unsigned short)(v + 8) < 15) {
            jpegcam_put(work, v + run * 16 + 8);
            work->size += 1;
        } else {
            w = v + 256;
            if ((short)w < 0) {
                w = 0;
            }
            code = (run << 9) | 0x8000 | (w & 0x1FF);
            jpegcam_put(work, code >> 8);
            jpegcam_put(work, code);
            work->size += 2;
        }
    }
    jpegcam_put(work, 15);
    work->size += 1;
    return n + 1;
}

// A 16 by 16 block of pixels: Y's four quarters, then Cb and Cr at half size, each turned, quantized and packed.
int jpegcam_encode_mb(jpegcam_work *work, unsigned char *rgb, int q)
{
    signed char *blocks[6];
    signed char *buf;
    int *dct;
    int *qt;
    int sum;
    signed char *cb;
    signed char *cr;
    signed char *y0;
    signed char *y1;
    signed char *y2;
    signed char *y3;
    signed char *cb8;
    signed char *cr8;
    int i;

    sum = 0;
    buf = (signed char *)work->scratch;
    cb = buf + 256;
    cr = buf + 512;
    y0 = buf + 768;
    y1 = buf + 832;
    y2 = buf + 896;
    y3 = buf + 960;
    cb8 = buf + 1024;
    cr8 = buf + 1088;
    dct = (int *)(buf + 1152);
    qt = (int *)(buf + 1408);
    work->scratch = (char *)(buf + 1664);
    blocks[0] = cb8;
    blocks[1] = cr8;
    blocks[2] = y0;
    blocks[3] = y1;
    blocks[4] = y2;
    blocks[5] = y3;
    jpegcam_ycbcr(rgb, buf, cb, cr);
    jpegcam_split(buf, y0, y1, y2, y3);
    jpegcam_subsample(cb, cr, cb8, cr8);
    for (i = 0; i < 6; i++) {
        jpegcam_dct(work, blocks[i], dct);
        jpegcam_quantize(dct, qt, q * 2);
        sum += jpegcam_pack(work, qt, q);
    }
    return sum;
}

// The area of the frame buffer in 16 by 16 blocks (StoreImage); the size, in 64s, in buf's first two bytes as
// halves. Returns the size rounded up, doubled.
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
int jpegcam_encode_area(jpegcam_work *work, RECT *area, int q)
{
    RECT r;
    short rows;
    char *buf;
    char *pix;
    int cols;
    int x;
    int y;
    int total;
    int n;

    total = 0;
    buf = work->scratch;
    pix = buf + 1024;
    work->scratch = buf + 1536;
    r.x = 0;
    r.y = 0;
    r.w = 16;
    r.h = 16;
    cols = area->w / 16;
    rows = area->h / 16;
    for (x = 0; x < cols; x++) {
        r.x = area->x + x * 16;
        for (y = 0; y < rows; y++) {
            work->scratch = buf + 1536;
            r.y = area->y + y * 16;
            StoreImage(&r, (unsigned long *)pix);
            jpegcam_unpack((unsigned short *)pix, (unsigned char *)buf);
            total += jpegcam_encode_mb(work, (unsigned char *)buf, q);
        }
    }
    n = total / 64 + 1;
    total = n * 64;
    work->buf[0] = (total / 2) >> 8;
    work->buf[1] = total / 2;
    work->buf[work->pos] = 15;
    return n * 128;
}

// The picture from (16, 16), 288 by 176, at quality 5, then coarser (two steps over 20000 bytes) until it is under
// 16125 bytes. Buffers at 0x801A1000 (the photo) and 0x801B1000.
void jpegcam_encode(jpegcam_work *work)
{
    RECT r;
    int q_scale;
    int try;

    q_scale = 5;
    try = 1;
    r.y = r.x = 16;
    r.w = 288;
    r.h = 176;
    work->total = 20000;
    do {
        work->size = 0;
        work->pos = 2;
        work->scratch = (char *)0x801B1000;
        work->buf = (unsigned char *)0x801A1000;
        work->total = jpegcam_encode_area(work, &r, q_scale);
        printf("%d try q_scale = %d size = %d\n", try, q_scale, work->total);
        try++;
        q_scale++;
        if (work->total > 20000) {
            q_scale++;
        }
    } while ((unsigned int)work->total >= 16125);
}

// As scope_range, from the player's view only (3200 while GM_GameStatus is negative).
int jpegcam_range(jpegcam_work *work)
{
    MATRIX m;
    SVECTOR line[2];
    int hit;
    int len;

    if (GM_GameStatus < 0) {
        return 3200;
    }
    m = player_object->objs->world;
    m.t[0] = camera_subject.v.eye.vx;
    m.t[1] = camera_subject.v.eye.vy;
    m.t[2] = camera_subject.v.eye.vz;
    geom_set_matrix(&m);
    hit = 0;
    geom_transform(jpegcam_line, line, 2);
    if (line_test(work->map->hzd, &line[0], &line[1], 15, 129)) {
        line_hit_point(&line[1]);
        hit = 1;
    }
    len = 3200;
    if (hit) {
        vec_sub(&line[1], &line[0], &line[0]);
        len = vec_length(&line[0]);
    }
    return len;
}

// The pad: the turn and the zoom as the binoculars', and 0x80 pressed takes a photo.
void jpegcam_input(jpegcam_work *work)
{
    SVECTOR base;
    unsigned short held;
    unsigned short pressed;
    int zoom;
    int max;
    int r;
    int speed;
    int x;
    int y;
    int lo;
    int hi;

    held = work->pad->status;
    pressed = work->pad->press;
    snake_invert_pad(&held);
    snake_invert_pad(&pressed);
    if (actor_pause_mask) {
        pressed = held = 0;
    }
    if (!(player_object->objs->flags & 0x80)) {
        pressed = held = 0;
    }
    if (camera_cam.mode != 1 || (camera_cam.flags & 0x100)) {
        pressed = held = 0;
    }
    if (sight_view != 0xEEE9) {
        pressed = held = 0;
    }
    if (gamed_flags & 0x20000000) {
        pressed = held = 0;
    }
    zoom = camera_cam.screen_dist;
    if (gamed_player_control) {
        x = work->rot.vx;
        if (x < snake_pitch_min) {
            x = snake_pitch_min;
        } else if (x > snake_pitch_max) {
            x = snake_pitch_max;
        }
        work->rot.vx = x;
    }
    if (held & 0xF000) {
        x = work->rot.vx;
        y = work->rot.vy;
        base = work->start;
        if (gamed_player_control) {
            base.vx = gamed_player_control->turn.vx;
        }
        speed = zoom < 1024 ? 16 : zoom < 2048 ? 4 : 1;
        lo = base.vx - 512;
        hi = base.vx + 512;
        if (gamed_player_control) {
            if (lo < snake_pitch_min) {
                lo = snake_pitch_min;
            }
            if (hi > snake_pitch_max) {
                hi = snake_pitch_max;
            }
        }
        if (held & 0x5000) {
            if (held & 0x1000) {
                x -= speed;
            } else {
                x += speed;
            }
        }
        if (x < lo) {
            x = lo;
        }
        if (x > hi) {
            x = hi;
        }
        if (held & 0xA000) {
            if (held & 0x2000) {
                y -= speed;
            } else {
                y += speed;
            }
            y &= 0xFFF;
        }
        work->rot.vx = x;
        work->rot.vy = y;
    }
    max = 3200;
    if (held & 0xF060) {
        r = jpegcam_range(work);
        if (r < 3200) {
            max = r;
        }
        if (r < 320) {
            max = 320;
        }
        if (max < zoom) {
            zoom = max;
        }
    }
    if (held & 0x60) {
        if (((held & 0x20) && zoom != max) || ((held & 0x40) && zoom != 320)) {
            if ((held & 0x20) && zoom != max) {
                zoom += zoom / 32;
                if (zoom >= max) {
                    zoom = max;
                }
            } else if ((held & 0x40) && zoom != 320) {
                zoom -= zoom / 32;
                if (zoom < 321) {
                    zoom = 320;
                }
            }
            if (!actor_pause_mask) {
                if (!(work->sound_count & 3)) {
                    sound_play_with(0, 63, 36);
                }
                work->sound_count++;
            }
        }
    }
    if (pressed & 0x80) {
        if (!(GM_GameStatus & 0x20)) {
            work->shooting = 1;
            jpegcam_init_dct(work);
            work->state = 0;
            work->sound_count = 0;
            GM_GameStatus |= 0x400;
            if (!(actor_pause_mask & 1)) {
                actor_pause_mask |= 4;
            }
            if (work->sight) {
                GV_DestroyActor(work->sight);
            }
        } else {
            sound_play_with(0, 63, 35);
        }
    }
    camera_cam.screen_dist = zoom;
}

// Whether the photo shows the ghost: with GM_Photocode set, photo_ghost_pos on the screen.
int jpegcam_ghost_check(jpegcam_work *work)
{
    int r;

    printf("Sinrei Syasin Check Start\n");
    if (GM_Photocode) {
        printf("Here is Sinrei Spot!\n");
        printf("GM_Photocode = %d\n", GM_Photocode);
        r = geom_is_visible(&photo_ghost_pos);
        printf("Point Check\n");
        printf("Result = %d\n", r);
    } else {
        printf("Not Sinrei Spot!\n");
        r = 0;
    }
    return r;
}

// A photo, step by step: 3 the shutter's sound, 4 the game held and memory joined, 5 to 8 the picture shrinking,
// 9 encoded, checked and the save screen opened, 10 the save screen run, 11 all given back.
void jpegcam_shoot(jpegcam_work *work)
{
    int s;

    s = work->state;
    if (s < 3) {
        return;
    }
    if (s == 3) {
        sound_play_with(0, 63, 17);
    } else if (s == 4) {
        actor_pause_mask = (actor_pause_mask & ~4) | 1;
        chanl_stop_render();
        gv_join_memory();
        display_hold = 1;
    } else if (s < 9) {
        display_resize(256, (s - 4) * 56);
        display_hold = 1;
    } else if (s == 9) {
        jpegcam_encode(work);
        if (jpegcam_ghost_check(work) == 1) {
            jpegcam_header = GM_Photocode;
        } else {
            jpegcam_header = 0;
        }
        ds_open_kind(&jpegcam_kind);
        display_hold = 1;
        jpegcam_data = work->buf;
        jpegcam_size = work->total;
    } else if (s == 10) {
        if (!ds_run(work->pad)) {
            work->state--;
        }
    } else if (s == 11) {
        work->shooting = 0;
        ds_close();
        GM_GameStatus &= ~0x400;
        gv_split_memory();
        actor_pause_mask &= ~1;
        chanl_resume_render();
        work->state = 0;
        work->sight = sight_new(0xB3CD, 0xEEE9, &D_800B7534.item, 12, 0);
    }
}

void jpegcam_act(jpegcam_work *work)
{
    gm_object *body;

    if (gamed_flags & 0x8000000) {
        work->pad = &pads[3];
    } else {
        work->pad = &pads[2];
    }
    if (work->frames < 16) {
        work->frames++;
    }
    if (!work->goggles) {
        body = work->body;
        if (body->objs->flags & 0x80) {
            object_init(&work->obj, name_code("goggles"), 109, 0);
            if (work->obj.objs) {
                GM_ConfigObjectRoot(&work->obj, body, 6);
                GM_ConfigObjectLight(&work->obj, body->light);
                itemutil_part6_set(body, &work->saved[0], &work->saved[1]);
                work->goggles = 1;
            }
        }
    }
    if (work->goggles) {
        GM_CurrentMap = work->ctrl->map->bits;
        work->obj.objs->groups = dg_shown_groups;
        if (gamed_flags & 0x4000000) {
            if (!(work->body->objs->flags & 0x80)) {
                work->obj.objs->flags &= ~0x80;
            }
            camera_cam.screen_dist = 320;
            return;
        }
        work->obj.objs->flags |= 0x80;
    }
    if (gamed_stage_request) {
        if (work->shooting == 1 && work->state < 4) {
            actor_pause_mask &= ~4;
        }
        GV_DestroyActor(&work->head);
        return;
    }
    if (gamed_over_state) {
        return;
    }
    switch (work->shooting) {
    case 0:
        if (actor_pause_mask) {
            return;
        }
        jpegcam_input(work);
        if (sight_view != 0xEEE9) {
            sight_new(0xEEE9, 0xEEE9, &D_800B7534.item, 12, 0);
            work->sight = sight_new(0xB3CD, 0xEEE9, &D_800B7534.item, 12, 0);
            sound_play_with(0, 63, 21);
        }
        if (!(gamed_flags & 0x4000000)) {
            menu_text_at(200, 25, 0);
            menu_text_color(192, 144, 128);
            menu_printf("zoom  : %4d\n", camera_cam.screen_dist);
            menu_printf("angle : %4d, %4d\n", -work->rot.vx, work->rot.vy);
        }
        break;
    case 1:
        if (work->state < 5 && (actor_pause_mask & 1)) {
            work->state = 0;
            return;
        }
        jpegcam_shoot(work);
        break;
    }
    work->state++;
    gamed_player_control->rot = work->rot;
    gamed_player_control->turn = work->rot;
}

void jpegcam_die(jpegcam_work *work)
{
    camera_cam.screen_dist = 320;
    camera_subject.rot2 = work->start;
    GM_GameStatus &= ~0x800;
    GM_GameStatus &= ~0x400;
    if (work->goggles) {
        itemutil_part6_restore(work->body, &work->saved[0], &work->saved[1]);
        GM_FreeObject(&work->obj);
    }
}

int jpegcam_init(jpegcam_work *work, control *ctrl, gm_object *body)
{
    work->body = body;
    work->pad = &pads[2];
    work->start = ctrl->rot;
    work->rot = work->start;
    work->state = 0;
    work->sound_count = 0;
    work->map = ctrl->map;
    work->shooting = 0;
    work->frames = 0;
    GM_GameStatus |= 0x800;
    return 0;
}

// Level 1. Item 12 of the items' table.
void *jpegcam_new(control *ctrl, gm_object *body)
{
    jpegcam_work *work;

    work = actor_new(1, sizeof(jpegcam_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)jpegcam_act, (actor_routine)jpegcam_die, "jpegcam.c");
        if (jpegcam_init(work, ctrl, body) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        work->ctrl = ctrl;
    }
    return work;
}
