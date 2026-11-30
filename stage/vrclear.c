// A VR mission's clear screen: the screen slides off in lines over the picture, stripes of three textures fold in,
// then the results (the best three times with the last, or the bullets left) and the VR menu's items to choose from.
#include "sdk.h"
#include "actor.h"
#include "message.h"
#include "pad.h"
#include "dg.h"
#include "chanl.h"
#include "gcl.h"
#include "menuman.h"
#include "sound.h"
#include "strctrl.h"
#include "vr.h"
#include "vrmenu.h"

typedef struct {
    actor head;
    short count;                        // frames in the opening
    short cursor;                       // the item drawn as chosen
    short target;                       // the item the cursor goes to
    short state;                        // 2 opening, 4 the wipe alone, 0 choosing, 3 chosen, 5 running it
    int name;
    int voices[4];                      // 't': the voice for each rank, the last for none
    POLY_FT4 stripes[6][4][2];          // per row of three textures' two, column and buffer
    int frame;                          // frames since the wipe began
    DR_MOVE moves[224][2];              // the wipe's lines, per buffer
    DR_MOVE grab[2];                    // the screen copied aside for the wipe
    DR_AREA areas[2];
    DR_ENV envs[2];                     // channel 1's, kept while the wipe runs
    short repeat;                       // frames to the next step while a direction is held
    int held;                           // the first pad's buttons the frame before
    RECT box;                           // the cursor's box
    POLY_FT4 menu_frame[2][8];          // the menu window's border, per buffer
    TILE menu_back[2];                  // and its tile
    short four;                         // 'p''s count was 4 (then 3 values, and item 6 shown)
} vrclear_work;

// The places' names.
typedef struct {
    char *names[4];
} vrclear_names;

// The wipe's two kinds of line (even, odd): the x each goes to and the place each is copied from.
typedef struct {
    int x[2];
    RECT from[2];
} vrclear_lines;

extern int GM_CurrentMap;
extern int gv_buffer;
// In each stage's data:
extern vrmenu_item vrclear_items[10];   // the clear screen's items
extern int vrclear_left;                // the bullets left, as last drawn; -1 at first
extern vrclear_names vrclear_places;    // "1st", "2nd", "3rd", "record"
extern char vrclear_s_fmt[];            // "%s"
extern char vrclear_d_fmt[];            // "%d"
extern char vrclear_bullet_text[];      // "bullet   X"
extern char vrclear_file[];             // "vrclear.c"

// p's texture coordinates from tex.
#define VRCLEAR_UV(p, tex) \
    { \
        int u_; \
        int w_; \
        int v_; \
        int h_; \
\
        u_ = (tex)->u; \
        w_ = (tex)->w; \
        v_ = (tex)->v; \
        h_ = (tex)->h; \
        (p)->u0 = u_; \
        (p)->v0 = v_; \
        (p)->u1 = u_ + w_; \
        (p)->v1 = v_; \
        (p)->u2 = u_; \
        (p)->v2 = v_ + h_; \
        (p)->u3 = u_ + w_; \
        (p)->v3 = v_ + h_; \
        (p)->tpage = (tex)->tpage; \
        (p)->clut = (tex)->clut; \
    }

// The same with the left edge du in.
#define VRCLEAR_UV_FROM(p, tex, du) \
    { \
        int u_; \
        int w_; \
        int v_; \
        int h_; \
\
        u_ = (tex)->u; \
        w_ = (tex)->w; \
        v_ = (tex)->v; \
        h_ = (tex)->h; \
        (p)->u0 = u_ + (du); \
        (p)->u2 = u_ + (du); \
        (p)->v0 = v_; \
        (p)->u1 = u_ + w_; \
        (p)->v1 = v_; \
        (p)->v2 = v_ + h_; \
        (p)->u3 = u_ + w_; \
        (p)->v3 = v_ + h_; \
        (p)->tpage = (tex)->tpage; \
        (p)->clut = (tex)->clut; \
    }

