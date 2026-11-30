// Lamp: a panel of cols by rows quads, each showing its part of one texture, changed by messages ("on", "off",
// "play") and by its script's procs ("tex" a texture for some frames, "loop", "change" another proc).
#include "sdk.h"
#include "actor.h"
#include "message.h"
#include "dg.h"
#include "chanl.h"
#include "prim.h"
#include "control.h"
#include "geom.h"
#include "gcl.h"
#include "error.h"

typedef struct {
    actor head;
    dg_prim *prim;
    short n;                            // quads
    unsigned char cols;
    unsigned char rows;
    unsigned short name;
    short loops;                        // "loop" passes left, -1 before the first
    unsigned long color;                // each quad's colour and code word
    int wait;                           // frames before the proc goes on; -1 stopped
    unsigned char *procs;               // its procs: 'P', number, length, then the commands
    unsigned char *proc;
    unsigned char *next;                // where it goes on, or 0
    SVECTOR verts[1];                   // 4 per quad
} lamp_work;

// In each stage's data:
extern char lamp_tex_error[];               // "TEX:PARSE ERROR\n"
extern char lamp_file[];                    // "lamp.c"

static __inline__ dg_prim *lamp_get_prim(int flags, int n, int chanl, SVECTOR *v, void *extra)
{
    dg_prim *prim;

    prim = prim_make(flags, n, chanl, v, extra);
    if (prim) {
        chanl_queue_prim(prim);
        prim->groups = GM_CurrentMap;
    }
    return prim;
}

// Each quad its part of the texture code; code 0 hides the panel.
void lamp_set_texture(lamp_work *work, int code)
{
    dg_prim *prim;
    dg_texture *tex;
    POLY_FT4 *pack;
    int b;
    int x;
    int y;
    int u;
    int v;
    int w;
    int h;

    prim = work->prim;
    if (code) {
        tex = text_get(code);
        for (b = 0; b < 2; b++) {
            pack = (POLY_FT4 *)prim->packs[b];
            for (y = 0; y < work->rows; y++) {
                for (x = 0; x < work->cols; x++) {
                    setlen(pack, 9);
                    *(unsigned long *)&pack->r0 = work->color;
                    u = tex->u;
                    w = tex->w + 1;
                    pack->u0 = pack->u2 = u + w * x / work->cols;
                    pack->u1 = pack->u3 = u + w * (x + 1) / work->cols - 1;
                    v = tex->v;
                    h = tex->h + 1;
                    pack->v0 = pack->v1 = v + h * y / work->rows;
                    pack->v2 = pack->v3 = v + h * (y + 1) / work->rows - 1;
                    pack->tpage = tex->tpage;
                    pack->clut = tex->clut;
                    pack++;
                }
            }
        }
        prim->flags &= ~0x100;
    } else {
        prim->flags |= 0x100;
    }
}

// The commands of proc code, or 0.
unsigned char *lamp_find_proc(lamp_work *work, int code)
{
    unsigned char *p;

    p = work->procs;
    while (*p == 'P') {
        if (p[1] == code) {
            return p + 3;
        }
        p = p + p[2] + 2;
    }
    if (*p) {
        assertion_failed(lamp_file, 89);
    }
    return 0;
}

void lamp_play(lamp_work *work, int code)
{
    work->next = work->proc = lamp_find_proc(work, code);
    work->wait = 0;
    work->loops = -1;
}

void lamp_messages(lamp_work *work)
{
    message *msg;
    int n;

    n = message_receive(work->name, &msg);
    for (; n > 0; n--) {
        switch (msg->data[0]) {
        case 0x0E4E:                    // "on"
            lamp_set_texture(work, msg->data[1]);
            work->next = 0;
            break;
        case 0xC927:                    // "off"
            lamp_set_texture(work, 0);
            work->next = 0;
            break;
        case 0xBCD2:                    // "play"
            lamp_play(work, msg->data[1]);
            break;
        }
        msg++;
    }
}

