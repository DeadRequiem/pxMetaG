// Sparks on a wall: while on ("hajime" and "yame", Japanese for begin and stop; off at first), each frame a point at
// random on the wall; now and then an arc of plasma from it to another, a spark2 there, or a puff of smoke.
#include "sdk.h"
#include "actor.h"
#include "message.h"
#include "gcl.h"
#include "sound.h"
#include "util.h"
#include "smokeset.h"

typedef struct {
    actor head;
    int map;
    int name;
    SVECTOR min;                        // the wall's two bottom ends
    SVECTOR max;
    int height;
    int on;
} wall_spa_work;

extern int GM_CurrentMap;
// In each stage's data:
extern unsigned char wall_spa_hajime[]; // "hajime" in hiragana (EUC-JP)
extern unsigned char wall_spa_yame[];   // "yame" in hiragana (EUC-JP)
extern char wall_spa_file[];            // "wall_spa.c"

// In plasma.c:
void *plasma_new_points_turned(SVECTOR *from, SVECTOR *to, int turn, int width);

// The script's next vectors into out, while there are any; how many.
int wall_spa_parse_vectors(unsigned char *opt, SVECTOR *out)
{
    unsigned char *p;
    int n;

    n = 0;
    while ((p = parse_next())) {
        parse_vector(p, (short *)out);
        out++;
        n++;
    }
    return n;
}

// Which of the n codes the messages to name brought last, or -1.
int wall_spa_message_which(unsigned short name, int n, unsigned short *codes)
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
// In spark2.c:
void *spark2_new(MATRIX *m);

// m turned at random and placed at a point on the wall (along the bottom, then up to the height); 1 in 32 an arc of
// plasma from there to another such point (sound 179).
void wall_spa_point(wall_spa_work *work, MATRIX *m)
{
    SVECTOR rot;
    SVECTOR from;
    SVECTOR to;
    int r;

    rot.vx = rand_below(2048);
    rot.vy = rand_below(4096);
    rot.vz = 0;
    RotMatrixYXZ_gte(&rot, m);
    r = rand_below(256);
    from.vx = m->t[0] = work->min.vx + ((work->max.vx - work->min.vx) * r >> 8);
    from.vy = m->t[1] = work->min.vy + (work->height * rand_below(256) >> 8);
    from.vz = m->t[2] = work->min.vz + ((work->max.vz - work->min.vz) * r >> 8);
    if (rand_below(32) == 0) {
        r = rand_below(256);
        to.vx = work->min.vx + ((work->max.vx - work->min.vx) * r >> 8);
        to.vy = work->min.vy + (work->height * rand_below(256) >> 8);
        to.vz = work->min.vz + ((work->max.vz - work->min.vz) * r >> 8);
        plasma_new_points_turned(&from, &to, rot.vy, 0);
        sound_play_at(&from, 179);
    }
}

// 1 in 64 a spark2 at the point, a quarter size or a little more; 1 in 8 a puff rising 10 a frame.
void wall_spa_act(wall_spa_work *work)
{
    MATRIX m;
    VECTOR scale;
    SVECTOR pos;
    SVECTOR step;
    unsigned short codes[2];
    int s;

    GM_CurrentMap = work->map;
    codes[0] = name_code(wall_spa_hajime);
    codes[1] = name_code(wall_spa_yame);
    switch (wall_spa_message_which(work->name, 2, codes)) {
    case 0:
        work->on = 1;
        break;
    case 1:
        work->on = 0;
        break;
    }
    if (work->on) {
        wall_spa_point(work, &m);
        if (rand_below(64) == 0) {
            s = rand_below(256) + 1024;
            scale.vx = scale.vy = scale.vz = s;
            ScaleMatrix(&m, &scale);
            spark2_new(&m);
        }
        if (rand_below(8) == 0) {
            pos.vx = m.t[0];
            pos.vy = m.t[1];
            pos.vz = m.t[2];
            step.vx = 0;
            step.vy = 10;
            step.vz = 0;
            smokeset_puff(&pos, &step, 1, 0);
        }
    }
}

void wall_spa_die(wall_spa_work *work)
{
}

// 'b' the two ends (needed), 'h' the height (0 without).
int wall_spa_init(wall_spa_work *work, int name, int map)
{
    unsigned char *opt;

    work->on = 0;
    work->name = name;
    work->map = map;
    GM_CurrentMap = map;
    opt = GCL_GetOption('b');
    if (!opt) {
        return -1;
    }
    wall_spa_parse_vectors(opt, &work->min);
    opt = GCL_GetOption('h');
    if (opt) {
        work->height = parse_int(opt);
    } else {
        work->height = 0;
    }
    return 0;
}

void *wall_spa_new(int name, int map)
{
    wall_spa_work *work;

    work = actor_new(4, sizeof(wall_spa_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)wall_spa_act, (actor_routine)wall_spa_die, wall_spa_file);
        if (wall_spa_init(work, name, map) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}
