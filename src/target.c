// Targets: a table of 64 boxes that attacks, weapons, pushes and lines of fire test against each other. Each frame
// a target's owner moves it; an attacker's test marks what it reached and gives it the attack's values.
#include "sdk.h"
#include "control.h"
#include "error.h"
#include "target.h"
#include "util.h"

extern SVECTOR zero_vector;             // its file is not known (docs/open-items.md)
extern int map_shown;                   // the maps shown (map.c sets it; its file is not known)

int target_count;                       // entries in use, or freed in the middle
int target_free;                        // how many of those are free

target target_table[64];

static __inline__ int target_axis_meets(int a, int b, int s)
{
    return a - s <= b && b - s <= a;
}

static __inline__ int target_shown(int a, int b)
{
    return (map_shown & a) && (map_shown & b);
}

// Not of one side, their boxes meeting, both maps shown.
int target_overlap(target *a, target *b)
{
    int r;

    r = 0;
    if (!(a->side & b->side)
        && target_axis_meets(a->center.vx, b->center.vx, a->size.vx + b->size.vx)
        && target_axis_meets(a->center.vz, b->center.vz, a->size.vz + b->size.vz)
        && target_axis_meets(a->center.vy, b->center.vy, a->size.vy + b->size.vy)
        && target_shown(a->map, b->map)) {
        r = 1;
    }
    return r;
}

// The same for a target of no side (b's side not tested).
int target_overlap_sideless(target *a, target *b)
{
    int r;

    r = 0;
    if (!a->side
        && target_axis_meets(a->center.vx, b->center.vx, a->size.vx + b->size.vx)
        && target_axis_meets(a->center.vz, b->center.vz, a->size.vz + b->size.vz)
        && target_axis_meets(a->center.vy, b->center.vy, a->size.vy + b->size.vy)
        && target_shown(a->map, b->map)) {
        r = 1;
    }
    return r;
}

void target_init(void)
{
    target_count = 0;
    target_free = 0;
}

// From the end of those in use, else a freed one; 0 if none.
target *target_alloc(void)
{
    target *t;
    int n;

    if (!target_free) {
        if (target_count < 64) {
            t = &target_table[target_count];
            t->class = 1;
            target_count++;
            return t;
        }
    } else {
        for (n = target_count, t = target_table; n > 0; t++, n--) {
            if (!t->class) {
                t->class = 1;
                target_free--;
                return t;
            }
        }
        print_error("target system invalid\n", 0);
        target_free = 0;
    }
    return 0;
}

void GM_FreeTarget(target *t)
{
    if (t) {
        if (t < target_table || t >= &target_table[64]) {
            assertion_failed("target.c", 369);
        }
        if (t == &target_table[target_count - 1]) {
            target_count--;
        } else {
            target_free++;
        }
        t->class = 0;
    }
}

void GM_MoveTarget(target *t, SVECTOR *pos)
{
    t->center = *pos;
    t->map = GM_CurrentMap;
}

// An attack: the first target it reaches, which gets its values, or 0.
target *target_hit_class2(target *self)
{
    target *t;
    int n;

    if (!self->f18 || !self->f1C) {
        assertion_failed("target.c", 403);
    }
    for (n = target_count, t = target_table; n > 0; t++, n--) {
        if (self != t && (t->class & 2) && target_overlap(t, self) && !(t->damaged & 2)) {
            t->damaged |= 2;
            t->hit_kind = self->hit_kind;
            t->f18 = self->f18;
            t->f1C = self->f1C;
            t->f2A -= self->f2A;
            t->attacked = 1;
            self->damaged |= 2;
            return t;
        }
    }
    return 0;
}

target *target_hit_class40(target *self)
{
    target *t;
    int n;

    if (!self->f18 || !self->f1C) {
        assertion_failed("target.c", 440);
    }
    for (n = target_count, t = target_table; n > 0; t++, n--) {
        if (self != t && (t->class & 0x40) && target_overlap(t, self) && !(t->damaged & 0x40)) {
            t->damaged |= 0x40;
            self->damaged |= 0x40;
            return t;
        }
    }
    return 0;
}

// Every target reached loses self's life value; whether any was.
int target_hit_class80(target *self)
{
    target *t;
    SVECTOR unused;                     // never used: the original's frame has it
    int n, life, old;

    if (!(self->class & 0x80)) {
        return 0;
    }
    if (self->damaged & 0x80) {
        return 1;
    }
    life = self->life;
    if (life < 0) {
        assertion_failed("target.c", 473);
    }
    for (n = target_count, t = target_table; n > 0; t++, n--) {
        if (self != t && (t->class & 0x80) && target_overlap(t, self)) {
            old = t->life;
            t->life = old - life;
            t->taken += old - t->life;
            t->damaged |= 0x80;
            self->damaged |= 0x80;
        }
    }
    if (self->damaged & 0x80) {
        return 1;
    }
    return 0;
}

