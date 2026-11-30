// A sliding door (0x80071064-0x800722D4): one or more leaves that slide open on an open message and back on a close
// message, with walls that move with them; a door between two maps adds and removes them.

#include "sdk.h"
#include "actor.h"
#include "control.h"
#include "object.h"
#include "dg.h"
#include "geom.h"
#include "gamed.h"
#include "gcl.h"
#include "hzd.h"
#include "map.h"
#include "mem.h"
#include "message.h"
#include "sound.h"
#include "util.h"
#include "error.h"
#include "approach.h"
#include "rmissile.h"

// Message codes: 3538 open, 0xD5CC close, 6826 open again (cancel a close); 8650 is the player's name, 20654 the
// Nikita missile's.

typedef struct {
    hzd_rec walls[3];                   // front, back, side (the last two only with a depth)
    SVECTOR off;                        // how far its walls have been moved
} door_leaf;

typedef struct {
    actor head;
    control ctrl;
    gm_object obj;
    SVECTOR movs[4];                    // the object's part moves; vx is a leaf's slide
    short map;
    unsigned char state;                // 0 still, 1 closing, 2 opening, 3 moving at the start, 4 open and
                                        // waiting to close, 5 to start open
    unsigned char nikita;               // held open while the Nikita missile flies
    unsigned char n;                    // leaves
    unsigned char by_snake;             // opened by the player
    short width;                        // how far a leaf slides
    short speed;
    short depth;                        // of the walls; negative, none
    short height;                       // of the walls
    short wait;                         // frames before closing
    short opener;                       // who opened it last
    short count;                        // opens less closes
    short split;                        // 1 or 2: between maps[0] and [1], split across z or x; -1 in both maps
    unsigned short side_map;            // the map on the side of the last message's sender
    unsigned short maps[2];
    short ot_bias;
    unsigned char se_move;
    unsigned char se_stop;
    int proc;                           // run when it has opened or closed
    door_leaf leaves[1];                // n of them
} door_work;

extern int gamed_over_state;
extern int map_shown;

int door_snake_map = 0;

// Message 0xF9AD to address with a map id.
void door_send(int address, int map)
{
    message m;

    m.data[0] = 0xF9AD;
    m.address = address;
    m.data[1] = map;
    m.n = 2;
    message_send(&m);
}

// The proc, with the open or close code, the opener and side_map.
void door_exec_proc(door_work *work)
{
    script_args args;
    int values[3];

    if (work->proc >= 0) {
        values[0] = (work->state == 2) ? 3538 : 0xD5CC;
        values[1] = work->opener;
        values[2] = work->side_map;
        args.argc = 3;
        args.argv = values;
        GCL_ExecProc(work->proc, &args);
    }
}

void door_open(door_work *work)
{
    SVECTOR *pos;

    fprintf(1, " open!! \n");
    pos = &work->ctrl.pos;
    if ((map_shown & work->map) && work->state != 4 && work->se_move && !work->movs[0].vx) {
        sound_play_at(pos, work->se_move);
    }
    work->state = 2;
}

void door_close(door_work *work)
{
    SVECTOR *pos;

    fprintf(1, " close!! \n");
    pos = &work->ctrl.pos;
    work->state = 1;
    if ((map_shown & work->map) && work->se_move) {
        sound_play_at(pos, work->se_move);
    }
    work->nikita = 0;
}

