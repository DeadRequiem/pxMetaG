// A VR stage's text window: a framed box opens out, writes the 'b' lines two letters a frame, a page at a time,
// waits for 0x3213 and closes. A button skips it, running 'p'.
#include "sdk.h"
#include "actor.h"
#include "message.h"
#include "pad.h"
#include "gcl.h"
#include "mem.h"
#include "sound.h"
#include "textfont.h"

typedef struct {
    actor head;
    RECT text;                          // 'm': the text's place from the window's corner, and its size
    RECT win;                           // 'w': the window (0, 0, 256, 13)
    short count;                        // frames, or letters while writing (two a frame)
    int line;                           // the page's first line
    unsigned char state;                // 0 shown, waiting for 0x3213; 1, 2 opening; 3 writing; 4, 5 closing; 6 ending
    int proc;                           // 'p': run when a button skips the window
    unsigned char n_lines;              // 'i'
    char *lines[16];                    // 'b'
    unsigned short name;
    unsigned short clut;
    font_text font;
    SPRT sprts[2];                      // the text, per buffer
    TILE tiles[2];                      // the box
    LINE_F3 tops[2];                    // its top and right edges
    LINE_F3 bottoms[2];                 // its left and bottom edges
    DR_TPAGE tpages[2];
    int rows;                           // lines a page holds (18 pixels each)
    int f170;                           // not touched in this file
    RECT font_rect;                     // the text's pixels in VRAM
    int reset;                          // 'f': the VRAM places start over when it ends
    int shown;                          // letters of the line shown, where the next frame's check starts; while
                                        // checking, not 0 inside a two-byte character
    unsigned char *font_buf;
} vrwindow_work;

extern int GM_CurrentMap;
extern int gv_buffer;
extern unsigned long *D_800B4358[2];    // chanl_channels[2].ot
// In each stage's data:
extern int vrwindow_vram_x;             // 896: the next window's pixels
extern int vrwindow_vram_y;             // 256, then down by each window's height
extern int vrwindow_clut_x;             // 896, then 16 on for each window's palette (960 after a reset)
extern int vrwindow_clut_y;             // 510
extern char vrwindow_no_vram_text[];    // "vrwindow: Can't alloc !! \n"
extern char vrwindow_file[];            // "vrwindow.c"
extern char vrwindow_text[100];         // the line being written

// The box's packets at r for this frame's buffer.
// Not built: kept as assembly until it matches (open-items.md).
void vrwindow_set_frame(vrwindow_work *work, RECT *r)
{
    int buf;

    buf = gv_buffer;
    work->tiles[buf].x0 = r->x;
    work->tiles[buf].y0 = r->y;
    work->tiles[buf].w = r->w;
    work->tiles[buf].h = r->h;
    work->tops[buf].x0 = r->x;
    work->tops[buf].y0 = r->y;
    work->tops[buf].x1 = r->x + r->w;
    work->tops[buf].y1 = r->y;
    work->tops[buf].x2 = r->x + r->w;
    work->tops[buf].y2 = r->y + r->h;
    work->bottoms[buf].x0 = r->x;
    work->bottoms[buf].y0 = r->y;
    work->bottoms[buf].x1 = r->x;
    work->bottoms[buf].y1 = r->y + r->h;
    work->bottoms[buf].x2 = r->x + r->w;
    work->bottoms[buf].y2 = r->y + r->h;
}

// 1 on the message 0x3213.
int vrwindow_messages(vrwindow_work *work)
{
    message *msg;
    int n;

    n = message_receive(work->name, &msg);
    while (n > 0) {
        n--;
        if (msg->data[0] == 0x3213) {
            return 1;
        }
        msg++;
    }
    return 0;
}

// Any of the buttons 0xF0F0 held on the first pad (pads[2]) closes the window at once, running 'p'.
void vrwindow_skip(vrwindow_work *work)
{
    if (pads[2].status & 0xF0F0) {
        if (work->proc) {
            GCL_ExecProc(work->proc, 0);
        }
        sound_play_with(0, 63, 182);
        switch (work->state) {
        case 1:
            work->state = 5;
            work->count = 4 - work->count;
            break;
        case 2:
            work->state = 4;
            work->count = 4 - work->count;
            break;
        case 0:
        case 3:
            work->state = 4;
            work->count = 0;
            break;
        }
    }
}

