// Motions: an object's parts turned, frame by frame, by the keys of its motion data (bit streams of deltas, eased
// along curves), blended in over a number of frames, with a second action able to take over some of the parts.
#include "sdk.h"
#include "cache.h"
#include "control.h"
#include "error.h"
#include "gte.h"
#include "object.h"
#include "motion.h"

int motion_begin(motion_ctrl *m, motion_slot *s, int action);
void motion_read_key(motion_joint *j);
int motion_step(motion_ctrl *m, motion_slot *s);
void motion_interp(motion_joint *j, SVECTOR *out);
void motion_fix(motion_ctrl *m, motion_slot *s);
int motion_begin_at(motion_ctrl *m, motion_slot *s, int action, int frame);
void motion_skip(motion_joint *j, int frames);
int motion_waist(SVECTOR *cur, SVECTOR *target);

// The eases: for each, the share of a delta reached (of 4096) at each 64th of the way.
short motion_curves[15][64] = {
    {
        494, 1064, 1390, 1638, 1838, 2010, 2158, 2292, 2412, 2522, 2622, 2714, 2798, 2878, 2952, 3022,
        3086, 3148, 3206, 3260, 3311, 3360, 3406, 3448, 3490, 3528, 3566, 3600, 3634, 3666, 3695, 3724,
        3750, 3776, 3800, 3823, 3844, 3865, 3884, 3903, 3920, 3936, 3951, 3966, 3979, 3992, 4003, 4014,
        4024, 4034, 4042, 4050, 4057, 4064, 4070, 4075, 4079, 4083, 4087, 4090, 4092, 4094, 4095, 4095,
    },
    {
        178, 648, 966, 1216, 1424, 1604, 1764, 1908, 2038, 2156, 2266, 2368, 2464, 2552, 2636, 2714,
        2786, 2856, 2922, 2984, 3044, 3100, 3154, 3206, 3254, 3300, 3344, 3386, 3426, 3466, 3502, 3537,
        3570, 3603, 3634, 3663, 3691, 3718, 3743, 3768, 3791, 3813, 3834, 3854, 3874, 3892, 3910, 3926,
        3942, 3957, 3971, 3984, 3997, 4009, 4020, 4030, 4040, 4049, 4058, 4066, 4073, 4080, 4086, 4092,
    },
    {
        92, 406, 664, 884, 1076, 1248, 1404, 1548, 1680, 1802, 1916, 2022, 2122, 2218, 2306, 2392,
        2472, 2548, 2622, 2692, 2758, 2822, 2882, 2940, 2996, 3050, 3101, 3150, 3198, 3244, 3287, 3330,
        3370, 3409, 3446, 3482, 3518, 3551, 3584, 3614, 3644, 3673, 3701, 3728, 3754, 3778, 3802, 3825,
        3847, 3868, 3888, 3908, 3927, 3945, 3962, 3979, 3994, 4010, 4024, 4038, 4051, 4064, 4076, 4087,
    },
    {
        56, 272, 466, 644, 806, 958, 1100, 1232, 1356, 1474, 1586, 1692, 1792, 1888, 1980, 2068,
        2152, 2234, 2310, 2386, 2458, 2526, 2592, 2658, 2720, 2780, 2836, 2892, 2947, 3000, 3050, 3099,
        3146, 3192, 3238, 3280, 3322, 3363, 3402, 3441, 3478, 3514, 3549, 3582, 3616, 3648, 3678, 3708,
        3738, 3766, 3793, 3820, 3846, 3871, 3895, 3918, 3941, 3964, 3985, 4006, 4026, 4045, 4064, 4082,
    },
    {
        38, 192, 338, 476, 608, 734, 854, 970, 1082, 1188, 1292, 1390, 1486, 1580, 1668, 1756,
        1840, 1920, 2000, 2076, 2150, 2222, 2294, 2362, 2428, 2492, 2556, 2618, 2676, 2735, 2792, 2848,
        2902, 2954, 3006, 3056, 3104, 3152, 3199, 3244, 3289, 3332, 3375, 3416, 3457, 3496, 3536, 3574,
        3610, 3646, 3682, 3716, 3750, 3784, 3816, 3848, 3878, 3908, 3938, 3967, 3995, 4022, 4050, 4076,
    },
    {
        28, 140, 250, 358, 462, 564, 664, 760, 856, 948, 1040, 1128, 1214, 1300, 1384, 1464,
        1544, 1622, 1700, 1774, 1848, 1922, 1992, 2062, 2130, 2198, 2264, 2328, 2392, 2454, 2516, 2576,
        2636, 2694, 2752, 2808, 2863, 2918, 2972, 3024, 3076, 3126, 3177, 3226, 3275, 3323, 3370, 3416,
        3462, 3507, 3552, 3594, 3638, 3680, 3722, 3762, 3802, 3842, 3882, 3920, 3958, 3996, 4032, 4068,
    },
    {
        20, 104, 188, 272, 354, 434, 516, 594, 674, 752, 828, 906, 980, 1056, 1130, 1204,
        1276, 1348, 1420, 1490, 1560, 1630, 1700, 1768, 1834, 1902, 1968, 2034, 2098, 2164, 2228, 2290,
        2354, 2416, 2478, 2540, 2600, 2660, 2720, 2778, 2838, 2896, 2954, 3010, 3066, 3124, 3178, 3234,
        3288, 3344, 3398, 3450, 3504, 3556, 3608, 3660, 3712, 3762, 3812, 3862, 3912, 3962, 4010, 4059,
    },
    {
        15, 79, 143, 207, 271, 335, 399, 463, 527, 591, 655, 719, 783, 847, 911, 975,
        1039, 1103, 1167, 1231, 1295, 1359, 1423, 1487, 1551, 1615, 1679, 1743, 1807, 1871, 1935, 1999,
        2063, 2127, 2191, 2255, 2319, 2383, 2447, 2511, 2575, 2639, 2703, 2767, 2831, 2895, 2959, 3023,
        3087, 3151, 3215, 3279, 3343, 3407, 3471, 3535, 3599, 3663, 3727, 3791, 3855, 3919, 3983, 4047,
    },
    {
        12, 60, 108, 158, 206, 256, 306, 358, 408, 460, 512, 564, 617, 670, 724, 778,
        832, 888, 944, 1000, 1056, 1112, 1170, 1228, 1286, 1344, 1404, 1464, 1524, 1586, 1647, 1710,
        1772, 1834, 1898, 1962, 2028, 2092, 2158, 2226, 2292, 2360, 2430, 2498, 2568, 2638, 2710, 2782,
        2854, 2928, 3000, 3076, 3150, 3226, 3304, 3382, 3460, 3538, 3618, 3700, 3782, 3864, 3948, 4032,
    },
    {
        8, 44, 80, 118, 156, 194, 232, 272, 312, 352, 394, 436, 478, 522, 565, 610,
        655, 701, 748, 796, 844, 892, 942, 992, 1044, 1096, 1150, 1204, 1258, 1314, 1372, 1430,
        1488, 1548, 1608, 1670, 1734, 1798, 1864, 1930, 1998, 2066, 2138, 2208, 2282, 2356, 2432, 2510,
        2590, 2670, 2752, 2836, 2922, 3010, 3100, 3192, 3286, 3382, 3480, 3580, 3684, 3790, 3898, 4010,
    },
    {
        6, 32, 58, 86, 114, 142, 171, 201, 232, 263, 295, 328, 361, 395, 430, 466,
        502, 540, 578, 618, 658, 698, 740, 784, 828, 872, 918, 966, 1014, 1064, 1114, 1166,
        1220, 1274, 1330, 1388, 1446, 1508, 1570, 1634, 1698, 1766, 1836, 1906, 1980, 2056, 2134, 2214,
        2296, 2382, 2470, 2560, 2654, 2752, 2854, 2958, 3068, 3180, 3300, 3422, 3552, 3686, 3828, 3978,
    },
    {
        4, 22, 40, 59, 79, 100, 120, 142, 164, 188, 212, 236, 262, 288, 315, 343,
        372, 401, 432, 463, 495, 528, 563, 598, 635, 672, 712, 752, 792, 836, 879, 924,
        972, 1020, 1070, 1120, 1174, 1229, 1286, 1344, 1406, 1468, 1534, 1602, 1672, 1746, 1822, 1900,
        1984, 2070, 2158, 2252, 2352, 2454, 2564, 2678, 2798, 2928, 3064, 3210, 3368, 3538, 3722, 3926,
    },
    {
        2, 13, 25, 37, 50, 64, 78, 92, 108, 124, 141, 159, 177, 196, 216, 237,
        258, 281, 304, 328, 354, 380, 408, 436, 465, 496, 527, 560, 594, 630, 666, 705,
        744, 786, 829, 874, 920, 968, 1018, 1071, 1126, 1182, 1242, 1304, 1370, 1438, 1508, 1582,
        1662, 1744, 1832, 1924, 2020, 2124, 2234, 2352, 2480, 2616, 2766, 2930, 3112, 3316, 3554, 3836,
    },
    {
        1, 6, 12, 18, 25, 33, 41, 50, 60, 70, 80, 92, 104, 117, 131, 146,
        161, 177, 194, 212, 230, 250, 271, 292, 315, 339, 364, 390, 418, 446, 476, 508,
        540, 574, 610, 648, 688, 728, 772, 817, 864, 914, 966, 1022, 1080, 1140, 1204, 1272,
        1344, 1420, 1500, 1586, 1678, 1776, 1882, 1996, 2120, 2256, 2408, 2576, 2770, 2996, 3276, 3650,
    },
    {
        0, 0, 1, 2, 4, 7, 10, 13, 18, 23, 28, 34, 41, 49, 57, 66,
        76, 86, 97, 109, 122, 136, 151, 166, 183, 201, 220, 240, 261, 283, 306, 331,
        358, 385, 414, 444, 477, 511, 547, 585, 625, 667, 712, 758, 808, 861, 916, 976,
        1040, 1106, 1178, 1254, 1336, 1426, 1522, 1626, 1740, 1866, 2008, 2168, 2352, 2572, 2852, 3256,
    },
};
// 65536 / a key's length in frames.
int motion_scales[16] = {
    65536, 65536, 32768, 21845, 16384, 13107, 10922, 9362,
    8192, 7281, 6553, 5957, 5461, 5041, 4681, 4369,
};
// A blend's weight (of 4096) by the frames it has left: 4096 / (frames + 1).
short motion_weights[16] = {
    4096, 2048, 1365, 1024, 819, 682, 585, 512, 455, 409, 372, 341, 315, 292, 273, 256,
};