// By the mode's low bits: 0 none left, 1 less the other's, 2 none unless the other's was less, 3 all.
static __inline__ int target_life_left(int mode, int life, int other)
{
    switch (mode & 3) {
    case 0:
        return 0;
    case 1:
        return life - other;
    case 2:
        return (other < life) ? life : 0;
    }
    return life;
}

// A weapon's push given away from its centre, hit_push.vx long.
static __inline__ void target_push_away(target *t, target *self)
{
    SVECTOR d, v;

    vec_sub(&t->center, &self->center, &d);
    vec_from_dir(vec_dir(&d), self->hit_push.vx, &v);
    vec_add(&t->hit_push, &v, &t->hit_push);
}

// A weapon: every target reached takes life by its mode, the weapon its own by the target's, until the weapon
// has none left; returns the life the weapon lost.
int target_damage(target *self)
{
    target *t;
    int n, life, mode, old, r;

    life = self->life;
    mode = self->mode;
    if (life < 0) {
        assertion_failed("target.c", 507);
    }
    for (n = target_count, t = target_table; n > 0; t++, n--) {
        if (self != t && (t->class & 4) && target_overlap(t, self)) {
            t->damaged |= 4;
            old = t->life;
            t->life = target_life_left(t->mode, old, life);
            life = target_life_left(mode, life, old);
            t->taken += old - t->life;
            t->f2A -= self->f2A;
            t->hit_kind = self->hit_kind;
            t->f44 = self->f44;
            if (mode & 4) {
                target_push_away(t, self);
            } else {
                vec_add(&t->hit_push, &self->hit_push, &t->hit_push);
            }
            if (life < 0) {
                break;
            }
        }
    }
    r = self->life - life;
    self->life = life;
    if (r > 0) {
        self->damaged |= 4;
    }
    return r;
}

// Half each, along the axis they overlap less (x or z); the overlaps signed as self lies from t.
static __inline__ int target_push_apart(target *t, target *self)
{
    int x, z, dir, d, s;

    s = t->size.vx;
    d = self->size.vx;
    s += d;
    d = self->center.vx - t->center.vx;
    if (d >= 0) {
        s -= d;
        if (s < 0) {
            s = 0;
        }
        x = s;
    } else {
        d += s;
        if (d < 0) {
            d = 0;
        }
        x = -d;
    }
    if (!x) {
        return 0;
    }
    s = t->size.vz;
    d = self->size.vz;
    s += d;
    d = self->center.vz - t->center.vz;
    if (d >= 0) {
        s -= d;
        if (s < 0) {
            s = 0;
        }
        z = s;
    } else {
        d += s;
        if (d < 0) {
            d = 0;
        }
        z = -d;
    }
    if (!z) {
        return 0;
    }
    if (t->hit_flags & 2) {
        return 1;
    }
    if (abs(x) <= abs(z)) {
        x /= 2;
        self->push.vx += x;
        t->push.vx -= x;
        dir = 4;
        if (x > 0) {
            dir = 2;
        }
    } else {
        z /= 2;
        self->push.vz += z;
        t->push.vz -= z;
        dir = 3;
        if (z > 0) {
            dir = 1;
        }
    }
    if (t->hit_flags & 1) {
        self->push.pad = dir;
    }
    return 1;
}

// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
// The target and those of no side it meets are pushed apart; whether any were.
int GM_PushTarget(target *self)
{
    target *t;
    int n;

    if (!(self->class & 8)) {
        return 0;
    }
    self->push = zero_vector;
    self->push.pad = 0;
    for (n = target_count, t = target_table; n > 0; t++, n--) {
        t->pushed_by = 0;
        if (self != t && (t->class & 8) && target_overlap_sideless(t, self)
            && target_push_apart(t, self)) {
            t->damaged |= 8;
            self->damaged |= 8;
            t->pushed_by = self->side;
        }
    }
    if (self->damaged & 8) {
        return 1;
    }
    return 0;
}

void target_set(target *t, int class, int side, SVECTOR *size)
{
    if (!size) {
        assertion_failed("target.c", 618);
    }
    t->class = class;
    t->side = side;
    t->damaged = 0;
    t->map = GM_CurrentMap;
    t->size = *size;
    t->hit_flags = 0;
}

void target_set_attack(target *t, int kind, int f2A, SVECTOR *f18, SVECTOR *f1C)
{
    t->f18 = f18;
    t->hit_kind = kind;
    t->f2A = f2A;
    t->f1C = f1C;
}