// The page from work->line with count letters written; 0 once the page is full or the lines run out.
int vrwindow_print(vrwindow_work *work, int count)
{
    int i;
    int len;
    int k;

    font_clear(&work->font);
    for (i = 0; i < work->rows; i++) {
        if (i >= work->n_lines) {
            break;
        }
        len = strlen(work->lines[work->line + i]);
        if (count < len) {
            strncpy(vrwindow_text, work->lines[work->line + i], count);
            k = work->shown;
            work->shown = 0;
            for (; k < count; k++) {
                if (work->shown || (vrwindow_text[k] >= ' ' && vrwindow_text[k] <= '~')) {
                    work->shown = 0;
                } else {
                    work->shown = count;
                }
            }
            if (count && work->shown) {
                vrwindow_text[count - 1] = 0;
                work->shown = count - 1;
            } else {
                vrwindow_text[count] = 0;
                work->shown = count;
            }
            if (work->shown && vrwindow_text[work->shown - 1] != ' ') {
                sound_play_with(0, 63, 196);
            }
            font_draw(&work->font, 0, i * 18, (unsigned char *)vrwindow_text, work->font.palette);
            font_upload(&work->font);
            break;
        }
        font_draw(&work->font, 0, i * 18, (unsigned char *)work->lines[work->line + i], work->font.palette);
        font_upload(&work->font);
        count -= len;
        work->shown = 0;
    }
    if (i == work->rows || i == work->n_lines) {
        return 0;
    }
    return 1;
}

void vrwindow_act(vrwindow_work *work)
{
    RECT r;

    switch (work->state) {
    case 0:
        if (vrwindow_messages(work)) {
            work->state = 4;
        }
        addPrim(D_800B4358[gv_buffer], &work->sprts[gv_buffer]);
        vrwindow_skip(work);
        break;
    case 1:
        r.w = work->win.w * work->count / 5;
        r.h = 1;
        r.x = work->win.x + (work->win.w - r.w) / 2;
        r.y = work->win.y + work->win.h / 2;
        vrwindow_set_frame(work, &r);
        if (++work->count == 5) {
            work->state = 2;
            work->count = 0;
        }
        vrwindow_skip(work);
        break;
    case 2:
        r.w = work->win.w;
        r.h = work->win.h * work->count / 4;
        r.x = work->win.x;
        r.y = work->win.y + (work->win.h - r.h) / 2;
        vrwindow_set_frame(work, &r);
        if (++work->count == 5) {
            work->state = 3;
            work->count = 0;
        }
        vrwindow_skip(work);
        break;
    case 3:
        work->count += 2;
        if (!vrwindow_print(work, work->count)) {
            work->count -= strlen(work->lines[work->line]) * 2;
            work->shown = 0;
            if (work->line++ + work->rows >= work->n_lines) {
                work->state = 0;
                work->count = 0;
            }
        }
        vrwindow_set_frame(work, &work->win);
        addPrim(D_800B4358[gv_buffer], &work->sprts[gv_buffer]);
        vrwindow_skip(work);
        break;
    case 4:
        r.w = work->win.w;
        r.h = work->win.h * (4 - work->count) / 4;
        r.x = work->win.x;
        r.y = work->win.y + (work->win.h - r.h) / 2;
        vrwindow_set_frame(work, &r);
        if (++work->count == 5) {
            work->state = 5;
            work->count = 0;
        }
        break;
    case 5:
        r.w = work->win.w * (4 - work->count) / 4;
        r.h = 1;
        r.x = work->win.x + (work->win.w - r.w) / 2;
        r.y = work->win.y + work->win.h / 2;
        vrwindow_set_frame(work, &r);
        if (++work->count == 5) {
            work->state = 6;
            work->count = 0;
        }
        break;
    case 6:
        if (++work->count == 3) {
            GV_DestroyActor(&work->head);
        }
        return;
    }
    addPrim(D_800B4358[gv_buffer], &work->tops[gv_buffer]);
    addPrim(D_800B4358[gv_buffer], &work->bottoms[gv_buffer]);
    addPrim(D_800B4358[gv_buffer], &work->tiles[gv_buffer]);
    addPrim(D_800B4358[gv_buffer], &work->tpages[gv_buffer]);
}

void vrwindow_reset_vram(RECT *r);

void vrwindow_die(vrwindow_work *work)
{
    if (work->reset) {
        vrwindow_reset_vram(&work->font_rect);
    }
    mem_free_area2((char *)work->font_buf);
}

// The text's place in VRAM, the next free one; the next goes below by the window's height.
void vrwindow_font_rect(vrwindow_work *work, RECT *r)
{
    int x;
    int y;

    x = vrwindow_vram_x;
    y = vrwindow_vram_y;
    r->x = x;
    r->y = y;
    r->w = work->text.w / 4;
    r->h = work->text.h;
    vrwindow_vram_y = y + work->win.h;
    if (vrwindow_vram_y > 512) {
        printf(vrwindow_no_vram_text);
    }
}