// The items by what the mission kept: item 1's text by 's', 'r' or neither; when items 6 and 7 hold the same proc,
// item 6 hidden and, with 't', items 1, 3, 4, 5 and 8 set anew.
// Not built: kept as assembly until it matches (open-items.md).
void vrclear_set_items(void)
{
    int unused[4];                      // not used; the original's frame has room for it
    unsigned int bits;
    int i;

    bits = vr_bits;
    if (bits & 0x10) {
        vrclear_items[1].texture = 7916;
        vrclear_items[1].rect.x = 86;
        vrclear_items[1].rect.y = 43;
        vrclear_items[1].rect.w = 148;
        vrclear_items[1].rect.h = 8;
    } else if (bits & 8) {
        vrclear_items[1].texture = 6246;
        vrclear_items[1].rect.x = 90;
        vrclear_items[1].rect.y = 43;
        vrclear_items[1].rect.w = 140;
        vrclear_items[1].rect.h = 8;
    } else {
        vrclear_items[1].texture = 0xA90A;
        vrclear_items[1].rect.x = 106;
        vrclear_items[1].rect.y = 43;
        vrclear_items[1].rect.w = 108;
        vrclear_items[1].rect.h = 8;
    }
    if (vrclear_items[6].proc == vrclear_items[7].proc) {
        vrclear_items[6].rect.x = 0;
        vrclear_items[6].rect.y = 0;
        vrclear_items[6].rect.w = 0;
        vrclear_items[6].rect.h = 0;
        vrclear_items[6].texture = 0;
        if (vr_bits & 0x20) {
            vrclear_items[1].texture = 0x93D8;
            vrclear_items[1].rect.x = 95;
            vrclear_items[1].rect.y = 43;
            vrclear_items[1].rect.w = 132;
            vrclear_items[1].rect.h = 8;
            vrclear_items[3].texture = 0x93D8;
            vrclear_items[3].tex = text_get(0x93D8);
            VRCLEAR_UV_FROM(&vrclear_items[3].polys[0], vrclear_items[3].tex, 76);
            VRCLEAR_UV_FROM(&vrclear_items[3].polys[1], vrclear_items[3].tex, 76);
            vrclear_items[3].rect.x = 96;
            vrclear_items[3].rect.y = 64;
            vrclear_items[3].rect.w = 56;
            vrclear_items[3].rect.h = 8;
            vrclear_items[4].rect.x = 160;
            vrclear_items[4].rect.y = 64;
            vrclear_items[4].rect.w = 64;
            vrclear_items[4].rect.h = 8;
            vrclear_items[8].rect.x = 0;
            vrclear_items[8].rect.y = 0;
            vrclear_items[8].rect.w = 0;
            vrclear_items[8].rect.h = 0;
            vrclear_items[5].texture = 0xA242;
            vrclear_items[5].tex = text_get(0xA242);
            VRCLEAR_UV(&vrclear_items[5].polys[0], vrclear_items[5].tex);
            VRCLEAR_UV(&vrclear_items[5].polys[1], vrclear_items[5].tex);
            vrclear_items[5].rect.x = 61;
            vrclear_items[5].rect.y = 155;
            vrclear_items[5].rect.w = 200;
            vrclear_items[5].rect.h = 8;
            vrclear_items[5].box.x = 50;
            vrclear_items[5].box.y = 152;
            vrclear_items[5].box.w = 220;
            vrclear_items[5].box.h = 14;
            setSemiTrans(&vrclear_items[5].polys[0], 1);
            setSemiTrans(&vrclear_items[5].polys[1], 1);
        }
    }
    vrclear_items[1].tex = text_get(vrclear_items[1].texture);
    VRCLEAR_UV(&vrclear_items[1].polys[0], vrclear_items[1].tex);
    VRCLEAR_UV(&vrclear_items[1].polys[1], vrclear_items[1].tex);
    setSemiTrans(&vrclear_items[1].polys[0], 1);
    setSemiTrans(&vrclear_items[1].polys[1], 1);
    for (i = 0; i < 10; i++) {
        vrclear_items[i].state = 5;
    }
    vrclear_items[3].state = 0;
    vrclear_items[4].state = 0;
    vrclear_items[8].state = 0;
}