MATRIX motion_blend_matrix = {0};       // the light matrix, its diagonal the blend's weight
MATRIX motion_ease_matrix = {0};        // the rotation matrix, its diagonal the ease's

// The next value of a stream of signed values, w bits wide.
#define motion_get(v, mask, p, bit, w) \
    v = (unsigned int)((p)[0] + ((p)[1] << 16)) >> (bit); \
    mask = (1 << (w)) - 1; \
    v &= mask; \
    if (v & (1 << ((w) - 1))) { \
        v |= ~mask; \
    } \
    bit += (w); \
    if (bit & 16) { \
        (p)++; \
        bit &= 15; \
    }

// The turn from b to a, in -2048 to 2047.
#define motion_diff(d, a, b) \
    d = (a) - (b); \
    if (d >= 0) { \
        d &= 0xFFF; \
        if (d >= 2048) { \
            d -= 4096; \
        } \
    } else { \
        d |= 0xF000; \
        if (d < -2048) { \
            d += 4096; \
        } \
    }

// Each turn of d made the turn from a to it.
static inline void motion_diff_vec(SVECTOR *d, SVECTOR *a)
{
    int t;

    motion_diff(t, d->vx, a->vx);
    d->vx = t;
    motion_diff(t, d->vy, a->vy);
    d->vy = t;
    motion_diff(t, d->vz, a->vz);
    d->vz = t;
}