// Closes first: a sender with a place (data[2]) is told the map on its side; senders 1 to 63 count for nothing. When
// the opens are used up it waits data[3] frames (3 for a shorter message) and closes. Then the opens.
int door_messages(door_work *work)
{
    control *ctrl;
    message *m;
    int n, who, side, code, z, open, close;
    unsigned short addr;

    n = (signed char)(work->ctrl.n_messages = message_receive(work->ctrl.name, &work->ctrl.messages));
    ctrl = &work->ctrl;
    open = 3538;
    close = 0xD5CC;
    for (m = work->ctrl.messages; n > 0; n--, m++) {
        code = m->data[0];
        if (code != close) {
            continue;
        }
        fprintf(3, "door:close %d\n", work->count);
        if (m->n >= 3) {
            if (work->split > 0) {
                addr = m->data[1];
                z = (short)m->data[2];
                switch (work->split) {
                case 1:
                    side = !(z < work->ctrl.pos.vz);
                    break;
                case 2:
                    side = !(z < work->ctrl.pos.vx);
                    break;
                default:
                    side = 0;
                    assertion_failed("door.c", 209);
                    break;
                }
                door_send(addr, work->side_map = work->maps[side]);
            }
            if (m->data[1] != 0 && m->data[1] < 64) {
                continue;
            }
        }
        if (--work->count <= 0) {
            if ((work->state || work->movs[0].vx) && !gamed_over_state) {
                if (m->n < 2) {
                    work->wait = 3;
                } else {
                    work->wait = m->data[3];
                }
                work->state = 4;
            }
        } else {
            fprintf(3, "cancel\n");
        }
    }
    n = (signed char)ctrl->n_messages;
    for (m = ctrl->messages; n > 0; n--, m++) {
        who = m->data[1];
        code = m->data[0];
        if ((unsigned)(who - 1) < 63) {
            continue;
        }
        if (code == open && who == 20654) {
            code = 6826;
        }
        if (code == open) {
            fprintf(3, "door:open %d\n", work->count);
            if (++work->count > 0) {
                door_open(work);
                work->side_map = map_from_bits(map_shown)->id;
                if (m->n >= 2 && work->split > 0) {
                    work->opener = who;
                    if ((short)who == 8650 || (map_shown & work->map)) {
                        map_add(work->maps[0]);
                        map_add(work->maps[1]);
                    }
                    if (work->opener == 8650) {
                        printf("Snake Door %X\n", work->map);
                        door_snake_map = work->map;
                        work->by_snake = 1;
                    }
                }
                door_exec_proc(work);
            }
        } else if (code == 6826) {
            if (++work->count > 0) {
                fprintf(3, "door:opencancel %d\n", work->count);
                if (work->state) {
                    door_open(work);
                }
                if (m->data[1] == 8650) {
                    printf("Snake Door %X\n", work->map);
                    door_snake_map = work->map;
                    work->by_snake = 1;
                }
                if (who == 20654) {
                    work->nikita = 1;
                }
            }
        }
    }
    if (work->count < 0) {
        work->count = 0;
    }
    return 0;
}

// Each leaf's walls follow its slide, every other leaf the other way.
void door_move_walls(door_work *work, int slide)
{
    SVECTOR v;
    door_leaf *leaf;
    hzd_rec *rec;
    int i, j, dx, dz;

    if (work->depth < 0) {
        return;
    }
    vec_from_dir((work->ctrl.rot.vy + 1024) & 0xFFF, slide, &v);
    for (i = 0; i < work->n; i++) {
        leaf = &work->leaves[i];
        rec = leaf->walls;
        dx = -leaf->off.vx + v.vx;
        dz = -leaf->off.vz + v.vz;
        leaf->off = v;
        for (j = 0; j < 3; j++) {
            rec->x0 += dx;
            rec->z0 += dz;
            rec->x1 += dx;
            rec->z1 += dz;
            rec++;
        }
        v.vx = -v.vx;
        v.vz = -v.vz;
    }
}

// The player within r (at least 250) and 50 on x and z, and up to 2500 above.
int door_player_near(SVECTOR *pos, int r)
{
    control *p;
    int d;

    if (r < 250) {
        r = 250;
    }
    r += 50;
    p = gamed_player_control;
    if (!p) {
        return 0;
    }
    d = p->pos.vx - pos->vx;
    if (d < -r || d > r) {
        return 0;
    }
    d = p->pos.vz - pos->vz;
    if (d < -r || d > r) {
        return 0;
    }
    d = p->pos.vy - pos->vy;
    return (unsigned)d < 2501;
}