// On the message 0xEDAF: the items shown (state 1, but 3, 4 and 8); answers 1 then.
int vrclear_show_items(int code)
{
    int i;

    if (code != 0xEDAF) {
        return 0;
    }
    for (i = 0; i < 10; i++) {
        vrclear_items[i].state = 1;
    }
    vrclear_items[3].state = 0;
    vrclear_items[4].state = 0;
    vrclear_items[8].state = 0;
    return 1;
}

// The choice's sound (items 5, 6 and 7); items 0 to 4 and 8 go back to state 0. work is not used.
void vrclear_chosen(vrclear_work *work, int item)
{
    int i;

    if (item == 5) {
        sound_play_with(0, 63, 102);
    }
    if (item == 6) {
        sound_play_with(0, 63, 102);
    }
    if (item == 7) {
        sound_play_with(0, 63, 33);
    }
    for (i = 0; i < 5; i++) {
        vrclear_items[i].state = 0;
    }
    vrclear_items[8].state = 0;
}

// "MM:SS:HH" of a time in frames; the hundredths get 0 to 3 more, worked out from the last time kept (with last)
// or from this one.
// Not built: kept as assembly until it matches (open-items.md).
void vrclear_time_text(char *out, int time, int last)
{
    int shown;
    unsigned char d;
    unsigned char j;
    int n;
    int t;

    time = time < 0 ? 0 : time;
    shown = last ? vr_times[3] : time;
    d = shown % 30 * 100 / 30 % 10;
    out[8] = 0;
    out[7] = time % 30 * 100 / 30 % 10 + '0';
    out[6] = time % 30 / 3 + '0';
    out[5] = ':';
    time /= 30;
    out[4] = time % 10 + '0';
    time /= 10;
    out[3] = time % 6 + '0';
    time /= 6;
    out[2] = ':';
    out[1] = time % 10 + '0';
    time /= 10;
    out[0] = time % 10 + '0';
    t = shown % 30 / 3;
    n = (shown / 30 + d * 29) * t;
    n = (unsigned char)n >> 1;
    if (d == 6) {
        j = n & 3;
    } else {
        j = (unsigned char)n % 3;
    }
    out[7] += j;
}

// The results ('r' only): with 's' the bullets left counting down to the record (the time plus each bullet's
// worth), else the best three and the last, the new one blinking, written out a letter a frame.
// Not built: kept as assembly until it matches (open-items.md).
void vrclear_results(int frame)
{
    char text[16];
    vrclear_names names;
    unsigned int bits;
    unsigned int each;
    int bullets;
    int left;
    int n;
    int rank;
    int blink;
    int y;
    int i;

    names = vrclear_places;
    if (!(vr_bits & 8)) {
        return;
    }
    menu_text_color(208, 107, 57);
    bits = vr_bits;
    if (bits & 0x10) {
        bullets = var_link[17];
        each = bits >> 8;
        frame = frame - 30 < 0 ? 0 : frame - 30;
        left = bullets - frame / 2;
        if (left < 0) {
            left = 0;
        }
        if (left != vrclear_left && frame != 0) {
            sound_play_with(0, 63, 187);
        }
        vrclear_left = left;
        vrclear_time_text(text, vr_times[3] + each * left, 1);
        menu_text_at(159, 133, 16);
        menu_printf(vrclear_s_fmt, text);
        menu_text_at(99, 133, 16);
        menu_printf(vrclear_s_fmt, names.names[3]);
        menu_text_at(219, 97, 17);
        menu_printf(vrclear_d_fmt, left);
        menu_text_at(99, 97, 16);
        menu_printf(vrclear_bullet_text);
        if (bullets - (frame + 1) / 2 < -15) {
            vr_bits &= ~0x10;
        }
        return;
    }
    n = frame < 9 ? frame : 8;
    rank = (bits & 6) >> 1;
    if (rank >= 3) {
        rank = -1;
    }
    if (rank >= 0 && (frame + 15) % 30 == 0) {
        sound_play_with(0, 63, 192);
    }
    blink = frame / 15 & 1;
    y = 85;
    for (i = 0; i < 4; i++) {
        if (i != rank || blink) {
            vrclear_time_text(text, abs(vr_times[i]), 0);
            text[n] = 0;
            if (i == 3) {
                y += 12;
            }
            if (vr_times[i] > 0) {
                menu_text_color(208, 107, 57);
            } else {
                menu_text_color(104, 53, 28);
            }
            menu_text_at(159, y, 16);
            menu_printf(vrclear_s_fmt, text);
            menu_text_color(208, 107, 57);
            menu_text_at(99, y, 16);
            menu_printf(vrclear_s_fmt, names.names[i]);
        }
        y += 12;
    }
}