// The proc from where it stopped, to its next wait. "change" runs on into the error (no break).
void lamp_run(lamp_work *work)
{
    int count;
    int code;
    int time;

    if (!work->next) {
        work->wait = -1;
        return;
    }
    GCL_SetArgTop(work->next);
    while (parse_next()) {
        switch (parse_int(parse_next())) {
        case 0xDD19:                    // "tex" code frames
            code = parse_int(parse_next());
            time = parse_int(parse_next());
            lamp_set_texture(work, code);
            work->wait = time;
            work->next = parse_next();
            return;
        case 0xCA87:                    // "loop" [count]: none or 0 for ever
            if (parse_next()) {
                count = parse_int(parse_next());
            } else {
                count = 0;
            }
            if (work->loops < 0) {
                work->loops = count;
            } else if (count > 0) {
                if (--work->loops < 2) {
                    work->wait = -1;
                    work->next = 0;
                    return;
                }
            }
            GCL_SetArgTop(work->proc);
            break;
        case 0x11F8:                    // "change" proc
            lamp_play(work, parse_int(parse_next()));
            GCL_SetArgTop(work->next);
        default:
            printf(lamp_tex_error);
            *(int *)1 = 0;
        }
    }
}

void lamp_act(lamp_work *work)
{
    lamp_messages(work);
    if (work->wait >= 0) {
        if (work->wait > 0) {
            work->wait--;
        } else {
            lamp_run(work);
        }
    }
}

void lamp_die(lamp_work *work)
{
    dg_prim *prim;

    prim = work->prim;
    if (prim) {
        chanl_dequeue_prim(prim);
        prim_free(prim);
    }
}

// The quads' corners: w by h about the middle, cols by rows of them, top row first.
void lamp_make_verts(SVECTOR *v, int w, int h, int cols, int rows)
{
    int step_x;
    int step_y;
    int x;
    int y;
    int i;
    int j;

    step_x = w / cols;
    y = h / 2;
    step_y = h / rows;
    for (j = 0; j < rows; j++) {
        x = -w / 2;
        for (i = 0; i < cols; i++) {
            v[0].vx = x;
            v[2].vx = x;
            v[1].vx = x + step_x;
            v[3].vx = x + step_x;
            v[0].vy = y;
            v[1].vy = y;
            v[2].vy = y - step_y;
            v[3].vy = y - step_y;
            x += step_x;
            v += 4;
        }
        y -= step_y;
    }
}

// The script's arguments: place, turn, width, height, ordering offset. 0 on failure.
int lamp_init(lamp_work *work, int where, int name, int cols, int rows)
{
    MATRIX m;
    SVECTOR pos;
    SVECTOR rot;
    int w;
    int h;
    int ot;
    int code;
    int kind;
    unsigned long color;
    dg_prim *prim;
    int n;

    GM_CurrentMap = where;
    parse_vector(parse_next(), (short *)&pos);
    parse_vector(parse_next(), (short *)&rot);
    w = parse_next_int();
    h = parse_next_int();
    ot = parse_next_int();
    if (parse_next()) {
        assertion_failed(lamp_file, 261);
    }
    work->name = name;
    work->proc = 0;
    work->next = 0;
    work->wait = -1;
    work->procs = parse_arg_top;
    if (GCL_GetOption('I')) {
        code = parse_next_int();
    } else {
        code = 0;
    }
    kind = 4114;
    if (GCL_GetOption('T')) {
        kind = 18;
    }
    if (GCL_GetOption('R')) {
        color = parse_next_int();
    } else {
        color = 0x1808080;
    }
    work->color = color | 0x2C000000;
    if (GCL_GetOption('S')) {
        work->color |= 0x2000000;
    }
    n = cols * rows;
    prim = lamp_get_prim(kind, n, 0, work->verts, 0);
    work->prim = prim;
    work->n = n;
    if (!prim) {
        return 0;
    }
    RotMatrix(&rot, &m);
    m.t[0] = pos.vx;
    m.t[1] = pos.vy;
    m.t[2] = pos.vz;
    geom_set_matrix(&m);
    geom_read_matrix_2(&prim->world);
    prim->ot_offset = ot;
    work->cols = cols;
    work->rows = rows;
    lamp_set_texture(work, code);
    lamp_make_verts(work->verts, w, h, cols, rows);
    return 1;
}

// The script's argument position is put back after 'D' for the init.
void *lamp_new(int name, int where)
{
    lamp_work *work;
    unsigned char *top;
    int cols;
    int rows;

    top = parse_arg_top;
    if (GCL_GetOption('D')) {
        cols = parse_next_int();
        rows = parse_next_int();
    } else {
        cols = rows = 1;
    }
    parse_arg_top = top;
    work = actor_new(5, cols * rows * 32 + 64);
    if (work) {
        actor_set_routines(&work->head, (actor_routine)lamp_act, (actor_routine)lamp_die, lamp_file);
        if (!lamp_init(work, where, name, cols, rows)) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}