// Closing with the player near, it heads back for width - 2, so it neither shuts on the player nor counts as open.
// Shut, a door between maps drops the maps of the pair that the player's door (door_snake_map) does not have, or
// that the player is not in.
void door_act(door_work *work)
{
    control *ctrl;
    SVECTOR *movs;
    dg_obj *objs;
    int width, target, slide, off, i, j, k, t;
    map_record *map;
    unsigned short id;

    if (!door_messages(work)) {
        if (work->state == 4 && (!work->nikita || !rmissile.on)) {
            if (--work->wait < 0) {
                if (door_player_near(&work->ctrl.pos, work->depth)) {
                    work->wait = 30;
                } else {
                    door_close(work);
                }
            }
        }
        if (work->state == 0 || work->state == 4) {
            return;
        }
    }
    ctrl = &work->ctrl;
    GM_ActControl(ctrl);
    GM_CurrentMap = work->map;
    object_act(&work->obj);
    width = work->width;
    target = (work->state == 2) ? width : 0;
    movs = work->movs;
    if (work->state == 5) {
        target = width;
        work->state = 3;
    }
    if (work->state == 1 && door_player_near(&ctrl->pos, work->depth)) {
        target = width - 2;
    }
    slide = approach_step(movs->vx, target, work->speed);
    if (slide == work->width || slide == 0) {
        if (work->state != 3) {
            if (movs->vx != slide && (map_shown & work->map) && work->se_stop) {
                sound_play_at(&work->ctrl.pos, work->se_stop);
            }
            if (work->state == 1) {
                if (work->split > 0) {
                    if (door_snake_map && (!work->by_snake || door_snake_map != work->map)) {
                        printf("close door %X\n", door_snake_map);
                        for (i = 0; i < 2; i++) {
                            map = map_find(work->maps[i]);
                            if (!(map->bits & door_snake_map)) {
                                map_del(map->id);
                            }
                        }
                    } else {
                        printf("CLOSE door %X\n", door_snake_map);
                        id = gamed_player_control->map->id;
                        for (k = 0; k < 2; k++) {
                            if (work->maps[k] != id) {
                                map_del(work->maps[k]);
                            }
                        }
                    }
                }
                if (work->by_snake && door_snake_map == work->map) {
                    door_snake_map = 0;
                }
                work->by_snake = 0;
                door_exec_proc(work);
            }
        }
        work->state = 0;
    }
    door_move_walls(work, slide);
    if (slide < width / 8) {
        off = -work->ot_bias;
    } else {
        off = -1000 - work->ot_bias;
    }
    objs = work->obj.objs;
    if (objs->n_parts < work->n * 2) {
        for (j = 0; j < work->n; j++) {
            movs[j].vx = slide;
            slide = -slide;
            objs->parts[j].ot_offset = off;
        }
    } else {
        t = width - slide;
        for (j = 0; j < work->n * 2; j += 2) {
            movs[j].vx = slide;
            slide = -slide;
            objs->parts[j].ot_offset = off;
            objs->parts[j + 1].ot_offset = -work->ot_bias - t * 2;
        }
    }
}

void door_die(door_work *work)
{
    int unused[2];

    control_free(&work->ctrl);
    GM_FreeObject(&work->obj);
}

// A wall from a to b, a's height and h tall.
void door_wall(hzd_rec *rec, SVECTOR *a, SVECTOR *b, int h)
{
    rec->x0 = a->vx;
    rec->z0 = a->vz;
    rec->x1 = b->vx;
    rec->z1 = b->vz;
    rec->y0 = rec->y1 = a->vy;
    rec->h0 = rec->h1 = h;
    hzd_order_wall(rec, rec);
}

// A leaf w wide and depth deep, through the matrix set up (geom_place): its walls go in its map's collision, or in
// both maps' for a door with a pair.
void door_init_leaf(door_work *work, door_leaf *leaf, int depth, int w, int flags)
{
    SVECTOR p[4];
    hzd_handler *hzds[2];
    hzd_handler **hp;
    hzd_rec *rec;
    int i, n, z, height;

    flags |= 0x8000;
    mem_clear((char *)p, 32);
    z = -depth / 2;
    for (i = 0; i < 4; i += 2) {
        p[i].vz = z;
        p[i + 1].vz = z;
        z += depth;
        p[i + 1].vx = w;
    }
    geom_transform(p, p, 4);
    if (work->split == 0) {
        n = 1;
        hzds[0] = work->ctrl.map->hzd;
    } else {
        n = 2;
        for (i = 0; i < n; i++) {
            hzds[i] = map_find(work->maps[i])->hzd;
        }
    }
    height = work->height;
    hp = hzds;
    for (i = 0; i < n; i++) {
        door_wall(&leaf->walls[0], &p[0], &p[1], height);
        hzd_add_wall(*hp, &leaf->walls[0], flags);
        rec = &leaf->walls[1];
        if (depth > 0) {
            door_wall(rec, &p[2], &p[3], height);
            hzd_add_wall(*hp, rec, flags);
            rec = &leaf->walls[2];
            door_wall(rec, &p[0], &p[2], height);
            hzd_add_wall(*hp, rec, flags);
        }
        hp++;
    }
}

