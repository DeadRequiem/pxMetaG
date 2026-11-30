// A structure that falls apart (s11g, s11h; models 11h_o1 to 11h_o15): 13 pieces fall after their delays, the
// first swinging down in three bounces, and 16 bits are flung from 6 spots. "kowarero" (EUC-JP) or "crash" steps it.
#include "sdk.h"
#include "actor.h"
#include "mem.h"
#include "dg.h"
#include "object.h"
#include "target.h"
#include "control.h"
#include "map.h"
#include "geom.h"
#include "sound.h"
#include "gamed.h"
#include "gcl.h"
#include "util.h"
#include "stageobj.h"

// 268 bytes.
typedef struct {
    gm_object_full obj;
    SVECTOR pos;                        // pad 1 once counted as gone
    SVECTOR rot;
    SVECTOR step;
    SVECTOR turn;
    int timer;                          // frames before it falls
    int state;                          // 0 waiting, 1 falling, 2 gone (the first: 1 to 3 swinging, 4 down)
} s11_objs_part;

// 348 bytes.
typedef struct {
    gm_object_full obj;
    SVECTOR pos;                        // pad 1 once counted as gone
    SVECTOR rot;
    SVECTOR step;
    SVECTOR turn;
    int timer;                          // frames before it is flung
    VECTOR scale;                       // 512 to 1535 on each axis
    MATRIX light[2];
    int state;                          // 0 waiting, 1 flying, 2 gone
} s11_objs_bit;

// 9648 bytes.
typedef struct {
    actor head;
    int map;
    int name;
    s11_objs_part parts[15];            // 0 shown before state 2, 1 from it; 2 to 14 the pieces
    s11_objs_bit bits[16];
    int start;                          // 's', 1 without
    int state;                          // 0 standing, 1 falling apart, 2 broken (shown so at once, then 3), 3 still
    int n_parts;                        // pieces down or gone
    int n_bits;                         // bits gone
    int timer;                          // frames of state 1, up to 30
} s11_objs_work;

extern int GM_CurrentMap;
extern SVECTOR zero_vector;
extern SVECTOR s11_objs_pos[15];        // each part's
extern SVECTOR s11_objs_spots[6];       // where the bits start
extern SVECTOR s11_objs_rot[15];        // each part's (all 0)
extern unsigned char s11_objs_break[];  // "kowarero" (EUC-JP)
extern unsigned char s11_objs_crash[];  // "crash"
extern unsigned char s11_objs_o1[];     // "11h_o1"
extern unsigned char s11_objs_o2[];     // "11h_o2"
extern unsigned char s11_objs_o3[];     // "11h_o3"
extern unsigned char s11_objs_o4[];     // "11h_o4"
extern unsigned char s11_objs_o5[];     // "11h_o5"
extern unsigned char s11_objs_o6[];     // "11h_o6"
extern unsigned char s11_objs_o7[];     // "11h_o7"
extern unsigned char s11_objs_o8[];     // "11h_o8"
extern unsigned char s11_objs_o9[];     // "11h_o9"
extern unsigned char s11_objs_o10[];    // "11h_o10"
extern unsigned char s11_objs_o11[];    // "11h_o11"
extern unsigned char s11_objs_o12[];    // "11h_o12"
extern unsigned char s11_objs_o13[];    // "11h_o13"
extern unsigned char s11_objs_o14[];    // "11h_o14"
extern unsigned char s11_objs_o15[];    // "11h_o15"
extern char s11_objs_file[];            // "s11_objs.c"

// A plain object (no motion) of model, in the maps in use.
void s11_objs_object(gm_object_full *obj, int model, int flags)
{
    mem_clear((char *)obj, sizeof(gm_object_full));
    obj->head.flags = flags;
    obj->head.map = GM_CurrentMap;
    obj->head.objs = stageobj_new(model, map_from_bits(GM_CurrentMap)->lights);
}