// The cursor by the directions (held: every other frame after 10), past items with no texture (0); button 0x20
// chooses.
int vrclear_input(vrclear_work *work)
{
    pad_state *pad;
    int held;
    short next;
    int d;
    int i;
    vrmenu_item *item;

    pad = &pads[2];
    held = pad->status;
    if (held == work->held) {
        if (work->repeat-- > 0) {
            return 0;
        }
        work->repeat = 1;
    } else {
        work->held = held;
        work->repeat = 10;
    }
    if (held & 0xF000) {
        d = (held & 0x8000) ? 1 : (held & 0x4000) ? 2 : -((held & 0x2000) != 0) & 3;
        next = vrclear_items[work->cursor].links[d];
        if (next != -1) {
            while (vrclear_items[next].texture <= 0) {
                next = vrclear_items[next].links[d];
                if (next == -1) {
                    return 0;
                }
            }
            work->target = next;
            work->state = 0;
            sound_play_with(0, 63, 31);
            return 0;
        }
    }
    held = pad->press;
    if (held & 0x20) {
        work->state = 3;
        item = vrclear_items;
        i = 9;
        do {
            i--;
            item->state = 3;
            item->time = 0;
            item++;
        } while (i != 0);
        vrclear_items[work->cursor].state = 0;
        vrclear_chosen(0, work->cursor);
    }
    return 0;
}

// 1 when the first pad's buttons changed to any of 0xF0F0.
// Not built: kept as assembly until it matches (open-items.md).
int vrclear_any_button(vrclear_work *work)
{
    int held;
    int r;

    held = pads[2].status;
    r = 0;
    if (held != work->held) {
        r = (held & 0xF0F0) != 0;
        work->held = held;
        work->repeat = 10;
    }
    return r;
}

// 0xEDAF on that message, else 0.
int vrclear_messages(vrclear_work *work)
{
    message *msg;
    int n;

    n = message_receive(work->name, &msg);
    while (n > 0) {
        n--;
        if (msg->data[0] == 0xEDAF) {
            return 0xEDAF;
        }
        msg++;
    }
    return 0;
}

// A stripe's grey for step n of the opening: 148 falling by 148 / 5 a step; black from 6.
void vrclear_shade(POLY_FT4 *p, int n)
{
    int c;

    if (n < 0 || n >= 6) {
        setRGB0(p, 0, 0, 0);
    } else {
        c = -108 - n * 148 / 5;
        setRGB0(p, c, c, c);
    }
}

// The wipe's width this frame: 64 pixels a frame, up to 320.
static __inline__ int vrclear_width(vrclear_work *work)
{
    int w;

    w = work->frame * 64;
    if (w > 320) {
        w = 320;
    }
    return w;
}

// The wipe: lines of the screen copied aside (at 640, 256) moved in from both sides, every other line from the other,
// 64 pixels a frame; when done, channel 1's draw areas kept and drawn again.
// Not built: kept as assembly until it matches (open-items.md).
void vrclear_wipe(vrclear_work *work)
{
    vrclear_lines lines;
    RECT *r;
    vrclear_lines *p;
    dg_chanl *c;
    int w;
    int i;

    if (work->frame * 64 > 320) {
        c = &chanl_channels[1];
        work->envs[gv_buffer] = c->dr[gv_buffer];
        addPrim(chanl_channels[1].ot[gv_buffer] + 196, &work->areas[gv_buffer]);
        addPrim(chanl_channels[1].ot[gv_buffer], &work->envs[gv_buffer]);
        return;
    }
    lines.from[0].x = 640;
    lines.from[0].y = 256;
    lines.from[0].w = vrclear_width(work);
    lines.from[0].h = 1;
    lines.from[1].x = 960 - vrclear_width(work);
    lines.from[1].y = 257;
    lines.from[1].w = vrclear_width(work);
    lines.from[1].h = 1;
    lines.x[0] = gv_buffer * 320;
    w = vrclear_width(work) - 320;
    lines.x[1] = lines.x[0] - w;
    i = 0;
    r = lines.from;
    p = &lines;
    for (; i < 224; i++) {
        SetDrawMove(&work->moves[i][gv_buffer], &r[i & 1], p->x[i & 1], i);
        addPrim(chanl_channels[1].ot[gv_buffer], &work->moves[i][gv_buffer]);
        (p->from + (i & 1))->y += 2;
    }
    addPrim(chanl_channels[1].ot[gv_buffer] + 196, &work->grab[gv_buffer]);
}

