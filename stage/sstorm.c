// Snowstorm: while on, every few frames one sprite of snow (one of three textures, as wide as the box's longest side)
// set on the upwind side of a box about the player and carried across it by the wind.
#include "sdk.h"
#include "actor.h"
#include "message.h"
#include "geom.h"
#include "anime.h"
#include "camera.h"
#include "gamed.h"
#include "gcl.h"
#include "util.h"

typedef struct {
    actor head;
    int name;
    int map;
    SVECTOR min;                        // the box, about the player
    SVECTOR max;
    int every;                          // a sprite every this many frames
    int ot;
    int on;                             // "run" sets it, "stop" clears it
    int count;
    SVECTOR wind;                       // a step a frame
    anime_def def;
    long script[20];                    // the preset's script: sstorm_script with its repeat count set
    anime_part part;
} sstorm_work;

extern int GM_CurrentMap;
extern SVECTOR gamed_player_pos;
extern SVECTOR *gamed_wind;             // gamed.c's: a wind to use instead, if set; nothing sets it
// In each stage's data:
extern unsigned char sstorm_run[];      // "run"
extern unsigned char sstorm_stop[];     // "stop"
extern char sstorm_s_end[];             // "s-end\n"
extern char sstorm_s_start[];           // "s-start\n"
extern char sstorm_file[];              // "sstorm.c"
extern long sstorm_script[];            // the sprite's anime script
extern unsigned char sstorm_snow_ex1[]; // "snow_ex1"
extern unsigned char sstorm_snow_ex2[]; // "snow_ex2"
extern unsigned char sstorm_snow_ex3[]; // "snow_ex3"

void sstorm_act(sstorm_work *work);
void sstorm_die(sstorm_work *work);
int sstorm_which(unsigned short name, int n, unsigned short *codes);

// 'a' the box (two corners from the player), 'e' every how many frames and the depth offset (4, 2000), 'p' the wind:
// a turn in degrees on each axis and three times its speed.
void *sstorm_new(int name, int map)
{
    sstorm_work *work;
    unsigned char *p;
    SVECTOR v;
    SVECTOR rot;

    work = actor_new(5, sizeof(sstorm_work));
    if (!work) {
        return 0;
    }
    actor_set_routines(&work->head, (actor_routine)sstorm_act, (actor_routine)sstorm_die, sstorm_file);
    work->on = 1;
    work->every = 4;
    work->name = name;
    work->map = map;
    work->ot = 2000;
    if (GCL_GetOption('a')) {
        if ((p = parse_next())) {
            work->min.vx = parse_int(p);
        }
        if ((p = parse_next())) {
            work->min.vy = parse_int(p);
        }
        if ((p = parse_next())) {
            work->min.vz = parse_int(p);
        }
        if ((p = parse_next())) {
            work->max.vx = parse_int(p);
        }
        if ((p = parse_next())) {
            work->max.vy = parse_int(p);
        }
        if ((p = parse_next())) {
            work->max.vz = parse_int(p);
        }
    }
    if (GCL_GetOption('e')) {
        if ((p = parse_next())) {
            work->every = parse_int(p);
        }
        if ((p = parse_next())) {
            work->ot = parse_int(p);
        }
    }
    if (GCL_GetOption('p')) {
        if ((p = parse_next())) {
            rot.vx = (parse_int(p) << 12) / 360;
        }
        if ((p = parse_next())) {
            rot.vy = (parse_int(p) << 12) / 360;
        }
        if ((p = parse_next())) {
            rot.vz = (parse_int(p) << 12) / 360;
        }
        if ((p = parse_next())) {
            v.vx = 0;
            v.vy = 0;
            v.vz = 0;
            geom_place(&v, &rot);
            v.vz = parse_int(p) / 3;
            geom_transform(&v, &v, 1);
            work->wind.vx = v.vx;
            work->wind.vy = v.vy;
            work->wind.vz = v.vz;
        }
    }
    work->def.w = work->max.vx - work->min.vx;
    work->def.w = work->def.w > work->max.vy - work->min.vy ? work->def.w : work->max.vy - work->min.vy;
    work->def.w = work->def.w > work->max.vz - work->min.vz ? work->def.w : work->max.vz - work->min.vz;
    work->def.cols = 1;
    work->def.rows = 1;
    work->def.frames = 1;
    work->def.n = 1;
    work->def.abr = 3;
    *(short *)&work->def.shade = 255;
    work->def.parts = &work->part;
    work->def.scripts = (unsigned char *)work->script;
    work->def.ot_offset = work->ot;
    work->def.h = work->def.w;
    return work;
}

