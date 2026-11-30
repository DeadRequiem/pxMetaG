// Helpers most stage binaries link: script options with defaults, matching and sending messages, collision walls
// and floors, and quads lit at their corners.
#include "sdk.h"
#include "gte.h"
#include "actor.h"
#include "message.h"
#include "gcl.h"
#include "hzd.h"
#include "geom.h"
#include "light.h"
#include "prim.h"
#include "bakudan.h"
#include "jirai.h"
#include "stageutil.h"

// In each stage's data:
extern int message_which_arg;           // data[1] of the message message_which matched last

int option_int(char c, int value)
{
    if (GCL_GetOption(c)) {
        return parse_int(parse_next());
    }
    return value;
}

int option_int0(char c)
{
    return option_int(c, 0);
}

unsigned short option_short(char c, unsigned short value)
{
    unsigned char *p;

    p = GCL_GetOption(c);
    if (p) {
        return parse_int(p);
    }
    return value;
}

unsigned short option_short0(char c)
{
    return option_short(c, 0);
}

void option_vector(char c, short x, short y, short z, SVECTOR *v)
{
    if (GCL_GetOption(c)) {
        parse_vector(parse_next(), (short *)v);
    } else {
        v->vx = x;
        v->vy = y;
        v->vz = z;
    }
}

void option_vector0(char c, SVECTOR *v)
{
    option_vector(c, 0, 0, 0, v);
}

int message_which(unsigned short name, int n, unsigned short *codes)
{
    message *msg;
    int count;
    int found;
    int i;
    int code;
    int *arg;

    count = message_receive(name, &msg);
    found = -1;
    for (; count > 0; count--, msg++) {
        code = msg->data[0];
        arg = &message_which_arg;
        for (i = 0; i < n; i++) {
            if (code == codes[i]) {
                *arg = msg->data[1];
                found = i;
            }
        }
    }
    return found;
}

int message_found_arg(void)
{
    return message_which_arg;
}

void message_send_one(unsigned short address, unsigned short code)
{
    message msg;

    msg.address = address;
    msg.count = 1;                      // message_send sets it again; n is left unset
    msg.data[0] = code;
    message_send(&msg);
}

void hzd_wall_between(hzd_rec *wall, MATRIX *m, SVECTOR *a, SVECTOR *b)
{
    SVECTOR pa;
    SVECTOR pb;
    int y;
    int h;

    if (m) {
        geom_set_matrix(m);
        geom_transform(a, &pa, 1);
        geom_transform(b, &pb, 1);
    } else {
        pa = *a;
        pb = *b;
    }
    h = pa.vy - pb.vy;
    y = pb.vy;
    if (h <= 0) {
        y = pa.vy;
        h = -h;
    }
    wall->x0 = pa.vx;
    wall->z0 = pa.vz;
    wall->x1 = pb.vx;
    wall->z1 = pb.vz;
    wall->y0 = wall->y1 = y;
    wall->h0 = wall->h1 = h;
    hzd_order_wall(wall, wall);
}

void hzd_floor_box(hzd_floor *floor, SVECTOR *pos, SVECTOR *size)
{
    floor->v[0].x = pos->vx - size->vx;
    floor->v[0].z = pos->vz - size->vz;
    floor->v[1].x = pos->vx + size->vx;
    floor->v[1].z = pos->vz - size->vz;
    floor->v[3].x = pos->vx - size->vx;
    floor->v[3].z = pos->vz + size->vz;
    floor->v[2].x = pos->vx + size->vx;
    floor->v[2].z = pos->vz + size->vz;
    floor->v[0].y = floor->v[1].y = floor->v[2].y = floor->v[3].y = pos->vy + size->vy;
    floor->v[0].n = 0;
    floor->v[1].n = 0;
    floor->v[2].n = 255;
    floor->box.x0 = pos->vx - size->vx;
    floor->box.z0 = pos->vz - size->vz;
    floor->box.y0 = pos->vy - size->vy;
    floor->box.x1 = pos->vx + size->vx;
    floor->box.z1 = pos->vz + size->vz;
    floor->box.y1 = pos->vy + size->vy;
}

int hzd_wall_listed(hzd_rec *rec, int n, hzd_rec *walls)
{
    for (; n > 0; n--, walls++) {
        if (walls == rec) {
            return 1;
        }
    }
    return 0;
}

int hzd_floor_listed(int on, int n, hzd_floor *floors)
{
    on |= 0x80000000;
    for (; n > 0; n--, floors++) {
        if ((int)floors == on) {
            return 1;
        }
    }
    return 0;
}

void hzd_clear_placed(int n_walls, hzd_rec *walls, int n_floors, hzd_floor *floors)
{
    bakudan_entry *b;
    jirai_entry *j;
    int i;
    int on;
    int hit;

    if (bakudan_count) {
        b = bakudan_list;
        for (i = 16; i > 0; i--, b++) {
            if (b->work) {
                on = (int)b->on;
                if (on & 0x80000000) {
                    hit = hzd_wall_listed((hzd_rec *)on, n_walls, walls);
                } else {
                    hit = hzd_floor_listed(on, n_floors, floors);
                }
                if (hit) {
                    GV_DestroyActor(b->work);
                }
            }
        }
    }
    if (jirai_count) {
        j = jirai_list;
        for (i = 8; i > 0; i--, j++) {
            if (j->work && hzd_floor_listed(j->on, n_floors, floors)) {
                GV_DestroyActor(j->work);
            }
        }
    }
}

void hzd_wall_round(hzd_rec *wall)
{
    int i;
    int d;

    for (i = 2; i > 0; i--) {
        d = -62;
        if (wall->x0 >= 0) {
            d = 62;
        }
        wall->x0 = (wall->x0 + d) / 125 * 125;
        d = -62;
        if (wall->z0 >= 0) {
            d = 62;
        }
        wall->z0 = (wall->z0 + d) / 125 * 125;
    }
}

void light_quads(POLY_GT4 *p0, POLY_GT4 *p1, MATRIX *m, SVECTOR *verts, SVECTOR *normal, int n)
{
    MATRIX lc[2];
    long colours[4];
    SVECTOR nrm;
    SVECTOR pos;
    int i;

    if (m) {
        geom_set_matrix(m);
        geom_rotate(normal, &nrm, 1);
    } else {
        geom_set_matrix(&prim_identity);
        nrm = *normal;
    }
    gte_ldrgb(&light_ambient_code);
    while (n--) {
        for (i = 0; i < 4; i++) {
            geom_transform(verts, &pos, 1);
            light_get_matrix(&pos, lc);
            gte_ldv0(&nrm);
            SetLightMatrix(&lc[0]);
            SetColorMatrix(&lc[1]);
            gte_ncs();
            verts++;
            gte_strgb(&colours[i]);
        }
        *(long *)&p0->r0 = colours[0];  // with the packet code light_ambient_code's top byte gives
        *(long *)&p1->r0 = colours[0];
        *(long *)&p0->r1 = colours[1];
        *(long *)&p1->r1 = colours[1];
        *(long *)&p0->r2 = colours[2];
        *(long *)&p1->r2 = colours[2];
        *(long *)&p0->r3 = colours[3];
        *(long *)&p1->r3 = colours[3];
        p0++;
        p1++;
    }
}