// Which of the n codes the messages to name brought last, or -1.
int s11_objs_message_which(unsigned short name, int n, unsigned short *codes)
{
    message *msg;
    int count;
    int found;
    int code;
    int i;

    count = message_receive(name, &msg);
    found = -1;
    for (; count > 0; count--, msg++) {
        code = msg->data[0];
        for (i = 0; i < n; i++) {
            if (code == codes[i]) {
                found = i;
            }
        }
    }
    return found;
}

void s11_objs_act(s11_objs_work *work)
{
    SVECTOR rot;
    SVECTOR v;
    unsigned short codes[2];
    target t;
    SVECTOR size;
    s11_objs_part *p;
    s11_objs_bit *b;
    int msg;
    int i;

    GM_CurrentMap = work->map;
    if (work->state < 3) {
        codes[0] = name_code(s11_objs_break);
        codes[1] = name_code(s11_objs_crash);
        msg = s11_objs_message_which(work->name, 2, codes);
        if (msg < 2) {
            if (msg >= 0) {
                work->state++;
            }
        }
        // In its first 30 frames of falling, a player under it puts away items 1, 5, 6 and 12 (var_link[15]) and
        // weapons 4 and 9 (var_link[14]), is pushed out, and is hit once.
        if (work->state == 1 && work->timer < 30) {
            if (gamed_player_control->pos.vx >= -1874 && gamed_player_control->pos.vx < 3000 &&
                gamed_player_control->pos.vz >= 1251 && gamed_player_control->pos.vz < 3125) {
                if (var_link[15] == 1 || var_link[15] == 12 || var_link[15] == 5 || var_link[15] == 6) {
                    var_link[15] = -1;
                }
                if (var_link[14] == 9 || var_link[14] == 4) {
                    var_link[14] = -1;
                }
                if (gamed_player_control->pos.vx >= 1876) {
                    gamed_player_control->pos.vx = 3000;
                } else if (gamed_player_control->pos.vz < 2188) {
                    gamed_player_control->pos.vz = 1250;
                } else {
                    gamed_player_control->pos.vz = 3125;
                }
                if (work->timer == 0) {
                    size.vx = 100;
                    size.vy = 100;
                    size.vz = 100;
                    target_set(&t, 4, 2, &size);
                    target_set_weapon(&t, 1, 2, 256, 0, &zero_vector);
                    GM_MoveTarget(&t, &gamed_player_control->pos);
                    target_damage(&t);
                }
            }
            work->timer++;
        }
        if (work->state == 2) {
            work->parts[0].obj.head.objs->flags |= 0x80;
            work->parts[1].obj.head.objs->flags &= ~0x80;
            for (p = &work->parts[3], i = 0; i < 12; i++, p++) {
                p->obj.head.objs->flags |= 0x80;
            }
            for (b = work->bits, i = 0; i < 16; i++, b++) {
                b->obj.head.objs->flags |= 0x80;
            }
            work->state = 3;
        } else {
            work->parts[0].obj.head.objs->flags &= ~0x80;
            work->parts[1].obj.head.objs->flags |= 0x80;
        }
        if (work->state == 1 && (work->n_parts != 13 || work->n_bits != 16)) {
            p = &work->parts[2];
            v.vx = 0;
            v.vz = 0;
            rot.vz = 0;
            for (i = 0; i < 13; i++, p++) {
                if (i != 0) {
                    switch (p->state) {
                    case 0:
                        if (p->timer-- < 0) {
                            p->state = 1;
                            v.vy = rand_below(128) + 200;
                            rot.vx = rand_around(256);
                            rot.vy = rand_below(4096);
                            geom_place(&zero_vector, &rot);
                            geom_transform(&v, &p->step, 1);
                            p->turn.vx = rand_around(16);
                            p->turn.vy = rand_around(16);
                            p->turn.vz = rand_around(16);
                        }
                        break;
                    case 1:
                        vec_add(&p->rot, &p->turn, &p->rot);
                        vec_add(&p->pos, &p->step, &p->pos);
                        p->step.vy -= 15;
                        if (p->pos.vy < -15000) {
                            p->state = 2;
                            p->obj.head.objs->flags |= 0x80;
                        }
                        break;
                    case 2:
                        if (!p->pos.pad) {
                            work->n_parts++;
                            p->pos.pad = 1;
                        }
                        p->obj.head.objs->flags |= 0x80;
                        break;
                    }
                } else {
                    switch (p->state) {
                    case 0:
                        if (p->timer-- < 0) {
                            p->state = 1;
                            p->step = zero_vector;
                            p->turn.vx = -2;
                            p->turn.vy = -4;
                            p->turn.vz = -8;
                        }
                        break;
                    case 1:
                        p->turn.vz -= 3;
                        vec_add(&p->rot, &p->turn, &p->rot);
                        if (p->rot.vz < -455) {
                            sound_play_with(0, 63, 195);
                            p->state = 2;
                            p->rot.vx = -114;
                            p->rot.vy = -228;
                            p->rot.vz = -455;
                            p->turn.vx = 0;
                            p->turn.vy = 0;
                            p->turn.vz = 40;
                        }
                        break;
                    case 2:
                        p->turn.vz -= 3;
                        vec_add(&p->rot, &p->turn, &p->rot);
                        if (p->rot.vz < -455) {
                            sound_play_with(0, 32, 195);
                            p->state = 3;
                            p->rot.vx = -114;
                            p->rot.vy = -228;
                            p->rot.vz = -455;
                            p->turn.vx = 0;
                            p->turn.vy = 0;
                            p->turn.vz = 20;
                        }
                        break;
                    case 3:
                        p->turn.vz -= 3;
                        vec_add(&p->rot, &p->turn, &p->rot);
                        if (p->rot.vz < -455) {
                            sound_play_with(0, 16, 195);
                            p->state = 4;
                            p->rot.vx = -114;
                            p->rot.vy = -228;
                            p->rot.vz = -455;
                        }
                        break;
                    case 4:
                        if (!p->pos.pad) {
                            work->n_parts++;
                            p->pos.pad = 1;
                        }
                        p->obj.head.objs->flags &= ~0x80;
                        break;
                    }
                }
                geom_place(&p->pos, &p->rot);
                object_act(&p->obj.head);
            }
            b = work->bits;
            for (i = 0; i < 16; i++, b++) {
                switch (b->state) {
                case 0:
                    if (b->timer-- < 0) {
                        b->obj.head.objs->flags &= ~0x80;
                        b->state = 1;
                        v.vy = rand_below(128) + 300;
                        rot.vx = rand_around(256) + 256;
                        rot.vy = rand_below(4096);
                        geom_place(&zero_vector, &rot);
                        geom_transform(&v, &b->step, 1);
                        b->turn.vx = rand_around(128);
                        b->turn.vy = rand_around(128);
                        b->turn.vz = rand_around(128);
                    }
                    break;
                case 1:
                    vec_add(&b->rot, &b->turn, &b->rot);
                    vec_add(&b->pos, &b->step, &b->pos);
                    b->step.vy -= 15;
                    if (b->pos.vy < -15000) {
                        b->state = 2;
                        b->obj.head.objs->flags |= 0x80;
                    }
                    break;
                case 2:
                    if (!b->pos.pad) {
                        work->n_bits++;
                        b->pos.pad = 1;
                    }
                    b->obj.head.objs->flags |= 0x80;
                    break;
                }
                geom_place(&b->pos, &b->rot);
                object_act(&b->obj.head);
                ScaleMatrix(&b->obj.head.objs->world, &b->scale);
            }
        }
    }
}