// A sprite starts a quarter of its size outside the box's face the wind blows from (on its strongest axis); while
// gamed_flags bit 0 is set the box is moved two thirds of its size along the camera's view.
void sstorm_act(sstorm_work *work)
{
    VECTOR pos;
    SVECTOR v;
    SVECTOR rot;
    unsigned short codes[2];
    int len;
    int t;
    unsigned char hi;
    unsigned char lo;

    GM_CurrentMap = work->map;
    work->count++;
    codes[0] = name_code(sstorm_run);
    codes[1] = name_code(sstorm_stop);
    switch (sstorm_which(work->name, 2, codes)) {
    case 0:
        work->on = 1;
        printf(sstorm_s_end);
        break;
    case 1:
        work->on = 0;
        printf(sstorm_s_start);
        break;
    }
    if (!work->on) {
        return;
    }
    if (work->count % work->every != 0) {
        return;
    }
    if (!gamed_wind) {
        work->part.step = work->wind;
    } else {
        work->part.step = *gamed_wind;
    }
    pos.vx = work->min.vx + (rand() & 0xFF) * (work->max.vx - work->min.vx) / 256;
    pos.vy = work->min.vy + (rand() & 0xFF) * (work->max.vy - work->min.vy) / 256;
    pos.vz = work->min.vz + (rand() & 0xFF) * (work->max.vz - work->min.vz) / 256;
    v = work->part.step;
    v.vx = abs(v.vx);
    v.vy = abs(v.vy);
    v.vz = abs(v.vz);
    if (v.vx > v.vy && v.vx > v.vz) {
        if (work->part.step.vx < 0) {
            pos.vx = work->max.vx + work->def.w / 4;
        } else {
            pos.vx = work->min.vx - work->def.w / 4;
        }
    } else if (v.vy > v.vx && v.vy > v.vz) {
        if (work->part.step.vy < 0) {
            pos.vy = work->max.vy + work->def.w / 4;
        } else {
            pos.vy = work->min.vy - work->def.w / 4;
        }
    } else {
        if (work->part.step.vz < 0) {
            pos.vz = work->max.vz + work->def.w / 4;
        } else {
            pos.vz = work->min.vz - work->def.w / 4;
        }
    }
    pos.vx += gamed_player_pos.vx;
    pos.vy += gamed_player_pos.vy;
    pos.vz += gamed_player_pos.vz;
    if (gamed_flags & 1) {
        v.vx = camera_final.v.target.vx - camera_final.v.eye.vx;
        v.vy = camera_final.v.target.vy - camera_final.v.eye.vy;
        v.vz = camera_final.v.target.vz - camera_final.v.eye.vz;
        len = SquareRoot0(v.vx * v.vx + v.vz * v.vz);
        rot.vx = -ratan2(v.vy, len);
        rot.vy = ratan2(v.vx, v.vz);
        rot.vz = 0;
        memset(&v, 0, sizeof(v));
        geom_place(&v, &rot);
        v.vz = (work->def.w * 2) / 3;
        geom_transform(&v, &v, 1);
        pos.vx += v.vx;
        pos.vy += v.vy;
        pos.vz += v.vz;
    }
    pos.vx = pos.vx <= 32000 ? pos.vx : 32000;
    pos.vx = pos.vx >= -32000 ? pos.vx : -32000;
    pos.vy = pos.vy <= 32000 ? pos.vy : 32000;
    pos.vy = pos.vy >= -32000 ? pos.vy : -32000;
    pos.vz = pos.vz <= 32000 ? pos.vz : 32000;
    pos.vz = pos.vz >= -32000 ? pos.vz : -32000;
    work->part.pos.vx = pos.vx;
    work->part.pos.vy = pos.vy;
    work->part.pos.vz = pos.vz;
    len = SquareRoot0(work->part.step.vx * work->part.step.vx + work->part.step.vy * work->part.step.vy +
                      work->part.step.vz * work->part.step.vz);
    memcpy(work->script, sstorm_script, 21);
    t = work->def.w / len + 1;
    hi = t >> 8;
    lo = t;
    ((unsigned short *)work->script)[4] = lo << 8 | hi;     // the script's numbers are big-endian
    switch (rand() % 3) {
    case 0:
        work->def.tex = name_code(sstorm_snow_ex1);
        break;
    case 1:
        work->def.tex = name_code(sstorm_snow_ex2);
        break;
    case 2:
        work->def.tex = name_code(sstorm_snow_ex3);
        break;
    }
    anime_new(0, 0, &work->def);
}

void sstorm_die(sstorm_work *work)
{
}

// Which of codes the messages to name brought last, or -1.
int sstorm_which(unsigned short name, int n, unsigned short *codes)
{
    message *msg;
    int count;
    int found;
    int i;

    found = -1;
    count = message_receive(name, &msg);
    for (; count > 0; count--) {
        for (i = 0; i < n; i++) {
            if (msg->data[0] == codes[i]) {
                found = i;
            }
        }
        msg++;
    }
    return found;
}
