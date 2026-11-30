// Elevator panel: a call lamp ('b') and a panel of 'n' floor buttons ('p'). Called, it opens the door ('r'); with
// the player inside it takes the view ('c') and the pad picks a floor: the car ('t') is told and its proc ('e') runs.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "prim.h"
#include "chanl.h"
#include "geom.h"
#include "object.h"
#include "message.h"
#include "camera.h"
#include "display.h"
#include "pad.h"
#include "approach.h"
#include "sound.h"
#include "vibrate.h"
#include "error.h"
#include "gamed.h"
#include "gvd.h"
#include "gcl.h"
#include "util.h"
#include "stageutil.h"

typedef struct {
    actor head;
    dg_prim *panel;                     // 'p': a quad for each button
    dg_prim *lamp;                      // 'b'
    unsigned short lamp_tex;            // 'b''s textures: the first, and the second (or the first again)
    unsigned short lamp_tex2;
    unsigned short name;
    short state;
    short n;                            // 'n' (3): the buttons; the last, like this floor's, leaves
    short cur;                          // the button lit
    unsigned char floor;                // 'f': this floor's button
    short time;
    short door_time;                    // frames before the door is told to close
    unsigned short door;                // 'r': the door's name
    short turn_min;                     // 'c': the view's turn kept between these
    short turn_max;
    char unknown_40[2];
    short door_state;                   // 2 told to open, 1 told to close, 0 shut
    short inside;                       // messages 0x0DD2 ("go in") less 0xD5CC ("come out")
    short car;                          // 't': the car's name, or 0
    short turn0;                        // 'c''s turn
    short turn;                         // the view's turn wanted
    int camera_flags;                   // camera_cam's, while the view is taken
    unsigned char *procs;               // 'e': a proc for each button
    char unknown_54[48];
    SVECTOR view_pos;                   // 'c'
    SVECTOR view_rot;                   // its pad message 0x2EAB's turn
    SVECTOR lamp_verts[4];
    SVECTOR verts[1][4];                // n of them
} evpanel_work;

extern int GM_GameStatus;
extern int gamed_alert_phase;
extern gm_object *player_object;
extern int camera_shake_y;              // camera.c's
// In each stage's data:
extern unsigned short evpanel_codes[7]; // 0x121F, 0x8D5C, 0x0DD2, 0xD5CC, 0x8591, 0x6555, 0x2EAB: bits 0 to 6
extern unsigned char evpanel_start_motor1[]; // (127, 2): the small motor once
extern unsigned char evpanel_start_motor2[]; // nine pairs from (85, 2) to (45, 12)
extern unsigned char evpanel_open_motor1[];  // (0, 10), (127, 2), (0, 30), (127, 2)
extern unsigned char evpanel_open_motor2[];  // seven pairs from (35, 4) to (95, 4)
extern evpanel_work *evpanel_view_work; // the one whose view is taken
extern char evpanel_in_text[];          // "message in\n"
extern char evpanel_out_text[];         // "message out\n"
extern char evpanel_bits_text[];        // "message %X\n"
extern char evpanel_no_proc_text[];     // "NO FLOOR PROC\n"
extern char evpanel_rot_text[];         // "ROT %d\n"
extern char evpanel_close_text[];       // "REQ:DOOR CLOSE\n"
extern char evpanel_initopen_text[];    // "INiTOPEN\n"
extern char evpanel_file[];             // "evpanel.c"

static __inline__ dg_prim *evpanel_get_prim(int flags, int n, int chanl, SVECTOR *v, void *extra)
{
    dg_prim *prim;

    prim = prim_make(flags, n, chanl, v, extra);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    return prim;
}

void evpanel_lamp_texture(dg_prim *prim, int code)
{
    POLY_FT4 *pack;
    dg_texture *tex;
    int i;

    for (i = 0; i < 2; i++) {
        pack = (POLY_FT4 *)prim->packs[i];
        tex = text_get(code);
        {
            int u;
            int w;
            int v;
            int h;

            u = tex->u;
            w = tex->w;
            v = tex->v;
            h = tex->h;
            pack->u0 = u;
            pack->v0 = v;
            pack->u1 = u + w;
            pack->v1 = v;
            pack->u2 = u;
            pack->v2 = v + h;
            pack->u3 = u + w;
            pack->v3 = v + h;
            pack->tpage = tex->tpage;
            pack->clut = tex->clut;
        }
    }
}

