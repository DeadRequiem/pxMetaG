// Controllers, read once a frame: buttons of both pads, stick/d-pad direction (0-4095, -1 none) turned by pad_angle,
// press/release edges, and quick re-presses within 6 frames.
#include "mem.h"
#include "pad.h"
#include "util.h"
#include "display.h"
#include "gvd.h"
#include "gcl.h"

int func_8008EDB8(int n);
int func_8008EC04(int port, unsigned char *info);

extern int GM_GameStatus;

// d-pad bits (>> 12) -> direction
short pad_dir_table[16] = {
    0, 2048, 1024, 1536, 0, 0, 512, 0, 3072, 2560, 0, 0, 3584, 0, 0, 0,
};

int pad_mask = 0;                       // buttons kept while GM_GameStatus bit 27
int pad_angle = 0;                      // added to every direction (camera-relative input)
int pad_seen = 0;
unsigned int pad_last;
unsigned int pad_last_raw;
unsigned int pad_fixed;                 // used instead of the pads while GM_GameStatus bit 30

unsigned int pad_press_history[6];      // presses of the last 6 frames, for quick
pad_state pads[4];

// Both pads' halves of the word.
unsigned int pad_swap_buttons(unsigned int buttons, unsigned int a, unsigned int b)
{
    unsigned int out;
    int i;

    out = buttons;
    for (i = 1; i >= 0; i--) {
        out &= ~(a | b);
        if (buttons & a) {
            out |= b;
        }
        if (buttons & b) {
            out |= a;
        }
        a <<= 16;
        b <<= 16;
    }
    return out;
}

unsigned int pad_arrange_buttons(unsigned int buttons)
{
    switch ((unsigned short)var_link[2] & 7) {
    case 1:
        return pad_swap_buttons(buttons, 0x20, 0x40);
    case 2:
        return pad_swap_buttons(buttons, 0x20, 0x80);
    }
    return buttons;
}

void pad_stick_buttons(unsigned int *buttons, unsigned char *info)
{
    unsigned int bits;
    unsigned char x, y;

    *buttons &= 0xFFFF0FFF;
    x = info[6];
    y = info[7];
    bits = 0;
    if (x < 64) {
        bits = 0x8000;
    } else if (x > 192) {
        bits = 0x2000;
    }
    if (y < 64) {
        bits |= 0x1000;
    } else if (y > 192) {
        bits |= 0x4000;
    }
    *buttons |= bits;
}

void pad_init(void)
{
    pad_state *p;
    int i;

    p = pads;
    for (i = 2; i > 0; i--) {
        p->release = 0;
        p->press = 0;
        p->status = 0;
        p->dir = -1;
        p++;
    }
    pad_last = 0;
    pad_angle = 0;
    for (i = 5; i >= 0; i--) {
        pad_press_history[i] = 0;
    }
}

// pads[0-1]: buttons after the config and GM_GameStatus filters; pads[2-3]: the same pads unfiltered.
void pad_read(void)
{
    unsigned char info[8];
    SVECTOR vec;
    unsigned int btn;
    unsigned int raw, all, press, release, press2, release2, quick, prev, prev_raw;
    pad_state *p;
    int i, n, dir, x, z;

    raw = func_8008EDB8(0);
    btn = pad_arrange_buttons(raw);
    if (display_hold > 0) {
        btn = 0;
        raw = 0;
    } else if (GM_GameStatus < 0) {
    } else if (GM_GameStatus & 0x40000000) {
        raw = pad_fixed;
        btn = raw;
    } else if (GM_GameStatus & 0x10000000) {
        btn = 0;
        raw = 0;
    } else if (GM_GameStatus & 0x08000000) {
        raw &= pad_mask;
        btn &= pad_mask;
    }
    all = 0;
    p = pads;
    for (i = 2; i > 0; i--) {
        if (func_8008EC04(i % 2 + 1, info) != 0 || ((GM_GameStatus & 0x40000000) && i == 2)) {
            n = info[1] - 1;
            p->analog = n;
            if (n > 0 && !(GM_GameStatus & 0xD0000000)) {
                if (btn & 0xF000) {
                    dir = (pad_dir_table[(btn & 0xF000) >> 12] + pad_angle) & 0xFFF;
                    p->dir = dir;
                } else {
                    x = ((info[6] - 128) / 8) << 8;
                    vec.vx = x;
                    z = ((info[7] - 128) / 8) << 8;
                    vec.vz = z;
                    if (x > -2048 && x < 2048 && z > -2048 && z < 2048) {    // dead zone
                        dir = -1;
                    } else {
                        dir = vec_dir(&vec) + pad_angle;
                    }
                    p->dir = dir;
                    pad_stick_buttons(&btn, info);
                }
                p->raw = *(int *)&info[4];
                if ((GM_GameStatus & 0x08000000) && !(pad_mask & 0xF000)) {
                    dir = -1;
                    p->analog = 0;
                    p->dir = dir;
                }
            } else {
                p->analog = 0;
                dir = btn & 0xF000;
                if (dir == 0) {
                    dir = -1;
                } else {
                    dir = (pad_dir_table[dir >> 12] + pad_angle) & 0xFFF;
                }
                p->dir = dir;
            }
            pad_seen |= 1 << i;
        } else {
            dir = -1;
            p->analog = 0;
            p->dir = dir;
        }
        p++;
        all |= btn << ((2 - i) * 16);
        btn >>= 16;
    }
    raw |= all & 0xF000F000;
    btn = all;
    mem_copy((char *)pads, (char *)&pads[2], 32);
    prev_raw = pad_last_raw;
    prev = pad_last;
    pad_last_raw = raw;
    press = btn & ~prev;
    release = ~btn & prev;
    press2 = raw & ~prev_raw;
    release2 = ~raw & prev_raw;
    pad_last = btn;
    quick = 0;
    if (press) {
        for (i = 0; i < 6; i++) {
            quick |= pad_press_history[i];
        }
        quick &= press;
    }
    pad_press_history[gv_frame_count % 6] = press;
    p = pads;
    for (i = 4; i > 0; i--) {
        if (i == 2) {
            btn = raw;
            press = press2;
            release = release2;
        }
        p->status = btn;
        p->press = press;
        press >>= 16;
        p->release = release;
        release >>= 16;
        p->quick = quick;
        quick >>= 16;
        btn >>= 16;
        p++;
    }
}

void pad_set_angle(int angle)
{
    pad_angle = angle;
}

int pad_get_angle(void)
{
    return pad_angle;
}

// No callers. With no direction bits it returns -1 - pad_angle, not -1.
int pad_dir_of(unsigned int buttons)
{
    int dir;

    dir = -1;
    if (buttons & 0xF000) {
        dir = (pad_dir_table[(buttons & 0xF000) >> 12] + pad_angle) & 0xFFF;
    }
    return dir - pad_angle;
}
