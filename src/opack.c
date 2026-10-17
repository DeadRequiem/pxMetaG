// Object packets: one POLY_GT4 per polygon of a part and the parts chained after it, per buffer, owned memory
// in that buffer's area (mem_compact moves them and updates packs[buffer]).
#include "sdk.h"
#include "dg.h"
#include "mem.h"
#include "error.h"
#include "opack.h"

// What texture code 0 resolves to (text_get is never called for it).
dg_texture opack_no_texture = {0};

int opack_alloc(dg_part *part, int buffer)
{
    dg_part *p;
    int n;

    n = 0;
    for (p = part; p; p = p->next) {
        n += p->polys;
    }
    if (!mem_alloc_for(buffer, n * sizeof(POLY_GT4), (int)&part->packs[buffer])) {
        return -1;
    }
    return 0;
}

void opack_init(dg_part *part, int buffer)
{
    POLY_GT4 *pack;
    unsigned long color;
    int n;

    if (!(part->model->flags & 2)) {
        color = 0x3C808080;
    } else {
        color = 0x3E808080;
    }
    pack = part->packs[buffer];
    for (; part; part = part->next) {
        for (n = part->polys; n > 0; n--) {
            setPolyGT4(pack);
            *(unsigned long *)&pack->r0 = color;
            *(unsigned long *)&pack->r1 = color;
            *(unsigned long *)&pack->r2 = color;
            *(unsigned long *)&pack->r3 = color;
            pack++;
        }
    }
}

// Model uv/colour corners are in order 0, 1, 3, 2; the packet's are 0, 1, 2, 3.
void opack_set_textures(dg_part *part, int buffer)
{
    POLY_GT4 *pack;
    dg_texture *tex;
    dg_model *m;
    unsigned short *code;
    unsigned char *uv;
    unsigned short c, last;
    int n;
    int u, v, w, h;

    pack = part->packs[buffer];
    if (!pack) {
        return;
    }
    tex = &opack_no_texture;
    last = 0;
    for (; part; part = part->next) {
        m = part->model;
        if (!m) {
            assertion_failed("opack.c", 185);
        }
        code = m->textures;
        uv = m->uvs;
        if (!code || !uv) {
            assertion_failed("opack.c", 188);
        }
        for (n = part->polys; n > 0; n--) {
            c = *code++;
            if (c != last) {
                last = c;
                tex = text_get(c);
            }
            u = tex->u;
            v = tex->v;
            w = tex->w + 1;
            h = tex->h + 1;
            pack->u0 = uv[0] * w / 256 + u;
            pack->v0 = uv[1] * h / 256 + v;
            pack->u1 = uv[2] * w / 256 + u;
            pack->v1 = uv[3] * h / 256 + v;
            pack->u2 = uv[6] * w / 256 + u;
            pack->v2 = uv[7] * h / 256 + v;
            pack->u3 = uv[4] * w / 256 + u;
            pack->v3 = uv[5] * h / 256 + v;
            pack->tpage = tex->tpage;
            pack->clut = tex->clut;
            pack++;
            uv += 8;
        }
    }
}

// A part without colours does not advance pack: the next part's colours land on its packets.
void opack_set_colors(dg_part *part, int buffer)
{
    POLY_GT4 *pack;
    unsigned long *color;
    unsigned long c0, c1, c2, c3;
    int n;

    pack = part->packs[buffer];
    if (!pack) {
        return;
    }
    for (; part; part = part->next) {
        if (!part->model) {
            assertion_failed("opack.c", 229);
        }
        color = part->colors;
        if (color) {
            for (n = part->polys; n > 0; n--) {
                c0 = color[0];
                c1 = color[1];
                *(unsigned long *)&pack->r0 = c0;
                *(unsigned long *)&pack->r1 = c1;
                c3 = color[3];
                c2 = color[2];
                *(unsigned long *)&pack->r2 = c3;
                *(unsigned long *)&pack->r3 = c2;
                pack++;
                color += 4;
            }
        }
    }
}

// flags 1: texture points, 2: colours. -1 when out of memory.
int DG_MakeObjPacket(dg_part *part, int buffer, int flags)
{
    if (opack_alloc(part, buffer) < 0) {
        print_error("Failed in DG_MakeObjPacket\n", 0);
        return -1;
    }
    opack_init(part, buffer);
    if (flags & 1) {
        opack_set_textures(part, buffer);
    }
    if (flags & 2) {
        opack_set_colors(part, buffer);
    }
    return 0;
}

void opack_free(dg_part *part, int buffer)
{
    POLY_GT4 **p;

    p = &part->packs[buffer];
    if (*p) {
        GV_FreeMemory2(buffer, (char **)p);
        *p = 0;
    }
}

int opack_make_obj(dg_obj *obj, int buffer)
{
    dg_part *part;
    int n, flags;

    n = obj->n_parts;
    flags = obj->flags;
    part = obj->parts;
    for (; n > 0; n--, part++) {
        if (!part->packs[buffer]) {
            if (DG_MakeObjPacket(part, buffer, flags) < 0) {
                return -1;
            }
        }
    }
    return 0;
}

void opack_free_obj(dg_obj *obj, int buffer)
{
    dg_part *part;
    int n;

    n = obj->n_parts;
    part = obj->parts;
    for (; n > 0; n--, part++) {
        opack_free(part, buffer);
    }
}