int GM_ConfigMotionControl(gm_object *obj, motion_ctrl *m, int name, motion_joint *a_joints, motion_joint *b_joints,
                           control *ctrl, SVECTOR *rots)
{
    m->oar = GV_GetCache(cache_id(name, 'o'));
    if (!m->oar) {
        assertion_failed("motion.c", 267);
    }
    m->rot = &ctrl->rot;
    m->step = &ctrl->step;
    m->height = &obj->height;
    m->rots = rots;
    m->a.left = 0;
    m->a.frame = 0;
    m->a.root = 0;
    m->a.mask = 0;
    m->a.joints = a_joints;
    m->a.action = 0;
    m->a.f12 = 0;
    m->a.repeat = 0;
    m->a.result = 0;
    m->b.left = 0;
    m->b.frame = 0;
    m->b.root = 0;
    m->b.mask = -1;
    m->b.joints = b_joints;
    m->b.action = 0;
    m->b.f12 = 0;
    m->b.repeat = 0;
    m->b.result = 0;
    m->blend = 0;
    obj->objs->rots = rots;
    obj->objs->root_rot = &m->root_rot;
    obj->m_ctrl = m;
    return 0;
}

int GM_ConfigMotionAdjust(gm_object *obj, SVECTOR *adjust)
{
    obj->objs->adjust = adjust;
    return 0;
}