void s11_objs_setup(s11_objs_work *work)
{
    int names[16];
    int delays[16];
    SVECTOR *pos;
    SVECTOR *rot;
    s11_objs_part *p;
    s11_objs_bit *b;
    int i;

    names[0] = name_code(s11_objs_o1);
    names[1] = name_code(s11_objs_o2);
    names[2] = name_code(s11_objs_o3);
    names[3] = name_code(s11_objs_o4);
    names[4] = name_code(s11_objs_o5);
    names[5] = name_code(s11_objs_o6);
    names[6] = name_code(s11_objs_o7);
    names[7] = name_code(s11_objs_o8);
    names[8] = name_code(s11_objs_o9);
    names[9] = name_code(s11_objs_o10);
    names[10] = name_code(s11_objs_o11);
    names[11] = name_code(s11_objs_o12);
    names[12] = name_code(s11_objs_o13);
    names[13] = name_code(s11_objs_o14);
    names[14] = name_code(s11_objs_o15);
    delays[12] = 2;
    delays[5] = 5;
    delays[4] = 8;
    delays[13] = 10;
    delays[6] = 13;
    delays[10] = 17;
    delays[8] = 20;
    delays[3] = 23;
    delays[7] = 27;
    delays[9] = 31;
    delays[14] = 35;
    delays[2] = 35;
    delays[11] = 0;
    delays[0] = -1;
    delays[1] = -1;
    p = work->parts;
    pos = s11_objs_pos;
    rot = s11_objs_rot;
    for (i = 0; i < 15; i++, p++, pos++, rot++) {
        p->pos = *pos;
        p->pos.pad = 0;
        p->rot = *rot;
        if (i == 2 && work->state >= 2) {
            p->rot.vx = -114;
            p->rot.vy = -228;
            p->rot.vz = -455;
        }
        geom_place(&p->pos, &p->rot);
        s11_objs_object(&p->obj, names[i], 71);
        object_act(&p->obj.head);
        p->timer = delays[i];
        p->state = 0;
    }
    // pos goes on past the parts' 15 into s11_objs_rot; the 16th bit's rotation is read past that table's 15 and its
    // delay is never set.
    b = work->bits;
    rot = s11_objs_rot;
    for (i = 0; i < 16; i++, b++, pos++, rot++) {
        b->pos.pad = 0;
        b->pos = s11_objs_spots[rand_below(4096) % 6];
        b->rot = *rot;
        geom_place(pos, rot);
        GM_InitObject(&b->obj, names[rand_below(4096) % 7 + 2], 71, 0);
        GM_ConfigObjectLight(&b->obj.head, b->light);
        b->obj.head.objs->flags |= 0x80;
        object_act(&b->obj.head);
        b->timer = delays[i];
        b->state = 0;
        b->scale.vx = rand_below(1024) + 512;
        b->scale.vy = rand_below(1024) + 512;
        b->scale.vz = rand_below(1024) + 512;
    }
}

