// The C4 and trip wires round Baker (s04b, s04br, s04c): 25 charges at 'p', wires as 56 quads round them. Walking or
// crawling into a wire, or a blast at the charges, sets them off: game over, then they blow up one a frame.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "prim.h"
#include "chanl.h"
#include "object.h"
#include "target.h"
#include "light.h"
#include "geom.h"
#include "sound.h"
#include "vibrate.h"
#include "blast.h"
#include "gcl.h"
#include "util.h"
#include "stageutil.h"

typedef struct {
    actor head;
    int name;
    gm_object_full center;              // at 'p'
    gm_object_full c4[8][3];            // columns at +x, +z, -x, -z of 'p', then at its corners (+x+z, +x-z, -x+z,
                                        // -x-z); each bottom to top
    dg_prim *prim;
    int timer;                          // set off: frames since
    int state;                          // 0 armed, 1 set off
    SVECTOR verts[112];
    int map;
    int frames;                         // the charges' lights are worked out in the first 6
    MATRIX center_light[2];
    MATRIX c4_light[8][3][2];           // each column top to bottom
    target *push_target;                // pushes the player back (class 8)
    char unknown_2040[124];
    SVECTOR push_pos;                   // where push_target is: home, moved 150 along each push it takes
    SVECTOR home;                       // 'p', 3000 higher
    int pushed;
    int w;                              // 'w' (0): not 0 leaves out three of the wires in to the charges
    target *bomb_target;
    SVECTOR bomb_pos;                   // -2500, 10000, 6000
} wire_work;

extern int GM_CurrentMap;
extern int GM_GameStatus;
extern int gamed_over_state;            // gamed.c's
extern SVECTOR gamed_player_pos;
extern SVECTOR zero_vector;
// In each stage's data:
extern unsigned char wire_vibrate[];    // (127, 3)
extern char wire_cut_text[];            // "Wire Cut!!" and a new line
extern char wire_crawl_text[];          // "Wire Cut by HOFUKU!!" and a new line
extern char wire_blast_text[];          // "Wire Cut by BAKUFUU!!" and a new line
extern unsigned short wire_msgs[];      // 0x3223
extern SVECTOR wire_push_size;          // 2000, 2000, 2000
extern SVECTOR wire_bomb_size;          // 2500, 10000, 2500
extern unsigned char wire_texture[];    // "wire"
extern unsigned char wire_model[];      // "04b_c4"
extern char wire_file[];                // "wire.c"

void SetSemiTrans(void *p, int abe);

void wire_act(wire_work *work);
void wire_die(wire_work *work);

#define WIRE_CUT(text) \
    { \
        work->state = 1; \
        if (GM_GameStatus >= 0 && !gamed_over_state) { \
            printf(text); \
            gamed_over_state = -2; \
            if (var_link[15] == 12 || var_link[15] == 1) { \
                var_link[15] = -1; \
            } \
        } \
        work->push_target->class &= ~8; \
        return; \
    }

#define WIRE_TRIP(text) \
    { \
        sound_play_with(0, 63, 182); \
        vibrate_new_pattern(wire_vibrate, 1); \
        work->timer++; \
        WIRE_CUT(text) \
    }