// The messages' bits: 1 << i for evpanel_codes[i]; for 0x0DD2 and 0xD5CC, 0x100 from 0x21CA (else 0x200); for
// 0x8591, 0x1000 with 0x0DD2 (else 0x2000); 0x400 for 0x2EAB with a turn. 0x3223 ends it (0).
int evpanel_messages(evpanel_work *work)
{
    message *msg;
    int bits;
    int count;
    int code;
    unsigned int i;

    count = message_receive(work->name, &msg);
    bits = 0;
    for (; count > 0; count--, msg++) {
        code = msg->data[0];
        if (code == 0x3223) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        for (i = 0; i < 7; i++) {
            if (evpanel_codes[i] != code) {
                continue;
            }
            bits |= 1 << i;
            if (code == 0x0DD2 || code == 0xD5CC) {
                if (msg->data[1] == 0x21CA) {
                    bits |= 0x100;
                } else {
                    bits |= 0x200;
                }
                if (code == 0x0DD2) {
                    printf(evpanel_in_text);
                    work->inside++;
                } else {
                    printf(evpanel_out_text);
                    if (--work->inside < 0) {
                        work->inside = 0;
                    }
                }
            } else if (code == 0x8591) {
                if (msg->data[1] == 0x0DD2) {
                    bits |= 0x1000;
                } else {
                    bits |= 0x2000;
                }
            } else if (code == 0x2EAB) {
                if (msg->n >= 2) {
                    bits |= 0x400;
                    work->view_rot.pad = msg->data[1];
                }
            } else if (code == 0x121F) {
                if (msg->n >= 2 && msg->data[1] == 0) {
                    work->time = -1;
                } else {
                    work->time = 0;
                }
            }
        }
    }
    if (bits) {
        printf(evpanel_bits_text, bits);
    }
    return bits;
}

// 'e''s proc for the button lit, given the view's turn.
void evpanel_floor_proc(evpanel_work *work)
{
    int type;
    int value;
    unsigned char *p;
    int i;

    p = work->procs;
    for (i = 0; i < work->n; i++) {
        p = GCL_GetNextValue(p, &type, &value);
        if (!p) {
            printf(evpanel_no_proc_text);
            *(int *)1 = 0;
        }
        if (type != 8) {
            assertion_failed(evpanel_file, 247);
        }
        if (i == work->cur) {
            script_args args;
            int argv[1];

            args.argc = 1;
            args.argv = argv;
            argv[0] = work->view_rot.vy;
            printf(evpanel_rot_text, work->view_rot.vy);
            GCL_ExecProc(value, &args);
            return;
        }
    }
}

void evpanel_highlight(evpanel_work *work)
{
    int unused[1];
    POLY_FT4 *pack;
    int i;
    int j;

    for (i = 0; i < 2; i++) {
        pack = (POLY_FT4 *)work->panel->packs[i];
        for (j = 0; j < work->n; pack++, j++) {
            if (j == work->cur) {
                setRGB0(pack, 255, 255, 255);
            } else {
                setRGB0(pack, 128, 128, 128);
            }
        }
    }
}

// mode 0 dark, 1 lit, 2 blinking.
void evpanel_lamp(evpanel_work *work, int mode)
{
    POLY_FT4 *pack;
    int i;

    if (mode == 2) {
        mode = gv_frame_count / 8 % 2;
    }
    for (i = 0; i < 2; i++) {
        pack = (POLY_FT4 *)work->lamp->packs[i];
        if (mode) {
            setRGB0(pack, 97, 128, 138);
        } else {
            setRGB0(pack, 32, 32, 32);
        }
    }
}

void evpanel_door_open(evpanel_work *work)
{
    message msg;

    msg.address = work->door;
    msg.data[0] = 0x0DD2;
    msg.data[1] = 0x21CA;
    msg.n = 2;
    message_send(&msg);
    work->door_state = 2;
    work->door_time = 600;
}

void evpanel_door_close(evpanel_work *work)
{
    message msg;

    msg.address = work->door;
    msg.data[0] = 0xD5CC;
    msg.data[1] = 0x21CA;
    msg.n = 2;
    message_send(&msg);
    printf(evpanel_close_text);
    work->door_state = 1;
}

// way 'a' when the button picked is above this floor's on the panel, else 'b'.
void evpanel_send_car(evpanel_work *work, int way)
{
    message msg;
    int unused[1];

    if (work->car) {
        msg.address = work->car;
        msg.data[0] = 0xBCD2;
        msg.data[1] = way;
        msg.n = 2;
        message_send(&msg);
    }
}