void target_set_weapon(target *t, int mode, int kind, int life, int f2A, SVECTOR *push)
{
    if (!push) {
        assertion_failed("target.c", 648);
    }
    t->mode = mode;
    t->hit_kind = kind;
    t->life = life;
    t->f2A = f2A;
    t->taken = 0;
    t->hit_push = *push;
    t->f44 = -1;
}

void GM_SetC4Target(target *t, int c4)
{
    t->c4 = c4;
}

void target_box_between(SVECTOR *a, SVECTOR *b, target *t)
{
    int p, q, d;

    p = a->vx;
    q = b->vx;
    d = (p - q) / 2;
    t->center.vx = (p + q) / 2;
    t->size.vx = abs(d);
    p = a->vy;
    q = b->vy;
    d = (p - q) / 2;
    t->center.vy = (p + q) / 2;
    t->size.vy = abs(d);
    p = a->vz;
    q = b->vz;
    d = (p - q) / 2;
    t->center.vz = (p + q) / 2;
    t->size.vz = abs(d);
}

// The first face the line from a to b meets, crossed along x, else y, else z: 1 with the point in out, or 0.
int target_line_cross(SVECTOR *a, SVECTOR *b, target *t, SVECTOR *out)
{
    int e, d, f, s, in, p, q;

    e = a->vx;
    d = b->vx - e;
    if (d) {
        f = t->center.vx;
        s = t->size.vx;
        if (f < e) {
            f += s;
            in = e < f;
        } else {
            f -= s;
            in = f < e;
        }
        if (in) {
            f = e;
        }
        p = a->vy + (b->vy - a->vy) * (f - e) / d;
        if (p >= t->center.vy - t->size.vy && p <= t->center.vy + t->size.vy) {
            q = a->vz + (b->vz - a->vz) * (f - e) / d;
            if (q >= t->center.vz - t->size.vz && q <= t->center.vz + t->size.vz) {
                out->vx = f;
                out->vy = p;
                out->vz = q;
                return 1;
            }
        }
    }
    e = a->vy;
    d = b->vy - e;
    if (d) {
        f = t->center.vy;
        s = t->size.vy;
        if (f < e) {
            f += s;
            in = e < f;
        } else {
            f -= s;
            in = f < e;
        }
        if (in) {
            f = e;
        }
        p = a->vz + (b->vz - a->vz) * (f - e) / d;
        if (p >= t->center.vz - t->size.vz && p <= t->center.vz + t->size.vz) {
            q = a->vx + (b->vx - a->vx) * (f - e) / d;
            if (q >= t->center.vx - t->size.vx && q <= t->center.vx + t->size.vx) {
                out->vy = f;
                out->vz = p;
                out->vx = q;
                return 1;
            }
        }
    }
    e = a->vz;
    d = b->vz - e;
    if (d) {
        f = t->center.vz;
        s = t->size.vz;
        if (f < e) {
            f += s;
            in = e < f;
        } else {
            f -= s;
            in = f < e;
        }
        if (in) {
            f = e;
        }
        p = a->vx + (b->vx - a->vx) * (f - e) / d;
        if (p >= t->center.vx - t->size.vx && p <= t->center.vx + t->size.vx) {
            q = a->vy + (b->vy - a->vy) * (f - e) / d;
            if (q >= t->center.vy - t->size.vy && q <= t->center.vy + t->size.vy) {
                out->vz = f;
                out->vx = p;
                out->vy = q;
                return 1;
            }
        }
    }
    return 0;
}

// Lines (class 0x10) against targets not of side: out the nearest point met, the box shrunk to each hit in turn.
int target_line_nearest(SVECTOR *a, SVECTOR *b, int map, SVECTOR *out, int side)
{
    target box;
    target *t;
    int n, hit;

    box.map = map;
    box.side = 0;
    target_box_between(a, b, &box);
    t = target_table;
    hit = 0;
    for (n = target_count; n > 0; t++, n--) {
        if (t->side != side && (t->class & 0x10) && target_overlap(t, &box)
            && target_line_cross(a, b, t, out)) {
            target_box_between(a, out, &box);
            hit = 1;
        }
    }
    return hit;
}

// Lines against the targets that take them (hit_flags bit 1).
int target_line_any(SVECTOR *a, SVECTOR *b, int map, SVECTOR *out)
{
    target box;
    target *t;
    int n;

    box.map = map;
    box.side = 0;
    target_box_between(a, b, &box);
    for (n = target_count, t = target_table; n > 0; t++, n--) {
        if ((t->hit_flags & 1) && (t->class & 0x10) && target_overlap(t, &box)
            && target_line_cross(a, b, t, out)) {
            goto found;
        }
    }
    return 0;
found:
    return 1;
}

void target_get_table(int *count, target **table)
{
    *count = target_count;
    *table = target_table;
}