// Sets them off when the player is at a wire: standing (above 300), in one of six bands across x, between the
// lines its wires run along; crawling, in one box. Also moves the push target and tests the blast's target.
void wire_check(wire_work *work)
{
    int x;
    int z;

    GM_CurrentMap = work->map;
    x = gamed_player_pos.vx;
    z = gamed_player_pos.vz;
    if (gamed_player_pos.vy > 300) {
        if (x <= 0) {
            if (x >= -5000) {
                if (z <= 8500) {
                    if (z >= 3500) {
                        if (x >= -5000 && x <= -4000) {
                            if (z >= -x + 2500 || z <= x + 9500) {
                                WIRE_TRIP(wire_cut_text)
                            }
                        } else if (x >= -4000 && x <= -3500) {
                            if ((z >= -x + 2500 && z <= -x + 4500) || (z <= x + 9500 && z >= x + 7500)) {
                                WIRE_TRIP(wire_cut_text)
                            }
                        } else if (x >= -3500 && x <= -2500) {
                            if (z <= -x + 4500 && z >= x + 7500) {
                                WIRE_TRIP(wire_cut_text)
                            }
                        } else if (x >= -2500 && x <= -1500) {
                            if (z >= -x + 2500 && z <= x + 9500) {
                                WIRE_TRIP(wire_cut_text)
                            }
                        } else if (x >= -1500 && x <= -1000) {
                            if ((z <= x + 9500 && z >= x + 7500) || (z <= -x + 4500 && z >= -x + 2500)) {
                                WIRE_TRIP(wire_cut_text)
                            }
                        } else if (x >= -1000 && x <= 0) {
                            if (z >= x + 7500 && z <= -x + 4500) {
                                WIRE_TRIP(wire_cut_text)
                            }
                        }
                    }
                }
            }
        }
    } else if (x <= -1500) {
        if (x >= -3500) {
            if (z <= 7000) {
                if (z >= 5000) {
                    WIRE_TRIP(wire_crawl_text)
                }
            }
        }
    }
    if (work->pushed == 1) {
        if (x >= -499) {
            work->pushed = 0;
            work->push_pos = work->home;
        } else if (x < -4500) {
            work->pushed = 0;
            work->push_pos = work->home;
        } else if (z > 8000) {
            work->pushed = 0;
            work->push_pos = work->home;
        } else if (z < 4000) {
            work->pushed = 0;
            work->push_pos = work->home;
        }
    }
    if (work->push_target->damaged & 8) {
        if (work->push_target->push.vx) {
            work->push_pos.vx += work->push_target->push.vx / abs(work->push_target->push.vx) * 150;
        }
        if (work->push_target->push.vz) {
            work->push_pos.vz += work->push_target->push.vz / abs(work->push_target->push.vz) * 150;
        }
        work->pushed = 1;
        work->push_target->damaged &= ~8;
    }
    if ((work->bomb_target->damaged & 4) && work->bomb_target->hit_kind == 2) {
        sound_play_with(0, 63, 182);
        vibrate_new_pattern(wire_vibrate, 1);
        work->timer = 15;
        WIRE_CUT(wire_blast_text)
    }
}

// From the timer's 30 (a trip starts it at 1, a blast at 15) one charge blows up a frame, the middle one first,
// then each column top to bottom round the ring; at 55 the actor ends.
void wire_blast(wire_work *work)
{
    GM_CurrentMap = work->map;
    switch (work->timer) {
    case 30:
        blast_new(&work->center.head.objs->world, blast_settings[1]);
        break;
    case 31:
        blast_new(&work->c4[0][2].head.objs->world, blast_settings[1]);
        break;
    case 32:
        blast_new(&work->c4[0][1].head.objs->world, blast_settings[1]);
        break;
    case 33:
        blast_new(&work->c4[0][0].head.objs->world, blast_settings[1]);
        break;
    case 34:
        blast_new(&work->c4[4][2].head.objs->world, blast_settings[1]);
        break;
    case 35:
        blast_new(&work->c4[4][1].head.objs->world, blast_settings[1]);
        break;
    case 36:
        blast_new(&work->c4[4][0].head.objs->world, blast_settings[1]);
        break;
    case 37:
        blast_new(&work->c4[1][2].head.objs->world, blast_settings[1]);
        break;
    case 38:
        blast_new(&work->c4[1][1].head.objs->world, blast_settings[1]);
        break;
    case 39:
        blast_new(&work->c4[1][0].head.objs->world, blast_settings[1]);
        break;
    case 40:
        blast_new(&work->c4[6][2].head.objs->world, blast_settings[1]);
        break;
    case 41:
        blast_new(&work->c4[6][1].head.objs->world, blast_settings[1]);
        break;
    case 42:
        blast_new(&work->c4[6][0].head.objs->world, blast_settings[1]);
        break;
    case 43:
        blast_new(&work->c4[2][2].head.objs->world, blast_settings[1]);
        break;
    case 44:
        blast_new(&work->c4[2][1].head.objs->world, blast_settings[1]);
        break;
    case 45:
        blast_new(&work->c4[2][0].head.objs->world, blast_settings[1]);
        break;
    case 46:
        blast_new(&work->c4[7][2].head.objs->world, blast_settings[1]);
        break;
    case 47:
        blast_new(&work->c4[7][1].head.objs->world, blast_settings[1]);
        break;
    case 48:
        blast_new(&work->c4[7][0].head.objs->world, blast_settings[1]);
        break;
    case 49:
        blast_new(&work->c4[3][2].head.objs->world, blast_settings[1]);
        break;
    case 50:
        blast_new(&work->c4[3][1].head.objs->world, blast_settings[1]);
        break;
    case 51:
        blast_new(&work->c4[3][0].head.objs->world, blast_settings[1]);
        break;
    case 52:
        blast_new(&work->c4[5][2].head.objs->world, blast_settings[1]);
        break;
    case 53:
        blast_new(&work->c4[5][1].head.objs->world, blast_settings[1]);
        break;
    case 54:
        blast_new(&work->c4[5][0].head.objs->world, blast_settings[1]);
        break;
    case 55:
        GV_DestroyActor(&work->head);
        break;
    }
    work->timer++;
}

