// The message box: one line of text over the game, outlined in black (the subtitles outside the codec, the pause
// screen's, the script's jimaku command and the demo's).
#include "sdk.h"
#include "actor.h"
#include "chanl.h"
#include "gcl.h"
#include "menuman.h"
#include "menufont.h"
#include "menupanel.h"
#include "pad.h"
#include "resident.h"
#include "textfont.h"

typedef struct {
    unsigned char shown;
    unsigned char kind;                 // 0 a message (var_link[2] bit 0x4000 hides it), 1 the pause screen's, 2 long
    short timer;                        // frames left; -1 until the circle button
    short x, y, w, h;                   // the text's sprite
    font_text font;
    char *text;                         // printed at the next frame
    int proc;                           // run when the circle button closes it (-1 none)
    unsigned char *next;                // the jimaku command's further texts, one a press
} jimaku_box;

// The black copies' offsets, x and y. Declared without a size first, then sized by its values: so it goes to
// .data, not the small data.
extern signed char jimaku_outline[];
signed char jimaku_outline[] = {-1, 0, 1, 0, 0, 1, 0, -1};

jimaku_box jimaku;
unsigned short *jimaku_font_buf;

// Each frame (menuman_act): the box's text, outlined, with the pause screen's title and shade; the circle button
// or the timer closes it. A text waiting is printed and shown at the next frame.
void jimaku_draw(menu_work *work, unsigned long *ot)
{
    SPRT *s;
    unsigned char *p;
    SPRT *o;
    DR_TPAGE *tp;
    menu_text title;
    int i;
    int y;

    if (work->f2B & 0xFE) {
        jimaku.text = 0;
        jimaku.shown = 0;
        return;
    }
    if (jimaku.shown == 1) {
        if (jimaku.kind != 0 || !(var_link[2] & 0x4000)) {
            p = work->prims->next;
            work->prims->next = p + sizeof(SPRT);
            s = (SPRT *)p;
            *(unsigned long *)&s->r0 = 0x808080;
            *(long *)&s->x0 = *(long *)&jimaku.x;
            *(long *)&s->w = *(long *)&jimaku.w;
            setlen(s, 4);
            s->u0 = 0;
            s->v0 = 0;
            s->clut = 32700;
            setcode(s, 0x64);
            addPrim(ot, s);
            for (i = 0; i < 8; i += 2) {
                o = (SPRT *)work->prims->next;
                work->prims->next += sizeof(SPRT);
                *o = *s;
                *(unsigned long *)&o->r0 = 0x64000000;
                o->x0 += jimaku_outline[i];
                o->y0 += jimaku_outline[i + 1];
                addPrim(ot, o);
            }
        }
        if (jimaku.kind == 1) {
            title.color = 0x64C8C8C8;
            title.flags = 18;
            title.x = 160;
            title.y = 80;
            menu_draw_large(work->prims, &title, "PAUSE");
            menu_tile(work->prims, 0, 0, 320, 224, 0)->code |= 2;
        }
        tp = (DR_TPAGE *)work->prims->next;
        work->prims->next += sizeof(DR_TPAGE);
        setlen(tp, 1);
        tp->code[0] = 0xE100041F;
        addPrim(ot, tp);
        if (jimaku.timer == -1) {
            if (pads[0].press & 0x20) {
                jimaku.shown = 0;
                if (jimaku.next) {
                    jimaku.text = parse_string(jimaku.next);
                    jimaku.next = parse_next();
                    return;
                }
                actor_pause_mask &= ~1;
                chanl_resume_render();
                jimaku.timer = 1;
                if (jimaku.proc != -1) {
                    GCL_ExecProc(jimaku.proc, 0);
                }
            }
        } else if (jimaku.timer > 0) {
            if (--jimaku.timer <= 0) {
                jimaku.shown = 0;
            }
        }
    }
    if (jimaku.text) {
        if (jimaku.kind == 1) {
            y = 112;
        } else {
            y = 204;
        }
        font_print(&jimaku.font, (unsigned char *)jimaku.text);
        font_upload(&jimaku.font);
        font_upload_clut(&jimaku.font);
        jimaku.w = 256;
        jimaku.text = 0;
        jimaku.shown = 1;
        jimaku.x = (320 - jimaku.font.widest) / 2;
        jimaku.h = jimaku.font.bottom;
        jimaku.y = y - jimaku.h / 2;
    }
}

// A text window for messages: 64 by 38 halfwords of VRAM at (960, 256), its palettes at (960, 510), its buffer in
// resident memory.
void jimaku_font_init(font_text *f)
{
    RECT area;

    area.x = 960;
    area.y = 256;
    area.w = 64;
    area.h = 38;
    font_open(f, &area, 960, 510);
    font_layout(f, -1, -1, 0, 4, 2, 0);
    printf("jimaku_font_buffer_size %d\n", font_buffer_size(f));
    jimaku_font_buf = (unsigned short *)resident_alloc(font_buffer_size(f));
    font_set_buffer(f, (unsigned char *)jimaku_font_buf);
    font_set_color(f, 0, 0x6739, 0);
    font_upload_clut(f);
}

void jimaku_init(menu_work *work)
{
    jimaku_font_init(&jimaku.font);
}

// Shows a text for that many frames (0 until closed, -1 until the circle button; above 10000 even when messages
// are hidden).
void jimaku_set(char *text, int timer)
{
    jimaku.timer = timer;
    jimaku.shown = 0;
    jimaku.text = text;
    jimaku.kind = timer > 10000 ? 2 : 0;
}

void jimaku_close(void)
{
    jimaku.shown = 0;
    jimaku.font.flags &= 0x7F;
}

// The pause screen's text (gamed_pause).
void jimaku_pause(char *text)
{
    jimaku_set(text, 0);
    jimaku.kind = 1;
}

// A text that stops the game until the circle button, then runs proc (the demo command's).
void jimaku_wait(char *text, int proc)
{
    jimaku_set(text, -1);
    jimaku.proc = proc;
    actor_pause_mask |= 1;
    chanl_stop_render();
}

// The jimaku command: its texts one a press, the game stopped, then its e option's procedure.
void jimaku_command(void)
{
    char *text;

    text = parse_string(parse_next());
    jimaku.next = parse_next();
    jimaku_set(text, -1);
    if (GCL_GetOption('e')) {
        jimaku.proc = parse_int(parse_next());
    } else {
        jimaku.proc = -1;
    }
    actor_pause_mask |= 1;
    chanl_stop_render();
}