void motion_start(motion_ctrl *m, int action, int frame, int blend)
{
    MATRIX save;
    motion_slot *s;

    ReadRotMatrix(&save);
    s = &m->a;
    if (m->a.left) {
        motion_fix(m, s);
    }
    if (frame == 0) {
        motion_begin(m, s, action);
    } else {
        motion_begin_at(m, s, action, frame);
    }
    if (s->left == 1) {
        s->repeat = 2;
    } else {
        s->repeat = 1;
    }
    s->action = action;
    SetRotMatrix(&save);
}

void motion_start_override(motion_ctrl *m, int action, int frame, int blend)
{
    MATRIX save;
    motion_slot *s;

    ReadRotMatrix(&save);
    s = &m->b;
    if (m->b.left) {
        motion_fix(m, s);
    }
    if (frame == 0) {
        motion_begin(m, s, action);
    } else {
        motion_begin_at(m, s, action, frame);
    }
    if (s->left == 1) {
        s->repeat = 2;
    } else {
        s->repeat = 1;
    }
    s->action = action;
    SetRotMatrix(&save);
}

// An action from its first frame: the root's stream and widths, then each part's first key.
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
int motion_begin(motion_ctrl *m, motion_slot *s, int action)
{
    MATRIX unused;                      // never used; the original's frame has room for it
    motion_joint *j;
    unsigned short *p;
    unsigned short *stream;
    unsigned int v;
    int n, i;

    n = m->oar->n_joints;
    i = 0;
    j = s->joints;
    p = m->oar->actions + (n + 2) * action;
    s->left = *p++;
    s->frame = 0;
    s->root = 0;
    stream = m->oar->data + *p++;
    j->rot.vy = *stream++;
    v = stream[0] + (stream[1] << 16);
    stream++;
    j->bit = 0;
    j->bits = stream;
    j->delta.vx = v & 0xF;
    v = (v & 0xFFFF) >> 4;
    j->delta.vy = v & 0xF;
    j->delta.vz = (v >> 4) & 0xF;
    j++;
    for (; i < n; i++, j++, p++) {
        stream = m->oar->data + *p;
        v = *stream;
        j->bits = stream;
        j->bit = 12;
        v &= 0xFFF;
        j->width[0] = v & 0xF;
        v >>= 4;
        j->width[1] = v & 0xF;
        j->width[2] = (v >> 4) & 0xF;
        motion_read_key(j);
        if (i == 0) {
            motion_waist(&j->rot, &j->delta);
        } else {
            motion_diff_vec(&j->delta, &j->rot);
        }
    }
    return 0;
}

// A part's next key: its length and ease, then its deltas.
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
void motion_read_key(motion_joint *j)
{
    unsigned short *p;
    unsigned int v, b, mask;
    int bit, nb, w;

    bit = j->bit;
    p = j->bits;
    nb = bit + 8;
    v = (unsigned int)(p[0] + (p[1] << 16)) >> bit;
    b = v & 0xFF;
    bit = nb;
    if (nb & 16) {
        p++;
        bit = nb & 15;
    }
    b >>= 4;
    w = j->width[0];
    j->length = v & 0xF;
    j->curve = b & 0xF;
    j->left = j->length - 1;
    j->scale = motion_scales[j->length];
    motion_get(v, mask, p, bit, w);
    j->delta.vx = v;
    w = j->width[1];
    motion_get(v, mask, p, bit, w);
    j->delta.vy = v;
    w = j->width[2];
    motion_get(v, mask, p, bit, w);
    j->delta.vz = v;
    j->bit = bit;
    j->bits = p;
}