// r is not used.
void vrwindow_reset_vram(RECT *r)
{
    vrwindow_vram_y = 256;
    vrwindow_clut_x = 960;
}

unsigned short vrwindow_clut(RECT *r)
{
    int x;
    int y;

    x = vrwindow_clut_x;
    y = vrwindow_clut_y;
    r->w = 16;
    r->h = 1;
    r->y = y;
    r->x = x;
    vrwindow_clut_x = x + 16;
    return getClut(r->x, r->y);
}

// w and h are not used.
void vrwindow_init_font(font_text *f, int w, int h, vrwindow_work *work)
{
    RECT *r;
    RECT clut;
    unsigned char *buf;

    r = &work->font_rect;
    vrwindow_font_rect(work, r);
    ClearImage(r, 0, 0, 0);
    work->clut = vrwindow_clut(&clut);
    font_open(f, r, clut.x, clut.y);
    font_layout(f, -1, -1, 0, 6, 2, 0);
    buf = mem_alloc_area2(font_buffer_size(f));
    work->font_buf = buf;
    font_set_buffer(f, buf);
    font_set_color(f, 0, 0x6739, 0);
    font_upload_clut(f);
}

// Not built: kept as assembly until it matches (open-items.md).
int vrwindow_init(vrwindow_work *work, int map)
{
    int i;

    GM_CurrentMap = map;
    vrwindow_init_font(&work->font, work->text.w, work->text.h + 18, work);
    for (i = 0; i < 2; i++) {
        setlen(&work->tpages[i], 1);
        work->tpages[i].code[0] = 0xE100041E;
        *(long *)&work->sprts[i].r0 = 0x808080;
        *(long *)&work->sprts[i].x0 = *(long *)&work->text.x;
        *(long *)&work->sprts[i].w = *(long *)&work->text.w;
        setlen(&work->sprts[i], 4);
        setcode(&work->sprts[i], 0x64);
        work->sprts[i].u0 = (work->font_rect.x - 896) * 4;
        work->sprts[i].v0 = work->font_rect.y;
        work->sprts[i].clut = work->clut;
        setlen(&work->tiles[i], 3);
        setcode(&work->tiles[i], 0x60);
        setRGB0(&work->tiles[i], 0, 0, 0);
        work->tiles[i].x0 = work->win.x;
        work->tiles[i].y0 = work->win.y;
        work->tiles[i].w = work->win.w;
        work->tiles[i].h = work->win.h;
        setSemiTrans(&work->tiles[i], 1);
        setlen(&work->tops[i], 5);
        setcode(&work->tops[i], 0x48);
        work->tops[i].pad = 0x55555555;
        setlen(&work->bottoms[i], 5);
        setcode(&work->bottoms[i], 0x48);
        work->bottoms[i].pad = 0x55555555;
        setRGB0(&work->tops[i], 64, 64, 64);
        setRGB0(&work->bottoms[i], 64, 64, 64);
        work->shown = 0;
    }
    return 0;
}

// 'i' must be given; 'm' defaults to the window.
void *vrwindow_new(int name, int map)
{
    vrwindow_work *work;
    int i;

    work = actor_new(2, sizeof(vrwindow_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)vrwindow_act, (actor_routine)vrwindow_die, vrwindow_file);
        work->state = 1;
        work->count = 0;
        work->line = 0;
        sound_play_with(0, 63, 181);
        if (GCL_GetOption('w')) {
            work->win.x = parse_int(parse_next());
            work->win.y = parse_int(parse_next());
            work->win.w = parse_int(parse_next());
            work->win.h = parse_int(parse_next());
        } else {
            work->win.w = 256;
            work->win.x = 0;
            work->win.y = 0;
            work->win.h = 13;
        }
        if (GCL_GetOption('m')) {
            work->text.x = work->win.x + parse_int(parse_next());
            work->text.y = work->win.y + parse_int(parse_next());
            work->text.w = parse_int(parse_next());
            work->text.h = parse_int(parse_next());
        } else {
            work->text.x = work->win.x;
            work->text.y = work->win.y;
            work->text.w = work->win.w;
            work->text.h = work->win.h;
        }
        if (GCL_GetOption('p')) {
            work->proc = parse_int(parse_next());
        } else {
            work->proc = 0;
        }
        if (GCL_GetOption('f')) {
            work->reset = 1;
        } else {
            work->reset = 0;
        }
        work->rows = (short)(work->text.h / 18);
        work->n_lines = parse_int(GCL_GetOption('i'));
        if (GCL_GetOption('b')) {
            for (i = 0; i < work->n_lines; i++) {
                if (!(work->lines[i] = parse_string(parse_next()))) {
                    break;
                }
            }
        }
        work->name = name;
        if (vrwindow_init(work, map) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}