// Every other leaf the other way.
void door_init_walls(door_work *work, int flags)
{
    int i, w;

    geom_place(&work->ctrl.pos, &work->ctrl.rot);
    w = work->width;
    for (i = 0; i < work->n; i++) {
        mem_clear((char *)&work->leaves[i].off, 8);
        door_init_leaf(work, &work->leaves[i], work->depth, w, flags);
        w = -w;
    }
}

int door_option(int c, int def)
{
    if (GCL_GetOption(c)) {
        return parse_next_int();
    }
    return def;
}

// Options: p and d its place and turn, m the model (needed), w width (1000), s speed (100), u ot_bias, h depth, f the
// proc, v height (2500), a the walls' flags (16), c one leaf placed by its middle, g split and the two maps, e the
// two sounds, o open from the start.
int door_init(door_work *work, int name, int map)
{
    SVECTOR v;
    control *ctrl;
    unsigned char *opt;
    unsigned char *pos;
    unsigned char *dir;
    dg_kmd *model;
    int flags, c;

    ctrl = &work->ctrl;
    if (InitControl(ctrl, name, map) < 0) {
        return -1;
    }
    work->map = map;
    pos = GCL_GetOption('p');
    dir = GCL_GetOption('d');
    GM_ConfigControlString(ctrl, pos, dir);
    GM_ConfigControlHazard(ctrl, -1, -1, -1);
    ctrl->skip |= 2;
    opt = GCL_GetOption('m');
    if (!opt) {
        assertion_failed("door.c", 748);
    }
    object_init(&work->obj, parse_int(opt), 23, 0);
    GM_ConfigObjectSlide(&work->obj);
    geom_place(&ctrl->pos, &work->ctrl.rot);
    geom_read_matrix(&work->obj.objs->world);
    map_reshade_obj(work->obj.objs);
    model = (dg_kmd *)work->obj.objs->model;
    if (!model) {
        assertion_failed("door.c", 763);
    }
    work->width = model->parts[0].pos[0];
    work->width = door_option('w', 1000);
    work->speed = door_option('s', 100);
    work->ot_bias = door_option('u', 0);
    work->depth = door_option('h', 0);
    work->proc = door_option('f', -1);
    work->height = door_option('v', 2500);
    flags = door_option('a', 16);
    c = GCL_GetOption('c') != 0;
    if (GCL_GetOption('g')) {
        work->split = parse_next_int();
        if (!work->split) {
            work->split = -1;
        }
        work->maps[0] = parse_next_int();
        work->maps[1] = parse_next_int();
    } else {
        work->split = 0;
    }
    if (GCL_GetOption('e')) {
        work->se_move = parse_next_int();
        work->se_stop = parse_next_int();
    }
    if (work->n == 1 && c == 1) {
        vec_from_dir((work->ctrl.rot.vy + 3072) & 0xFFF, work->width / 2, &v);
        work->ctrl.pos.vx += v.vx;
        work->ctrl.pos.vz += v.vz;
    }
    work->count = 0;
    if (GCL_GetOption('o')) {
        work->state = 5;
        work->count = 1;
        work->movs[0].vx = work->width;
    } else {
        work->state = 3;
    }
    if (work->depth >= 0) {
        door_init_walls(work, flags);
    }
    return 0;
}

// Level 5; option t the number of leaves (1). Chara 0xB997 of chara_table.
void *door_new(int name, int map, unsigned char *args, int x)
{
    door_work *work;
    int n;

    if (GCL_GetOption('t')) {
        n = parse_int(parse_next());
    } else {
        n = 1;
    }
    work = actor_new(5, sizeof(door_work) + (n - 1) * sizeof(door_leaf));
    door_snake_map = 0;
    if (work) {
        actor_set_routines(&work->head, (actor_routine)door_act, (actor_routine)door_die, "door.c");
        work->n = n;
        if (door_init(work, name, map) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}