// A frame of both actions; an action at its end starts again, or holds while the blend lasts.
int motion_act(motion_ctrl *m)
{
    MATRIX save;
    motion_slot *s;
    int ret;

    ReadRotMatrix(&save);
    m->step->vx = 0;
    m->step->vz = 0;
    s = &m->a;
    if (m->a.repeat) {
        ret = motion_step(m, s);
        if (ret == -1) {
            if (m->a.repeat & 1) {
                motion_begin(m, s, m->a.action);
            }
            if (m->a.repeat & 2) {
                if (m->blend) {
                    motion_begin(m, s, m->a.action);
                } else {
                    m->a.repeat = 0;
                }
            }
            ret = 0;
        }
        s->result = ret;
    }
    s = &m->b;
    if (m->b.repeat) {
        ret = motion_step(m, s);
        if (ret == -1) {
            if (m->b.repeat & 1) {
                motion_begin(m, s, m->b.action);
            }
            if (m->b.repeat & 2) {
                if (m->blend) {
                    motion_begin(m, s, m->b.action);
                } else {
                    m->b.repeat = 0;
                    if (m->a.repeat == 0) {
                        m->a.repeat = 2;
                    }
                }
            }
            ret = 0;
        }
        s->result = ret;
    }
    SetRotMatrix(&save);
    return ret;
}

// A frame of an action: the root's move (turned by the control's turn) and height, then each part eased toward
// its key and blended in; -1 on the last frame, 1 when one is left.
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
int motion_step(motion_ctrl *m, motion_slot *s)
{
    MATRIX mtx;
    SVECTOR r;
    SVECTOR r2;
    SVECTOR v;
    motion_joint *j;
    SVECTOR *rots;
    SVECTOR *root;
    unsigned short *p;
    unsigned int x, mask;
    int n, done, w, bit, i, bits, d, y;
    short keep;

    j = s->joints;
    n = m->oar->n_joints;
    done = 0;
    if (s->left == 0) {
        return -1;
    }
    s->frame++;
    w = motion_weights[m->blend];
    motion_blend_matrix.m[0][0] = w;
    motion_blend_matrix.m[1][1] = w;
    motion_blend_matrix.m[2][2] = w;
    gte_SetLightMatrix(&motion_blend_matrix);
    if (!(s->mask & 1)) {
        if (s->root == 0) {
            bit = j->bit;
            p = j->bits;
            RotMatrix(m->rot, &mtx);
            gte_SetRotMatrix(&mtx);
            motion_get(x, mask, p, bit, j->delta.vx);
            v.vx = x;
            motion_get(x, mask, p, bit, j->delta.vy);
            y = x + j->rot.vy;
            v.vy = 0;
            motion_get(x, mask, p, bit, j->delta.vz);
            v.vz = x;
            gte_ldv0(&v);
            gte_rtv0();
            keep = m->step->vy;
            gte_stsv(m->step);
            m->step->vy = keep;
            j->bit = bit;
            j->bits = p;
            *m->height += (y - *m->height) * w / 4096;
        } else if (s->root == 1) {
            m->step->vx = 0;
            m->step->vz = 0;
        }
    }
    if (s->left == 1) {
        done = -1;
    }
    bits = s->mask;
    rots = m->rots;
    j++;
    if (!(bits & 2)) {
        motion_interp(j, &r);
        r.vx = (r.vx + j->rot.vx) & 0xFFF;
        r.vy = (r.vy + j->rot.vy) & 0xFFF;
        r.vz = (r.vz + j->rot.vz) & 0xFFF;
        root = &m->root_rot;
        motion_diff(d, r.vx, root->vx);
        r.vx = d;
        motion_diff(d, r.vy, root->vy);
        r.vy = d;
        motion_diff(d, r.vz, root->vz);
        r.vz = d;
        gte_ldv0(&r);
        gte_llv0();
        gte_stsv(&r);
        root->vx = (root->vx + r.vx) & 0xFFF;
        root->vy = (root->vy + r.vy) & 0xFFF;
        root->vz = (root->vz + r.vz) & 0xFFF;
    }
    for (i = 0; i < n; i++, j++, rots++, bits >>= 1) {
        motion_interp(j, &r2);
        r2.vx = (r2.vx + j->rot.vx) & 0xFFF;
        r2.vy = (r2.vy + j->rot.vy) & 0xFFF;
        r2.vz = (r2.vz + j->rot.vz) & 0xFFF;
        if (--j->left < 0) {
            j->rot = r2;
            if (!done) {
                motion_read_key(j);
                motion_diff(d, j->delta.vx, j->rot.vx);
                j->delta.vx = d;
                motion_diff(d, j->delta.vy, j->rot.vy);
                j->delta.vy = d;
                motion_diff(d, j->delta.vz, j->rot.vz);
                j->delta.vz = d;
            }
        }
        if (!(bits & 1)) {
            if (i == 0) {
                motion_waist(rots, &r2);
            } else {
                motion_diff(d, r2.vx, rots->vx);
                r2.vx = d;
                motion_diff(d, r2.vy, rots->vy);
                r2.vy = d;
                motion_diff(d, r2.vz, rots->vz);
                r2.vz = d;
            }
            gte_ldv0(&r2);
            gte_llv0();
            gte_stsv(&r2);
            rots->vx = (rots->vx + r2.vx) & 0xFFF;
            rots->vy = (rots->vy + r2.vy) & 0xFFF;
            rots->vz = (rots->vz + r2.vz) & 0xFFF;
        }
    }
    if (--s->left == 1) {
        done = 1;
    }
    return done;
}

