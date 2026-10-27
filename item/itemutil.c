// Helpers of the items' files (0x80062E60-0x800633C8): two named textures swapped, the body's part 6 changed and
// put back, and an object's packets given one colour or the screen as their texture (kogaku2.c). The name is ours.

#include "sdk.h"
#include "dg.h"
#include "object.h"
#include "opack.h"
#include "gvd.h"
#include "util.h"
#include "itemutil.h"

// A texture's record after its code (5 halfwords).
void itemutil_copy_texture(unsigned short *from, unsigned short *to)
{
    unsigned short i;

    for (i = 0; i < 5; i++) {
        *to++ = *from++;
    }
}

// The two named textures change places; each keeps its code.
void itemutil_swap_textures(char *a, char *b)
{
    dg_texture *ta;
    dg_texture *tb;
    unsigned short keep[5];

    ta = text_get(name_code(a));
    tb = text_get(name_code(b));
    itemutil_copy_texture((unsigned short *)ta + 1, keep);
    itemutil_copy_texture((unsigned short *)tb + 1, (unsigned short *)ta + 1);
    itemutil_copy_texture(keep, (unsigned short *)tb + 1);
}

// With 7 parts or more: part 6's polygon count and depth offset kept, its packets freed, and 1 and -30000 set.
void itemutil_part6_set(gm_object *body, short *polys, short *ot_offset)
{
    if (body->objs->n_parts >= 7) {
        *polys = body->objs->parts[6].polys;
        *ot_offset = body->objs->parts[6].ot_offset;
        opack_free(&body->objs->parts[6], 0);
        opack_free(&body->objs->parts[6], 1);
        body->objs->parts[6].polys = 1;
        body->objs->parts[6].ot_offset = -30000;
    }
}

// Part 6 as itemutil_part6_set kept it, its packets freed.
void itemutil_part6_restore(gm_object *body, short *polys, short *ot_offset)
{
    if (body->objs->n_parts >= 7) {
        body->objs->parts[6].polys = *polys;
        body->objs->parts[6].ot_offset = *ot_offset;
        opack_free(&body->objs->parts[6], 0);
        opack_free(&body->objs->parts[6], 1);
    }
}

// Every packet of both buffers given the colour word (code included). With check, a part whose first packet has it
// already ends that buffer's pass (the part is not stepped past).
void itemutil_set_colors(dg_obj *obj, int color, int check)
{
    int i;
    int n;
    int k;
    dg_part *part;
    dg_part *p;
    POLY_GT4 *pack;

    for (i = 0; i < 2; i++) {
        part = obj->parts;
        for (n = obj->n_parts; n > 0; n--) {
            pack = part->packs[i];
            if (pack) {
                if (check && *(int *)&pack->r0 == color) {
                    continue;
                }
                for (p = part; p; p = p->next) {
                    for (k = p->polys; k > 0; k--) {
                        *(int *)&pack->r0 = color;
                        *(int *)&pack->r1 = color;
                        *(int *)&pack->r2 = color;
                        *(int *)&pack->r3 = color;
                        pack++;
                    }
                }
            }
            part++;
        }
    }
}

// A screen point's place in the screen as a texture: u = x - x / 4 + 160 (0 to 319), v = y + 112 (0 to 223).
// Nonzero when u is 256 or more.
int itemutil_screen_uv(short *xy, unsigned char *uv)
{
    int t;
    int u;
    int v;

    // t apart: in one expression the compiler regroups the sum.
    t = xy[0] / 4 - 160;
    u = xy[0] - t;
    if (u < 0) {
        u = 0;
    }
    if (u >= 320) {
        u = 319;
    }
    uv[0] = u;
    v = xy[1] + 112;
    if (v < 0) {
        v = 0;
    }
    if (v >= 224) {
        v = 223;
    }
    uv[1] = v;
    return u >= 256;
}

// n packets textured from the other buffer, the frame shown (texture page 261 while buffer 0 is drawn, else 256);
// one with a point at u 256 or more takes the next page, its u less 64. A packet with no length in its tag is left.
// Returns the packet after them.
POLY_GT4 *itemutil_screen_texture(POLY_GT4 *pack, int n)
{
    int tpage;
    int far;

    tpage = 261;
    if (gv_buffer) {
        tpage = 256;
    }
    while (--n >= 0) {
        if (pack->tag & 0xFF000000) {
            far = itemutil_screen_uv(&pack->x0, &pack->u0);
            far |= itemutil_screen_uv(&pack->x1, &pack->u1);
            far |= itemutil_screen_uv(&pack->x2, &pack->u2);
            far |= itemutil_screen_uv(&pack->x3, &pack->u3);
            if (far) {
                pack->tpage = tpage + 1;
                pack->u0 -= 64;
                pack->u1 -= 64;
                pack->u2 -= 64;
                pack->u3 -= 64;
            } else {
                pack->tpage = tpage;
            }
        }
        pack++;
    }
    return pack;
}

// The same for the packets whose first point is below y; one not yet in 15-bit texture mode is first given the
// colour 0x808080.
POLY_GT4 *itemutil_screen_texture_below(POLY_GT4 *pack, int n, int y)
{
    int tpage;
    int far;

    tpage = 261;
    if (gv_buffer) {
        tpage = 256;
    }
    while (--n >= 0) {
        if (pack->y0 > y) {
            if ((pack->tpage & 0x180) != 256) {
                *(int *)&pack->r0 = 0x3C808080;
                *(int *)&pack->r1 = 0x3C808080;
                *(int *)&pack->r2 = 0x3C808080;
                *(int *)&pack->r3 = 0x3C808080;
            }
            if (pack->tag & 0xFF000000) {
                far = itemutil_screen_uv(&pack->x0, &pack->u0);
                far |= itemutil_screen_uv(&pack->x1, &pack->u1);
                far |= itemutil_screen_uv(&pack->x2, &pack->u2);
                far |= itemutil_screen_uv(&pack->x3, &pack->u3);
                if (far) {
                    pack->tpage = tpage + 1;
                    pack->u0 -= 64;
                    pack->u1 -= 64;
                    pack->u2 -= 64;
                    pack->u3 -= 64;
                } else {
                    pack->tpage = tpage;
                }
            }
        }
        pack++;
    }
    return pack;
}