// Not built: kept as assembly until it matches (open-items.md).
void vrclear_act(vrclear_work *work)
{
    vrmenu_item *item;
    int busy;
    int i;
    int j;
    int min;
    int f;

    switch (work->state) {
    case 0:
        work->cursor = work->target;
        item = vrclear_items;
        for (i = 9; i != 0; i--) {
            vrmenu_item_draw(item);
            item++;
        }
        vrclear_results(work->frame++);
        vrclear_wipe(work);
        if (!(vr_bits & 0x10)) {
            vrclear_input(work);
            break;
        }
        if (!vrclear_any_button(work)) {
            return;
        }
        min = var_link[17] * 2 + 30;
        f = work->frame;
        if (f < min) {
            f = min;
        }
        work->frame = f;
        return;
    case 2:
        if (work->count - 4 >= 0) {
            vrmenu_item_draw(&vrclear_items[3]);
            vrmenu_item_draw(&vrclear_items[4]);
            vrmenu_item_draw(&vrclear_items[8]);
        }
        for (i = 0; i < 4; i++) {
            for (j = 0; j < 6; j++) {
                vrclear_shade(&work->stripes[j][i][gv_buffer], work->count + i - 3);
                addPrim(chanl_channels[2].ot[gv_buffer], &work->stripes[j][i][gv_buffer]);
            }
        }
        work->count++;
        if (vrclear_show_items(vrclear_messages(work))) {
            work->state = 0;
            work->count = 0;
            work->frame = 0;
            if (work->voices[0]) {
                strctrl_start();
            }
            work->held = pads[2].status;
        }
        return;
    case 4:
        vrclear_wipe(work);
        work->frame++;
        return;
    case 3:
    case 5:
        busy = 0;
        item = vrclear_items;
        for (i = 9; i != 0; i--) {
            vrmenu_item_draw(item);
            if (item != &vrclear_items[work->cursor]) {
                busy |= item->state != 5 && item->state != 0;
            }
            item++;
        }
        vrclear_results(work->frame++);
        vrclear_wipe(work);
        if (!busy && work->state == 3) {
            vrmenu_item_run(&vrclear_items[work->cursor]);
            work->state = 5;
        }
        break;
    default:
        return;
    }
    vrmenu_window_move(&work->box, &vrclear_items[work->target].box, work->menu_frame[gv_buffer],
                       &work->menu_back[gv_buffer]);
}

void vrclear_die(vrclear_work *work)
{
}

// A stripe at item 3's place moved by dx, of the texture code.
void vrclear_set_stripe(POLY_FT4 *p, int dx, int code)
{
    dg_texture *tex;
    int x;
    int y;

    setlen(p, 9);
    setcode(p, 0x2C);
    setRGB0(p, 128, 128, 128);
    tex = text_get(code);
    VRCLEAR_UV(p, tex);
    p->x0 = p->x2 = vrclear_items[3].rect.x + dx;
    p->y0 = p->y1 = vrclear_items[3].rect.y;
    x = vrclear_items[3].rect.x + dx + vrclear_items[3].rect.w - 1;
    y = vrclear_items[3].rect.y + vrclear_items[3].rect.h - 1;
    setSemiTrans(p, 1);
    p->x1 = p->x3 = x;
    p->y2 = p->y3 = y;
}