#define WIRE_LIGHT(obj, light) \
    pos.vx = (obj).head.objs->world.t[0]; \
    pos.vy = (obj).head.objs->world.t[1]; \
    pos.vz = (obj).head.objs->world.t[2]; \
    light_get_matrix(&pos, (light))

void wire_act(wire_work *work)
{
    SVECTOR pos;

    if (work->frames < 6) {
        WIRE_LIGHT(work->center, work->center_light);
        WIRE_LIGHT(work->c4[0][2], work->c4_light[0][0]);
        WIRE_LIGHT(work->c4[0][1], work->c4_light[0][1]);
        WIRE_LIGHT(work->c4[0][0], work->c4_light[0][2]);
        WIRE_LIGHT(work->c4[4][2], work->c4_light[4][0]);
        WIRE_LIGHT(work->c4[4][1], work->c4_light[4][1]);
        WIRE_LIGHT(work->c4[4][0], work->c4_light[4][2]);
        WIRE_LIGHT(work->c4[1][2], work->c4_light[1][0]);
        WIRE_LIGHT(work->c4[1][1], work->c4_light[1][1]);
        WIRE_LIGHT(work->c4[1][0], work->c4_light[1][2]);
        WIRE_LIGHT(work->c4[6][2], work->c4_light[6][0]);
        WIRE_LIGHT(work->c4[6][1], work->c4_light[6][1]);
        WIRE_LIGHT(work->c4[6][0], work->c4_light[6][2]);
        WIRE_LIGHT(work->c4[2][2], work->c4_light[2][0]);
        WIRE_LIGHT(work->c4[2][1], work->c4_light[2][1]);
        WIRE_LIGHT(work->c4[2][0], work->c4_light[2][2]);
        WIRE_LIGHT(work->c4[7][2], work->c4_light[7][0]);
        WIRE_LIGHT(work->c4[7][1], work->c4_light[7][1]);
        WIRE_LIGHT(work->c4[7][0], work->c4_light[7][2]);
        WIRE_LIGHT(work->c4[3][2], work->c4_light[3][0]);
        WIRE_LIGHT(work->c4[3][1], work->c4_light[3][1]);
        WIRE_LIGHT(work->c4[3][0], work->c4_light[3][2]);
        WIRE_LIGHT(work->c4[5][2], work->c4_light[5][0]);
        WIRE_LIGHT(work->c4[5][1], work->c4_light[5][1]);
        WIRE_LIGHT(work->c4[5][0], work->c4_light[5][2]);
        work->frames++;
    }
    switch (work->state) {
    case 0:
        wire_check(work);
        GM_MoveTarget(work->push_target, &work->push_pos);
        GM_PushTarget(work->push_target);
        break;
    case 1:
        wire_blast(work);
        break;
    }
    if (!message_which(work->name, 1, wire_msgs)) {
        GV_DestroyActor(&work->head);
    }
}