void evpanel_camera(void)
{
    camera_cam.eye = evpanel_view_work->view_pos;
    camera_cam.rot = evpanel_view_work->view_rot;
    camera_cam.interp = 1;
}

// The view taken, the player hidden, the items 1 to 4 and 12 and the weapons 4 and 9 put away.
void evpanel_camera_on(evpanel_work *work)
{
    evpanel_view_work = work;
    camera_set_callback(1, evpanel_camera);
    work->camera_flags = camera_cam.flags;
    work->view_rot.vy = work->turn0;
    work->turn = work->turn0;
    camera_cam.flags = 2;
    camera_cam.shake = 2;
    camera_cam.frames = 30;
    gamed_flags |= 0x20000000;
    player_object->objs->flags |= 0x80;
    if ((0x101E >> var_link[15]) & 1) {
        var_link[15] = -1;
    }
    if ((0x210 >> var_link[14]) & 1) {
        var_link[14] = -1;
    }
}

void evpanel_camera_off(evpanel_work *work)
{
    camera_cam.flags = work->camera_flags;
    camera_cam.shake = 2;
    camera_cam.frames = 30;
    camera_set_callback(1, 0);
}

// The player in from 0x21CA: the panel shown.
void evpanel_enter(evpanel_work *work, int bits)
{
    if ((bits & 0x104) == 0x104) {
        work->panel->flags &= ~0x100;
        work->state = 3;
        if (work->door_state == 1) {
            evpanel_door_open(work);
        }
    }
}