void s11_objs_die(s11_objs_work *work)
{
    s11_objs_part *p;
    s11_objs_bit *b;
    int i;

    for (p = work->parts, i = 0; i < 15; i++, p++) {
        GM_FreeObject(&p->obj.head);
    }
    for (b = work->bits, i = 0; i < 16; i++, b++) {
        GM_FreeObject(&b->obj.head);
    }
}

int s11_objs_init(s11_objs_work *work, int map)
{
    unsigned char *opt;
    s11_objs_part *p;
    s11_objs_bit *b;
    int i;

    opt = GCL_GetOption('s');
    if (opt) {
        work->start = parse_int(opt);
    } else {
        work->start = 1;
    }
    work->n_parts = 0;
    work->n_bits = 0;
    work->map = map;
    GM_CurrentMap = map;
    work->state = work->start;
    s11_objs_setup(work);
    if (work->state >= 2) {
        for (p = &work->parts[3], i = 0; i < 13; i++, p++) {
            p->obj.head.objs->flags |= 0x80;
        }
        for (b = work->bits, i = 0; i < 16; i++, b++) {
            b->obj.head.objs->flags |= 0x80;
        }
    }
    work->timer = 0;
    return 0;
}

void *s11_objs_new(int name, int map)
{
    s11_objs_work *work;

    work = actor_new(5, sizeof(s11_objs_work));
    if (work) {
        work->name = name;
        actor_set_routines(&work->head, (actor_routine)s11_objs_act, (actor_routine)s11_objs_die, s11_objs_file);
        if (s11_objs_init(work, map) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}
