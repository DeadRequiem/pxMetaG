// Moving a value towards a target: half, a quarter or an eighth of the way each call, by a step, or over frames;
// angles the short way round; the _v forms work on arrays of halfwords.
#include "approach.h"

short approach_rates[16] = {            // 4096 / (n + 1): the share of the way for n frames left; 0 for none
    0, 2048, 1365, 1024, 819, 682, 585, 512, 455, 409, 372, 341, 315, 292, 273, 256,
};

// These seven are __inline__ with an outside copy too (GNU89 rules): a C99 build needs -fgnu89-inline.
__inline__ int approach_half(int a, int b)
{
    int d, r;

    d = b - a;
    if ((unsigned int)(d + 1) < 3) {    // within 1: b itself
        r = b;
    } else {
        r = a + d / 2;
    }
    return r;
}

__inline__ int approach_quarter(int a, int b)
{
    int d, r;

    d = b - a;
    if ((unsigned int)(d + 3) < 7) {    // within 3
        r = b;
    } else {
        r = a + d / 4;
    }
    return r;
}

__inline__ int approach_eighth(int a, int b)
{
    int d, r;

    d = b - a;
    if ((unsigned int)(d + 7) < 15) {   // within 7
        r = b;
    } else {
        r = a + d / 8;
    }
    return r;
}

// The or in an int, then kept in the short: in the short the compiler hoists 0xF000 out of the _v loops.
__inline__ int angle_near_to(int a, int b)
{
    int d, u;
    short t;

    d = (a - b) & 0xFFF;
    t = d;
    if (d > 2048) {
        u = d | 0xF000;
        t = u;
    }
    return b + t;
}

__inline__ int clamp_around(int x, int c, int r)
{
    int t;

    t = c - r;
    if (x < t) {
        x = t;
    } else {
        t = c + r;
        if (x > t) {
            x = t;
        }
    }
    return x;
}

// Its own copy is the original assembly (decompiled.csv kind asm); inlined, this C is what the build uses.
__inline__ int approach_step(int a, int b, int s)
{
    int r;

    if (a < b) {
        r = a + s;
        if (r < b) {
            return r;
        }
    } else {
        r = a - s;
        if (b < r) {
            return r;
        }
    }
    return b;
}

__inline__ int approach_frames(int a, int b, int n)
{
    if (n > 15) {
        n = 15;
    }
    n = approach_rates[n];
    if (!n) {
        return b;
    }
    return (b - a) * n / 4096 + a;
}

int approach_angle_half(int a, int b)
{
    return approach_half(angle_near_to(a, b), b);
}

int approach_angle_quarter(int a, int b)
{
    return approach_quarter(angle_near_to(a, b), b);
}

int approach_angle_eighth(int a, int b)
{
    return approach_eighth(angle_near_to(a, b), b);
}

int approach_angle_frames(int a, int b, int n)
{
    int x;

    if (n > 15) {
        n = 15;
    }
    n = approach_rates[n];
    x = angle_near_to(a, b);
    if (!n) {
        return b;
    }
    return (b - x) * n / 4096 + x;
}

void approach_half_v(short *a, short *b, int n)
{
    for (n--; n >= 0; n--) {
        *a = approach_half(*a, *b);
        a++;
        b++;
    }
}

void approach_quarter_v(short *a, short *b, int n)
{
    for (n--; n >= 0; n--) {
        *a = approach_quarter(*a, *b);
        a++;
        b++;
    }
}

void approach_eighth_v(short *a, short *b, int n)
{
    for (n--; n >= 0; n--) {
        *a = approach_eighth(*a, *b);
        a++;
        b++;
    }
}

void angle_near_to_v(short *a, short *b, int n)
{
    for (n--; n >= 0; n--) {
        *a = angle_near_to(*a, *b);
        a++;
        b++;
    }
}

// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
void clamp_around_v(short *a, short *b, int r, int n)
{
    for (n--; n >= 0; n--) {
        *a = clamp_around(*a, *b, r);
        a++;
        b++;
    }
}

void approach_step_v(short *a, short *b, int s, int n)
{
    for (n--; n >= 0; n--) {
        *a = approach_step(*a, *b, s);
        a++;
        b++;
    }
}

void approach_frames_v(short *a, short *b, int frames, int n)
{
    int x, y, r;

    if (frames > 15) {
        frames = 15;
    }
    frames = approach_rates[frames];
    for (n--; n >= 0; n--) {
        x = *a;
        y = *b;
        if (!frames) {
            r = y;
        } else {
            r = (y - x) * frames / 4096 + x;
        }
        *a = r;
        a++;
        b++;
    }
}

void approach_angle_half_v(short *a, short *b, int n)
{
    for (n--; n >= 0; n--) {
        *a = approach_half(angle_near_to(*a, *b), *b);
        a++;
        b++;
    }
}

void approach_angle_quarter_v(short *a, short *b, int n)
{
    for (n--; n >= 0; n--) {
        *a = approach_quarter(angle_near_to(*a, *b), *b);
        a++;
        b++;
    }
}

void approach_angle_eighth_v(short *a, short *b, int n)
{
    for (n--; n >= 0; n--) {
        *a = approach_eighth(angle_near_to(*a, *b), *b);
        a++;
        b++;
    }
}

// As approach_half_v, but b itself when the half step is within limit either way.
void approach_half_snap_v(short *a, short *b, int limit, int n)
{
    int x, y, d, r;

    for (n--; n >= 0; n--) {
        y = *b;
        x = *a;
        d = (y - x) / 2;
        if (d > -limit && d < limit) {
            r = y;
        } else {
            r = x + d;
        }
        *a = r;
        a++;
        b++;
    }
}

void approach_quarter_snap_v(short *a, short *b, int limit, int n)
{
    int x, y, d, r;

    for (n--; n >= 0; n--) {
        y = *b;
        x = *a;
        d = (y - x) / 4;
        if (d > -limit && d < limit) {
            r = y;
        } else {
            r = x + d;
        }
        *a = r;
        a++;
        b++;
    }
}

void approach_eighth_snap_v(short *a, short *b, int limit, int n)
{
    int x, y, d, r;

    for (n--; n >= 0; n--) {
        y = *b;
        x = *a;
        d = (y - x) / 8;
        if (d > -limit && d < limit) {
            r = y;
        } else {
            r = x + d;
        }
        *a = r;
        a++;
        b++;
    }
}

void approach_angle_frames_v(short *a, short *b, int frames, int n)
{
    int x, y, r;

    if (frames > 15) {
        frames = 15;
    }
    frames = approach_rates[frames];
    for (n--; n >= 0; n--) {
        x = angle_near_to(*a, *b);
        y = *b;
        if (!frames) {
            r = y;
        } else {
            r = (y - x) * frames / 4096 + x;
        }
        *a = r;
        a++;
        b++;
    }
}