void evpanel_act(evpanel_work *work)
{
    int press;
    int release;
    int status;
    int bits;
    int d;

    bits = evpanel_messages(work);
    switch (work->state) {
    case 0:
        if (bits & 1) {
            if (work->time < 0) {
                work->time = 0;
            } else {
                work->time = gv_frame_count % 6 * 30;
                if (!(gv_frame_count & 7)) {
                    work->time = 300;
                }
            }
            work->state = 1;
        } else {
            evpanel_enter(work, bits);
        }
        if (bits & 0x40) {
            evpanel_camera_on(work);
            if (bits & 0x400) {
                work->turn = work->view_rot.vy = work->view_rot.pad;
            }
            camera_cam.frames = -1;
            camera_cam.shake = 0;
            work->time = 25;
            work->state = 9;
            printf(evpanel_initopen_text);
            vibrate_new_pattern(evpanel_open_motor1, 1);
            vibrate_new_pattern(evpanel_open_motor2, 2);
            display_hold = 0x7FFF0000;
            sound_send(0xFF0000FE, 0);
        }
        return;
    case 1:
        work->lamp->flags &= ~0x100;
        evpanel_lamp(work, 1);
        evpanel_lamp_texture(work->lamp, work->lamp_tex2);
        if (work->time == 30) {
            sound_play_with(0, 63, 113);
        }
        if (--work->time < 0) {
            if (work->door_state != 2) {
                evpanel_door_open(work);
            }
            work->state = 2;
            sound_play_with(0, 63, 112);
        }
        evpanel_enter(work, bits);
        break;
    case 2:
        evpanel_lamp(work, 2);
        evpanel_enter(work, bits);
        if (gamed_alert_phase) {
            work->door_time = 600;
        }
        if (work->door_state == 0) {
            work->state = 0;
            evpanel_lamp(work, 1);
            evpanel_lamp_texture(work->lamp, work->lamp_tex);
            work->lamp->flags &= ~0x100;
        } else if (work->inside > 0) {
            if (work->door_state == 1) {
                evpanel_door_open(work);
                if ((bits & 0x2010) == 0x2010) {
                    bits &= ~0x2010;
                }
            } else {
                work->door_time = 600;
            }
        }
        break;
    case 3:
        work->door_time = 100;
        if (bits & 2) {
            if (!gamed_alert_phase && !camera_cam.mode && !(gamed_flags & 1) && work->inside == 1) {
                evpanel_camera_on(work);
                work->cur = work->floor;
                evpanel_highlight(work);
                work->state = 5;
                sound_play_with(0, 63, 21);
            }
        } else if ((bits & 0x108) == 0x108) {
            work->panel->flags |= 0x100;
            if (work->door_state == 1) {
                evpanel_door_open(work);
            }
            work->state = 2;
        }
        break;
    case 5:
    case 6:
        work->door_time = 100;
        player_object->objs->flags |= 0x80;
        if (work->state == 5) {
            if (!(pads[0].status & 0xF0)) {
                work->state = 6;
            }
        } else {
            press = pads[0].press;
            release = pads[0].release;
            status = pads[0].status;
            if (press & 0x5000) {
                d = 1;
                if (press & 0x1000) {
                    d = work->n - 1;
                }
                work->cur = (work->cur + d) % work->n;
                evpanel_highlight(work);
                sound_play_with(0, 63, 31);
            }
            if (status & 0x8000) {
                work->turn = (work->turn + 32) & 0xFFF;
                if (angle_diff_signed(work->turn, work->turn_min) < 0) {
                    work->turn = work->turn_min;
                }
            }
            work->view_rot.vy = approach_angle_quarter(work->view_rot.vy, work->turn);
            if (status & 0x2000) {
                work->turn = (work->turn - 32) & 0xFFF;
                if (angle_diff_signed(work->turn, work->turn_max) > 0) {
                    work->turn = work->turn_max;
                }
                work->view_rot.vy = approach_angle_quarter(work->view_rot.vy, work->turn);
            }
            if (release & 0x20) {
                if (work->cur == work->floor || work->cur == work->n - 1) {
                    bits |= 0x20;
                } else {
                    work->state = 7;
                    work->door_time = 15;
                }
                sound_play_with(0, 63, 96);
            }
            if (release & 0x40) {
                bits |= 0x20;
            }
        }
        if (gamed_alert_phase || (bits & 0x20) || (gamed_flags & 0x100) || work->inside >= 2) {
            evpanel_camera_off(work);
            if (work->door_state != 2) {
                evpanel_door_open(work);
            }
            work->state = 11;
        }
        break;
    case 11:
        if (camera_cam.frames < 24) {
            work->door_state = 2;
            gamed_flags &= ~0x20000000;
            player_object->objs->flags &= ~0x80;
            work->state = 3;
        }
        break;
    case 7:
        if (work->inside >= 2 || (gamed_flags & 0x100)) {
            evpanel_camera_off(work);
            if (work->door_state != 2) {
                evpanel_door_open(work);
                if ((bits & 0x2010) == 0x2010) {
                    bits &= ~0x2010;
                }
            }
            work->state = 11;
        } else if (!work->door_state) {
            work->state = 8;
            work->time = 30;
            GM_GameStatus |= 0x4A6200;
            player_object->objs->flags |= 0x80;
            evpanel_send_car(work, work->cur < work->floor ? 'a' : 'b');
            vibrate_new_pattern(evpanel_start_motor1, 1);
            vibrate_new_pattern(evpanel_start_motor2, 2);
        }
        break;
    case 8:
        if (work->time > 0) {
            player_object->objs->flags |= 0x80;
            work->time--;
            if (work->time >= 3 && work->time < 10) {
                camera_shake_y = work->time / 2;
                if (work->time & 1) {
                    camera_shake_y = -camera_shake_y;
                }
            }
        } else {
            if (work->procs) {
                evpanel_floor_proc(work);
                work->procs = 0;
            }
            player_object->objs->flags |= 0x80;
        }
        break;
    case 9:
        GM_GameStatus |= 0x104A2000;
        if (work->time > 0) {
            if (--work->time < 10) {
                display_narrow(work->time & 1 ? work->time / 4 : 0);
            }
        } else if (work->time == 0) {
            work->time = -1;
            display_hold = 0;
            evpanel_door_open(work);
            sound_play_with(0, 63, 112);
        }
        if ((bits & 0x1010) == 0x1010) {
            work->time = 30;
            work->state = 10;
        }
        break;
    case 10:
        if (--work->time == 0) {
            evpanel_camera_off(work);
            work->state = 11;
            GM_GameStatus &= ~0x104A2000;
            evpanel_lamp_texture(work->lamp, work->lamp_tex2);
        }
        break;
    }
    if ((bits & 0x2010) == 0x2010) {
        if (work->door_state == 1) {
            work->door_state = 0;
            work->door_time = 0;
        }
    } else if (work->door_time > 0) {
        if (work->state != 7 && work->inside > 0) {
            work->door_time = 30;
        }
        if (--work->door_time == 0) {
            evpanel_door_close(work);
        }
    }
}

void evpanel_die(evpanel_work *work)
{
    dg_prim *prim;

    prim = work->panel;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
    prim = work->lamp;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
}