void wire_die(wire_work *work)
{
    dg_prim *prim;

    GM_FreeObject(&work->center.head);
    GM_FreeObject(&work->c4[0][2].head);
    GM_FreeObject(&work->c4[0][1].head);
    GM_FreeObject(&work->c4[0][0].head);
    GM_FreeObject(&work->c4[4][2].head);
    GM_FreeObject(&work->c4[4][1].head);
    GM_FreeObject(&work->c4[4][0].head);
    GM_FreeObject(&work->c4[1][2].head);
    GM_FreeObject(&work->c4[1][1].head);
    GM_FreeObject(&work->c4[1][0].head);
    GM_FreeObject(&work->c4[6][2].head);
    GM_FreeObject(&work->c4[6][1].head);
    GM_FreeObject(&work->c4[6][0].head);
    GM_FreeObject(&work->c4[2][2].head);
    GM_FreeObject(&work->c4[2][1].head);
    GM_FreeObject(&work->c4[2][0].head);
    GM_FreeObject(&work->c4[7][2].head);
    GM_FreeObject(&work->c4[7][1].head);
    GM_FreeObject(&work->c4[7][0].head);
    GM_FreeObject(&work->c4[3][2].head);
    GM_FreeObject(&work->c4[3][1].head);
    GM_FreeObject(&work->c4[3][0].head);
    GM_FreeObject(&work->c4[5][2].head);
    GM_FreeObject(&work->c4[5][1].head);
    GM_FreeObject(&work->c4[5][0].head);
    prim = work->prim;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
    GM_FreeTarget(work->push_target);
    GM_FreeTarget(work->bomb_target);
}

int wire_push_target_init(wire_work *work)
{
    target *t;

    t = target_alloc();
    work->push_target = t;
    if (!t) {
        return -1;
    }
    target_set(t, 8, 0, &wire_push_size);
    GM_MoveTarget(t, &work->home);
    return 0;
}

int wire_bomb_target_init(wire_work *work)
{
    target *t;

    t = target_alloc();
    work->bomb_target = t;
    if (!t) {
        return -1;
    }
    target_set(t, 4, 1, &wire_bomb_size);
    GM_MoveTarget(t, &work->bomb_pos);
    return 0;
}

#define WIRE_PACK(pack, tex) \
    { \
        int u; \
        int v; \
        int w; \
        int h; \
\
        u = (tex)->u; \
        w = (tex)->w; \
        v = (tex)->v; \
        h = (tex)->h; \
        (pack)->u0 = u; \
        (pack)->v0 = v; \
        (pack)->u1 = u + w; \
        (pack)->v1 = v; \
        (pack)->u2 = u; \
        (pack)->v2 = v + h; \
        (pack)->u3 = u + w; \
        (pack)->v3 = v + h; \
        (pack)->tpage = (tex)->tpage; \
        (pack)->clut = (tex)->clut; \
    }

#define WIRE_SHADE(pack, r0, g0, r1, g1) \
    setRGB0(pack, r0, g0, r0); \
    setRGB1(pack, r1, g1, r1); \
    setRGB2(pack, r0, g0, r0); \
    setRGB3(pack, r1, g1, r1)

#define WIRE_C4(o, light, x, y, z, turn) \
    obj = &(o); \
    GM_InitObject(obj, name_code(wire_model), 109, 0); \
    pos.vx = p.vx + (x); \
    pos.vy = p.vy + (y); \
    pos.vz = p.vz + (z); \
    rot = d; \
    rot.vy = (turn); \
    geom_place(&pos, &rot); \
    ReadRotMatrix(&(o).head.objs->world); \
    GM_ConfigObjectLight(&obj->head, (light))