// How far a part is along its delta now, by its ease (the GTE's rotation matrix scales the delta).
void motion_interp(motion_joint *j, SVECTOR *out)
{
    int w;

    w = j->scale * (j->length - j->left);
    w >>= 10;
    if (w != 64) {
        w = motion_curves[j->curve][w];
    } else {
        w = 4096;
    }
    motion_ease_matrix.m[0][0] = w;
    motion_ease_matrix.m[1][1] = w;
    motion_ease_matrix.m[2][2] = w;
    gte_SetRotMatrix(&motion_ease_matrix);
    gte_ldv0(&j->delta);
    gte_rtv0();
    gte_stsv(out);
}

void motion_fix_a(motion_ctrl *m)
{
    motion_fix(m, &m->a);
}

void motion_fix_b(motion_ctrl *m)
{
    motion_fix(m, &m->b);
}

// An action stopped where it is: each part keeps the turn it has reached.
void motion_fix(motion_ctrl *m, motion_slot *s)
{
    SVECTOR r;
    motion_joint *j;
    int i, n;

    i = 0;
    j = s->joints;
    j++;
    n = m->oar->n_joints;
    s->left = 0;
    s->root = 1;
    for (; i < n; i++, j++) {
        motion_interp(j, &r);
        j->rot.vx += r.vx;
        j->rot.vy += r.vy;
        j->rot.vz += r.vz;
    }
}

// An action from a later frame (at most its last): the root's stream moved past it, each part's keys skipped.
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
int motion_begin_at(motion_ctrl *m, motion_slot *s, int action, int frame)
{
    motion_joint *j;
    unsigned short *p;
    unsigned short *stream;
    unsigned int v, t;
    int n, i, d, wx, wy, wz, bits;

    n = m->oar->n_joints;
    j = s->joints;
    p = m->oar->actions + (n + 2) * action;
    s->left = *p++;
    s->frame = 0;
    if (frame >= s->left) {
        frame = s->left - 1;
    }
    s->left = s->left - frame;
    s->root = 0;
    stream = m->oar->data + *p++;
    j->rot.vy = *stream++;
    v = stream[0] + (stream[1] << 16);
    wx = v & 0xF;
    v = (v & 0xFFFF) >> 4;
    wy = v & 0xF;
    wz = (v >> 4) & 0xF;
    bits = (unsigned short)(wx + wy + wz) * frame;
    i = 0;
    stream++;
    j->delta.vx = wx;
    j->delta.vy = wy;
    j->delta.vz = wz;
    stream += bits >> 4;
    j->bit = bits & 0xF;
    j->bits = stream;
    j++;
    for (; i < n; i++, j++, p++) {
        stream = m->oar->data + *p;
        v = stream[0] + (stream[1] << 16);
        j->bit = 12;
        j->bits = stream;
        j->left = -1;
        t = v & 0xFFF;
        j->width[0] = v & 0xF;
        j->width[1] = (t >> 4) & 0xF;
        j->width[2] = t >> 8;
        motion_skip(j, frame);
        motion_diff(d, j->delta.vx, j->rot.vx);
        j->delta.vx = d;
        motion_diff(d, j->delta.vy, j->rot.vy);
        j->delta.vy = d;
        motion_diff(d, j->delta.vz, j->rot.vz);
        j->delta.vz = d;
    }
    return 0;
}