// 'p': a count (4 means 3, with item 6 shown) and the items' procs; 't': the four voices.
int vrclear_init(vrclear_work *work, int map)
{
    int values[10];
    RECT r;
    vrmenu_item *item;
    int *v;
    unsigned char *p;
    dg_texture *tex;
    int rank;
    int i;
    int j;
    int voice;
    int dx;

    GM_CurrentMap = map;
    if ((p = GCL_GetOption('p'))) {
        i = parse_int(p);
        if (i == 4) {
            work->four = 1;
            i = 3;
        } else {
            work->four = 0;
        }
        for (v = values; i != 0; i--) {
            *v++ = parse_int(parse_next());
        }
    }
    if (GCL_GetOption('t')) {
        for (i = 0; i < 4; i++) {
            work->voices[i] = parse_int(parse_next());
        }
        rank = (vr_bits & 6) >> 1;
        if (rank >= 3) {
            rank = -1;
        }
        if ((vr_bits & 8) && rank != -1) {
            voice = work->voices[rank];
        } else {
            voice = work->voices[3];
        }
        VoxStream(voice, 0x40000000);
    } else {
        for (i = 3; i >= 0; i--) {
            work->voices[i] = 0;
        }
    }
    for (i = 0, item = vrclear_items, v = values; i < 10; i++, item++) {
        if (vrmenu_item_set(item, *v, 1)) {
            v++;
        }
    }
    vrclear_set_items();
    if (work->four == 1) {
        vrclear_items[6].texture = 0x93D8;
        tex = text_get(0x93D8);
        vrclear_items[6].tex = tex;
        VRCLEAR_UV(&vrclear_items[6].polys[0], tex);
        VRCLEAR_UV(&vrclear_items[6].polys[1], tex);
        vrclear_items[6].rect.x = 95;
        vrclear_items[6].rect.y = 151;
        vrclear_items[6].rect.w = 132;
        vrclear_items[6].rect.h = 8;
        vrclear_items[6].box.x = 84;
        vrclear_items[6].box.y = 148;
        vrclear_items[6].box.w = 154;
        vrclear_items[6].box.h = 14;
        setSemiTrans(&vrclear_items[6].polys[0], 1);
        setSemiTrans(&vrclear_items[6].polys[1], 1);
    }
    for (j = 0; j < 2; j++) {
        for (i = 0; i < 4; i++) {
            dx = (i + 1) * 37;
            vrclear_set_stripe(&work->stripes[0][i][j], dx, 0xDD3D);
            vrclear_set_stripe(&work->stripes[1][i][j], -dx, 0xDD3D);
            vrclear_set_stripe(&work->stripes[2][i][j], dx, 25698);
            vrclear_set_stripe(&work->stripes[3][i][j], -dx, 25698);
            vrclear_set_stripe(&work->stripes[4][i][j], dx, 32311);
            vrclear_set_stripe(&work->stripes[5][i][j], -dx, 32311);
        }
    }
    r.x = 0;
    r.y = 0;
    r.w = 0;
    r.h = 0;
    SetDrawArea(&work->areas[0], &r);
    SetDrawArea(&work->areas[1], &r);
    r.x = 0;
    r.y = 0;
    r.w = 320;
    r.h = 224;
    SetDrawMove(&work->grab[0], &r, 640, 256);
    r.x = 320;
    SetDrawMove(&work->grab[1], &r, 640, 256);
    if (vrclear_items[6].proc == vrclear_items[7].proc && !(vr_bits & 0x20)) {
        work->target = 7;
    } else {
        work->target = 6;
    }
    if (vr_bits & 0x20) {
        work->target = 5;
    }
    work->cursor = 9;
    work->state = 2;
    work->count = 0;
    if ((((struct { unsigned int b; } *)&vr_bits)->b & 0x28) == 0x20) {
        work->state = 4;
    } else {
        sound_play_with(0, 63, 195);
    }
    vrmenu_window_init(work->menu_frame, work->menu_back, vrmenu_load_image());
    work->box.x = 160;
    work->box.y = 112;
    work->box.w = 0;
    work->box.h = 0;
    return 0;
}

void *vrclear_new(int name, int map)
{
    vrclear_work *work;

    work = actor_new(7, sizeof(vrclear_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)vrclear_act, (actor_routine)vrclear_die, vrclear_file);
        if (vrclear_init(work, map) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        work->name = name;
    }
    return work;
}