int wire_init(wire_work *work, int name, int map)
{
    SVECTOR p;
    SVECTOR d;
    SVECTOR pos;
    SVECTOR rot;
    SVECTOR pts[32];
    unsigned char *opt;
    dg_prim *prim;
    dg_texture *tex;
    POLY_GT4 *pack0;
    POLY_GT4 *pack1;
    SVECTOR *verts;
    gm_object_full *obj;
    int i;
    int n;

    opt = GCL_GetOption('p');
    if (opt) {
        parse_vector(opt, (short *)&p);
    } else {
        p = zero_vector;
    }
    opt = GCL_GetOption('d');
    if (opt) {
        parse_vector(opt, (short *)&d);
    } else {
        d = zero_vector;
    }
    if (GCL_GetOption('w')) {
        work->w = parse_int(parse_next());
    } else {
        work->w = 0;
    }
    verts = work->verts;
    GM_CurrentMap = map;
    prim = prim_make(22, 56, 0, verts, 0);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    work->prim = prim;
    pack0 = (POLY_GT4 *)prim->packs[0];
    pack1 = (POLY_GT4 *)prim->packs[1];
    tex = text_get(name_code(wire_texture));
    for (i = 0; i < 8; i++) {
        setPolyGT4(pack0);
        setPolyGT4(pack1);
        WIRE_PACK(pack0, tex)
        WIRE_PACK(pack1, tex)
        SetSemiTrans(pack0, 1);
        SetSemiTrans(pack1, 1);
        WIRE_SHADE(pack0, 128, 175, 128, 175);
        WIRE_SHADE(pack1, 128, 175, 128, 175);
        pack0++;
        pack1++;
    }
    for (i = 0; i < 4; i++) {
        setPolyGT4(pack0);
        setPolyGT4(pack1);
        WIRE_PACK(pack0, tex)
        WIRE_PACK(pack1, tex)
        SetSemiTrans(pack0, 1);
        SetSemiTrans(pack1, 1);
        WIRE_SHADE(pack0, 32, 40, 32, 40);
        WIRE_SHADE(pack1, 32, 40, 32, 40);
        pack0++;
        pack1++;
    }
    for (i = 0; i < 16; i++) {
        setPolyGT4(pack0);
        setPolyGT4(pack1);
        WIRE_PACK(pack0, tex)
        WIRE_PACK(pack1, tex)
        SetSemiTrans(pack0, 1);
        SetSemiTrans(pack1, 1);
        WIRE_SHADE(pack0, 128, 175, 32, 40);
        WIRE_SHADE(pack1, 128, 175, 32, 40);
        pack0++;
        pack1++;
    }
    for (i = 0; i < 8; i++) {
        setPolyGT4(pack0);
        setPolyGT4(pack1);
        WIRE_PACK(pack0, tex)
        WIRE_PACK(pack1, tex)
        SetSemiTrans(pack0, 1);
        SetSemiTrans(pack1, 1);
        WIRE_SHADE(pack0, 128, 175, 128, 175);
        WIRE_SHADE(pack1, 128, 175, 128, 175);
        pack0++;
        pack1++;
    }
    for (i = 0; i < 4; i++) {
        setPolyGT4(pack0);
        setPolyGT4(pack1);
        WIRE_PACK(pack0, tex)
        WIRE_PACK(pack1, tex)
        SetSemiTrans(pack0, 1);
        SetSemiTrans(pack1, 1);
        WIRE_SHADE(pack0, 32, 40, 32, 40);
        WIRE_SHADE(pack1, 32, 40, 32, 40);
        pack0++;
        pack1++;
    }
    for (i = 0; i < 16; i++) {
        setPolyGT4(pack0);
        setPolyGT4(pack1);
        WIRE_PACK(pack0, tex)
        WIRE_PACK(pack1, tex)
        SetSemiTrans(pack0, 1);
        SetSemiTrans(pack1, 1);
        WIRE_SHADE(pack0, 128, 175, 32, 40);
        WIRE_SHADE(pack1, 128, 175, 32, 40);
        pack0++;
        pack1++;
    }
    pts[0].vx = p.vx + 1750;
    pts[0].vy = 2500;
    pts[0].vz = p.vz - 2375;
    pts[1].vx = p.vx + 2375;
    pts[1].vy = 2500;
    pts[1].vz = p.vz - 2375;
    pts[2].vx = p.vx + 2375;
    pts[2].vy = 2500;
    pts[2].vz = p.vz - 1750;
    pts[3].vx = p.vx + 2375;
    pts[3].vy = 2500;
    pts[3].vz = p.vz + 1750;
    pts[4].vx = p.vx + 2375;
    pts[4].vy = 2500;
    pts[4].vz = p.vz + 2375;
    pts[5].vx = p.vx + 1750;
    pts[5].vy = 2500;
    pts[5].vz = p.vz + 2375;
    pts[6].vx = p.vx - 1750;
    pts[6].vy = 2500;
    pts[6].vz = p.vz + 2375;
    pts[7].vx = p.vx - 2375;
    pts[7].vy = 2500;
    pts[7].vz = p.vz + 2375;
    pts[8].vx = p.vx - 2375;
    pts[8].vy = 2500;
    pts[8].vz = p.vz + 1750;
    pts[9].vx = p.vx - 2375;
    pts[9].vy = 2500;
    pts[9].vz = p.vz - 1750;
    pts[10].vx = p.vx - 2375;
    pts[10].vy = 2500;
    pts[10].vz = p.vz - 2375;
    pts[11].vx = p.vx - 1750;
    pts[11].vy = 2500;
    pts[11].vz = p.vz - 2375;
    pts[12].vx = p.vx - 500;
    pts[12].vy = 1200;
    pts[12].vz = p.vz - 500;
    pts[13].vx = p.vx + 500;
    pts[13].vy = 1200;
    pts[13].vz = p.vz - 500;
    pts[14].vx = p.vx + 500;
    pts[14].vy = 1200;
    pts[14].vz = p.vz + 500;
    pts[15].vx = p.vx - 500;
    pts[15].vy = 1200;
    pts[15].vz = p.vz + 500;
    pts[16].vx = p.vx + 1625;
    pts[16].vy = 1000;
    pts[16].vz = p.vz - 2500;
    pts[17].vx = p.vx + 2500;
    pts[17].vy = 1000;
    pts[17].vz = p.vz - 2500;
    pts[18].vx = p.vx + 2500;
    pts[18].vy = 1000;
    pts[18].vz = p.vz - 1625;
    pts[19].vx = p.vx + 2500;
    pts[19].vy = 1000;
    pts[19].vz = p.vz + 1625;
    pts[20].vx = p.vx + 2500;
    pts[20].vy = 1000;
    pts[20].vz = p.vz + 2500;
    pts[21].vx = p.vx + 1625;
    pts[21].vy = 1000;
    pts[21].vz = p.vz + 2500;
    pts[22].vx = p.vx - 1625;
    pts[22].vy = 1000;
    pts[22].vz = p.vz + 2500;
    pts[23].vx = p.vx - 2500;
    pts[23].vy = 1000;
    pts[23].vz = p.vz + 2500;
    pts[24].vx = p.vx - 2500;
    pts[24].vy = 1000;
    pts[24].vz = p.vz + 1625;
    pts[25].vx = p.vx - 2500;
    pts[25].vy = 1000;
    pts[25].vz = p.vz - 1625;
    pts[26].vx = p.vx - 2500;
    pts[26].vy = 1000;
    pts[26].vz = p.vz - 2500;
    pts[27].vx = p.vx - 1625;
    pts[27].vy = 1000;
    pts[27].vz = p.vz - 2500;
    pts[28].vx = p.vx - 500;
    pts[28].vy = 600;
    pts[28].vz = p.vz - 500;
    pts[29].vx = p.vx + 500;
    pts[29].vy = 600;
    pts[29].vz = p.vz - 500;
    pts[30].vx = p.vx + 500;
    pts[30].vy = 600;
    pts[30].vz = p.vz + 500;
    pts[31].vx = p.vx - 500;
    pts[31].vy = 600;
    pts[31].vz = p.vz + 500;
    n = 0;
    verts[n++] = pts[0];
    verts[n++] = pts[1];
    verts[n++] = pts[1];
    verts[n++] = pts[2];
    verts[n++] = pts[3];
    verts[n++] = pts[4];
    verts[n++] = pts[4];
    verts[n++] = pts[5];
    verts[n++] = pts[6];
    verts[n++] = pts[7];
    verts[n++] = pts[7];
    verts[n++] = pts[8];
    verts[n++] = pts[9];
    verts[n++] = pts[10];
    verts[n++] = pts[10];
    verts[n++] = pts[11];
    verts[n++] = pts[12];
    verts[n++] = pts[13];
    verts[n++] = pts[13];
    verts[n++] = pts[14];
    verts[n++] = pts[14];
    verts[n++] = pts[15];
    verts[n++] = pts[15];
    verts[n++] = pts[12];
    verts[n++] = pts[0];
    verts[n++] = pts[12];
    verts[n++] = pts[0];
    verts[n++] = pts[14];
    verts[n++] = pts[2];
    verts[n++] = pts[12];
    verts[n++] = pts[2];
    verts[n++] = pts[14];
    verts[n++] = pts[3];
    verts[n++] = pts[13];
    verts[n++] = pts[3];
    verts[n++] = pts[15];
    verts[n++] = pts[5];
    verts[n++] = pts[13];
    verts[n++] = pts[5];
    // The same point either way: this wire is never drawn.
    if (work->w) {
        verts[n] = pts[5];
    } else {
        verts[n] = pts[5];
    }
    n++;
    verts[n++] = pts[6];
    if (work->w) {
        verts[n++] = pts[6];
    } else {
        verts[n++] = pts[14];
    }
    verts[n++] = pts[6];
    verts[n++] = pts[12];
    verts[n++] = pts[8];
    verts[n++] = pts[14];
    verts[n++] = pts[8];
    verts[n++] = pts[12];
    verts[n++] = pts[9];
    verts[n++] = pts[15];
    verts[n++] = pts[9];
    verts[n++] = pts[13];
    verts[n++] = pts[11];
    verts[n++] = pts[13];
    verts[n++] = pts[11];
    verts[n++] = pts[15];
    verts[n++] = pts[16];
    verts[n++] = pts[17];
    verts[n++] = pts[17];
    verts[n++] = pts[18];
    verts[n++] = pts[19];
    verts[n++] = pts[20];
    verts[n++] = pts[20];
    verts[n++] = pts[21];
    verts[n++] = pts[22];
    verts[n++] = pts[23];
    verts[n++] = pts[23];
    verts[n++] = pts[24];
    verts[n++] = pts[25];
    verts[n++] = pts[26];
    verts[n++] = pts[26];
    verts[n++] = pts[27];
    verts[n++] = pts[28];
    verts[n++] = pts[29];
    verts[n++] = pts[29];
    verts[n++] = pts[30];
    verts[n++] = pts[30];
    verts[n++] = pts[31];
    verts[n++] = pts[31];
    verts[n++] = pts[28];
    verts[n++] = pts[16];
    verts[n++] = pts[28];
    verts[n++] = pts[16];
    verts[n++] = pts[30];
    verts[n++] = pts[18];
    verts[n++] = pts[28];
    verts[n++] = pts[18];
    verts[n++] = pts[30];
    verts[n++] = pts[19];
    verts[n++] = pts[29];
    verts[n++] = pts[19];
    verts[n++] = pts[31];
    verts[n++] = pts[21];
    verts[n++] = pts[29];
    verts[n++] = pts[21];
    if (work->w) {
        verts[n++] = pts[21];
    } else {
        verts[n++] = pts[31];
    }
    verts[n++] = pts[22];
    if (work->w) {
        verts[n++] = pts[22];
    } else {
        verts[n++] = pts[30];
    }
    verts[n++] = pts[22];
    verts[n++] = pts[28];
    verts[n++] = pts[24];
    verts[n++] = pts[30];
    verts[n++] = pts[24];
    verts[n++] = pts[28];
    verts[n++] = pts[25];
    verts[n++] = pts[31];
    verts[n++] = pts[25];
    verts[n++] = pts[29];
    verts[n++] = pts[27];
    verts[n++] = pts[29];
    verts[n++] = pts[27];
    verts[n++] = pts[31];
    WIRE_C4(work->center, work->center_light, -20, 0, -100, 2048);
    WIRE_C4(work->c4[0][0], work->c4_light[0][2], 530, 100, -50, 1024);
    WIRE_C4(work->c4[0][1], work->c4_light[0][1], 530, 1200, -50, 1024);
    WIRE_C4(work->c4[0][2], work->c4_light[0][0], 530, 2000, -50, 1024);
    WIRE_C4(work->c4[4][0], work->c4_light[4][2], 500, 100, 520, 512);
    WIRE_C4(work->c4[4][1], work->c4_light[4][1], 500, 1200, 520, 512);
    WIRE_C4(work->c4[4][2], work->c4_light[4][0], 500, 2000, 520, 512);
    WIRE_C4(work->c4[1][0], work->c4_light[1][2], -20, 100, 510, 0);
    WIRE_C4(work->c4[1][1], work->c4_light[1][1], -20, 1200, 510, 0);
    WIRE_C4(work->c4[1][2], work->c4_light[1][0], -20, 2000, 510, 0);
    WIRE_C4(work->c4[6][0], work->c4_light[6][2], -520, 100, 520, 3584);
    WIRE_C4(work->c4[6][1], work->c4_light[6][1], -520, 1200, 520, 3584);
    WIRE_C4(work->c4[6][2], work->c4_light[6][0], -520, 2000, 520, 3584);
    WIRE_C4(work->c4[2][0], work->c4_light[2][2], -540, 100, -100, 3072);
    WIRE_C4(work->c4[2][1], work->c4_light[2][1], -540, 1200, -100, 3072);
    WIRE_C4(work->c4[2][2], work->c4_light[2][0], -540, 2000, -100, 3072);
    WIRE_C4(work->c4[7][0], work->c4_light[7][2], -520, 100, -540, 2560);
    WIRE_C4(work->c4[7][1], work->c4_light[7][1], -520, 1200, -540, 2560);
    WIRE_C4(work->c4[7][2], work->c4_light[7][0], -520, 2000, -540, 2560);
    WIRE_C4(work->c4[3][0], work->c4_light[3][2], -20, 100, -550, 2048);
    WIRE_C4(work->c4[3][1], work->c4_light[3][1], -20, 1200, -550, 2048);
    WIRE_C4(work->c4[3][2], work->c4_light[3][0], -20, 2000, -550, 2048);
    // c4[7]'s lights again: c4_light[5] goes to no object.
    WIRE_C4(work->c4[5][0], work->c4_light[7][2], 540, 100, -540, 1536);
    WIRE_C4(work->c4[5][1], work->c4_light[7][1], 540, 1200, -540, 1536);
    WIRE_C4(work->c4[5][2], work->c4_light[7][0], 540, 2000, -540, 1536);
    work->timer = 0;
    work->state = 0;
    work->map = map;
    work->frames = 0;
    work->push_pos = p;
    work->home = p;
    work->bomb_pos.vx = -2500;
    work->bomb_pos.vy = 10000;
    work->bomb_pos.vz = 6000;
    work->pushed = 0;
    work->push_pos.vy += 3000;
    work->home.vy += 3000;
    if (wire_push_target_init(work) < 0) {
        return -1;
    }
    if (wire_bomb_target_init(work) < 0) {
        return -1;
    }
    return 0;
}

void *wire_new(int name, int map)
{
    wire_work *work;

    work = (wire_work *)actor_new(5, sizeof(wire_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)wire_act, (actor_routine)wire_die, wire_file);
        if (wire_init(work, name, map) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
        work->name = name;
    }
    return work;
}