// A part's stream moved on by frames: whole keys skipped, the key reached read; when any was skipped, its
// deltas are the last skipped key's.
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
void motion_skip(motion_joint *j, int frames)
{
    unsigned short *p;
    unsigned short *pp;
    unsigned int v, b, mask;
    int bit, pbit, left, len, total, wrapped, w;

    wrapped = 0;
    bit = j->bit;
    left = j->left;
    p = j->bits;
    if (frames < left + 1) {
        j->left = left - frames;
        return;
    }
    frames = frames - 1 - left;
    total = j->width[0] + j->width[1] + j->width[2];
    for (;;) {
        v = (unsigned int)(p[0] + (p[1] << 16)) >> bit;
        b = v & 0xFF;
        len = v & 0xF;
        if (frames < len) {
            break;
        }
        frames -= len;
        pbit = bit;
        pp = p;
        wrapped = 1;
        bit = pbit + 8 + total;
        p = pp + (bit >> 4);
        bit &= 15;
    }
    bit += 8;
    if (bit & 16) {
        p++;
        bit &= 15;
    }
    j->length = len;
    j->curve = (b >> 4) & 0xF;
    j->left = j->length - frames - 1;
    w = j->width[0];
    j->scale = motion_scales[j->length];
    motion_get(v, mask, p, bit, w);
    j->delta.vx = v;
    w = j->width[1];
    motion_get(v, mask, p, bit, w);
    j->delta.vy = v;
    w = j->width[2];
    motion_get(v, mask, p, bit, w);
    j->delta.vz = v;
    j->bit = bit;
    j->bits = p;
    if (wrapped) {
        pp += pbit >> 4;
        pbit = (pbit & 15) + 8;
        if (pbit & 16) {
            pp++;
            pbit &= 15;
        }
        w = j->width[0];
        motion_get(v, mask, pp, pbit, w);
        j->delta.vx = v;
        w = j->width[1];
        motion_get(v, mask, pp, pbit, w);
        j->delta.vy = v;
        w = j->width[2];
        motion_get(v, mask, pp, pbit, w);
        j->delta.vz = v;
    }
}

// The waist: if the turn the other way round (x and z flipped by half a turn, y mirrored) is nearer the target on
// more axes, it is taken instead; -1 then.
int motion_waist(SVECTOR *cur, SVECTOR *target)
{
    SVECTOR a;
    SVECTOR b;
    int n;

    a = *cur;
    b = *target;
    n = 0;
    if (cur->vy > 0) {
        a.vy = (2048 - cur->vy) & 0xFFF;
    } else {
        a.vy = (-2048 - cur->vy) & 0xFFF;
    }
    if (cur->vx > 0) {
        a.vx = (cur->vx - 2048) & 0xFFF;
    } else {
        a.vx = (cur->vx + 2048) & 0xFFF;
    }
    if (cur->vz > 0) {
        a.vz = (cur->vz - 2048) & 0xFFF;
    } else {
        a.vz = (cur->vz + 2048) & 0xFFF;
    }
    motion_diff_vec(target, cur);
    motion_diff_vec(&b, &a);
    if (abs(target->vx) <= abs(b.vx)) {
        n++;
    } else {
        n--;
    }
    if (abs(target->vy) <= abs(b.vy)) {
        n++;
    } else {
        n--;
    }
    if (abs(target->vz) <= abs(b.vz)) {
        n++;
    } else {
        n--;
    }
    if (n < 0) {
        *cur = a;
        *target = b;
        return -1;
    }
    return 0;
}