// n quads of tex stacked, the first at its top.
void evpanel_quads(POLY_FT4 *p, dg_texture *tex, int n)
{
    int unused[1];
    int u;
    int uw;
    int v;
    int h;
    int y0;
    int y1;
    int i;

    for (i = 0; i < n; i++, p++) {
        setlen(p, 9);
        setcode(p, 0x2E);
        u = tex->u;
        uw = tex->w + u;
        p->u0 = p->u2 = u;
        p->u1 = p->u3 = uw;
        h = tex->h + 1;
        y0 = h * i / n;
        y1 = h * (i + 1) / n;
        v = tex->v;
        p->v0 = p->v1 = v + y0;
        p->v2 = p->v3 = v + y1 - 1;
        p->tpage = tex->tpage;
        p->clut = tex->clut;
        setRGB0(p, 128, 128, 128);
    }
}

// n rectangles w by h / n, one above the next, centred.
void evpanel_verts(SVECTOR *v, int n, int w, int h)
{
    int unused[1];
    int hh;
    int x;
    int y;
    int i;

    hh = h / n / 2;
    y = h / 2 - hh;
    x = w / 2;
    for (i = 0; i < n; v += 4, i++) {
        v[0].vx = -x;
        v[0].vy = y + hh;
        v[0].vz = 0;
        v[1].vx = x;
        v[1].vy = y + hh;
        v[1].vz = 0;
        v[2].vx = -x;
        v[2].vy = y - hh;
        v[2].vz = 0;
        v[3].vx = x;
        v[3].vy = y - hh;
        v[3].vz = 0;
        y -= hh * 2;
    }
}

// The option's place, turn and size, the prim's depth and texture code; for the lamp (n 1) a second texture.
int evpanel_make_prim(evpanel_work *work, dg_prim **out, SVECTOR *verts, int n)
{
    MATRIX m;
    SVECTOR pos;
    SVECTOR rot;
    SVECTOR size;
    dg_prim *prim;
    dg_texture *tex;
    int depth;
    int code;

    parse_vector(parse_next(), (short *)&pos);
    parse_vector(parse_next(), (short *)&rot);
    parse_vector(parse_next(), (short *)&size);
    depth = parse_next_int();
    code = parse_next_int();
    if (n == 1) {
        work->lamp_tex = code;
        if (parse_next()) {
            work->lamp_tex2 = parse_next_int();
        } else {
            work->lamp_tex2 = code;
        }
    }
    prim = evpanel_get_prim(0x1012, n, 0, verts, 0);
    *out = prim;
    if (!prim) {
        return 0;
    }
    tex = text_get(code);
    if (!tex) {
        return 0;
    }
    RotMatrix(&rot, &m);
    m.t[0] = pos.vx;
    m.t[1] = pos.vy;
    m.t[2] = pos.vz;
    geom_set_matrix(&m);
    geom_read_matrix_2(&prim->world);
    prim->ot_offset = depth;
    evpanel_quads((POLY_FT4 *)prim->packs[0], tex, n);
    evpanel_quads((POLY_FT4 *)prim->packs[1], tex, n);
    evpanel_verts(verts, n, size.vx, size.vy);
    return 1;
}

int evpanel_init(evpanel_work *work, int map, int name, int n)
{
    GM_CurrentMap = map;
    if (!GCL_GetOption('p')) {
        return -1;
    }
    if (!evpanel_make_prim(work, &work->panel, work->verts[0], n)) {
        return -1;
    }
    if (!GCL_GetOption('b') || !evpanel_make_prim(work, &work->lamp, work->lamp_verts, 1)) {
        return -1;
    }
    evpanel_lamp(work, 0);
    work->floor = work->cur = option_int0('f');
    work->door = option_int0('r');
    work->car = option_int0('t');
    work->n = n;
    work->name = name;
    work->procs = GCL_GetOption('e');
    if (GCL_GetOption('c')) {
        parse_vector(parse_next(), (short *)&work->view_pos);
        parse_vector(parse_next(), (short *)&work->view_rot);
        work->turn_min = parse_next_int();
        work->turn_max = parse_next_int();
        work->turn0 = work->view_rot.vy;
        work->lamp->flags &= ~0x100;
        work->panel->flags |= 0x100;
        evpanel_lamp(work, 1);
        evpanel_highlight(work);
        return 0;
    }
    return -1;
}

void *evpanel_new(int name, int map)
{
    evpanel_work *work;
    int n;

    n = option_int('n', 3);
    work = actor_new(4, sizeof(evpanel_work) + (n - 1) * sizeof(work->verts[0]));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)evpanel_act, (actor_routine)evpanel_die, evpanel_file);
        if (evpanel_init(work, map, name, n) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}
