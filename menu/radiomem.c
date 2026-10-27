// The codec's memory: frequencies kept with the names of who answers (the script's radio m), shown as a list in the
// codec to call one.
#include "sdk.h"
#include "mem.h"
#include "menuman.h"
#include "menufont.h"
#include "radio.h"
#include "textfont.h"
#include "sound.h"
#include "error.h"
#include "pad.h"
#include "gvd.h"

// A frequency kept, 0 a free entry.
typedef struct {
    short freq;
    char name[18];
} rmem_entry;

// The list shown: the entries kept, two to a row, eight rows at a time.
typedef struct {
    short cur;
    short top;                          // the first shown, always even
    short count;
    short dir;                          // the direction held, 0 none
    short delay;                        // frames before it repeats
    font_text *font;
    rmem_entry entries[16];
} rmem_list;

rmem_entry *rmem_find(int freq);
void rmem_text(rmem_list *l);
void rmem_move(int d);
void rmem_compact(void);

int rmem_last = 0;                      // the entry chosen last
rmem_list *rmem_shown;
short rmem_done;                        // 1 when chosen or left (counting the codec's timer), -1 opening
short rmem_freq;                        // the frequency chosen, -1 none
rmem_entry rmem_entries[16];            // also in the save file (var.c)

rmem_entry *rmem_find(int freq)
{
    rmem_entry *e;
    int i;

    e = rmem_entries;
    for (i = 0; i < 16; i++) {
        if (e->freq == freq) {
            return e;
        }
        e++;
    }
    return 0;
}

rmem_entry *rmem_find_free(void)
{
    return rmem_find(0);
}

// Moves the entries up into the free ones.
void rmem_compact(void)
{
    rmem_entry *e;
    rmem_entry *p;
    int i;
    int j;

    e = rmem_entries;
    for (i = 0; i < 16; i++, e++) {
        if (e->freq == 0) {
            p = e + 1;
            for (j = i + 1; j < 16; j++, p++) {
                if (p->freq != 0) {
                    *e = *p;
                    p->freq = 0;
                    break;
                }
            }
            if (j == 16) {
                return;
            }
        }
    }
}

// The entries shown into the codec's text window: two columns of names, eight at most.
void rmem_text(rmem_list *l)
{
    int unused[8];
    font_text *f;
    int x;
    int y;
    int n;
    int i;
    int top;

    f = l->font;
    font_clear(f);
    top = l->top;
    n = l->count - top;
    if (n > 8) {
        n = 8;
    }
    y = 0;
    x = 0;
    for (i = 0; i < n; i++) {
        font_draw(f, x, y, (unsigned char *)l->entries[i + top].name, 2);
        x = 0;
        if ((i & 1) == 0) {
            x = 96;
        } else {
            y += 12;
        }
    }
    font_upload(f);
}

// Moves the cursor by d (sound 105), not past the list's ends, the eight shown following it two at a time.
void rmem_move(int d)
{
    rmem_list *l;

    if (d) {
        sound_play_with(0, 63, 105);
    }
    l = rmem_shown;
    l->cur += d;
    if (l->cur < 0 || l->cur >= l->count) {
        l->cur -= d;
    } else if (l->cur < l->top) {
        l->top -= 2;
    } else if (l->cur >= l->top + 8) {
        l->top += 2;
    }
    rmem_text(l);
}

// Room for a primitive in the menus' buffer.
static __inline__ void *rmem_alloc(menu_prims *prims, int size)
{
    void *p;

    p = prims->next;
    prims->next = (unsigned char *)p + size;
    return p;
}

// The list in the codec, eight entries in two columns: each its frequency in a dark box and its name from the text
// window, the cursor's bright with a glow round it; brackets round it all, and the arrows when there are more.
// Opening and closing (rmem_done), the rows close up by the codec's timer.
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
void rmem_draw(menu_work *work, unsigned long *ot)
{
    static menu_tri rmem_up_arrow = {{0x007D009B, 0x007800A0, 0x007D00A5}, 0x80808080};
    static menu_tri rmem_down_arrow = {{0x00D4009C, 0x00D800A0, 0x00D400A4}, 0x80808080};
    menu_text t;
    char buf[32];
    int n;
    menu_prims *prims;
    rmem_list *l;
    rmem_entry *e;
    TILE *tile;
    SPRT *s;
    SPRT *glow;
    DR_TPAGE *tp;
    LINE_F2 *line;
    LINE_F4 *bracket;
    int top;
    int x;
    int y;
    int k;
    int dx;
    int dy;

    if (work->radio_timer == 0 && gv_frame_count % 16 >= 5) {
        if (rmem_shown->top > 0) {
            menu_draw_triangle(work->prims, &rmem_up_arrow);
        }
        if (rmem_shown->top + 8 < rmem_shown->count) {
            menu_draw_triangle(work->prims, &rmem_down_arrow);
        }
    }
    l = rmem_shown;
    top = l->top;
    n = l->count - top;
    prims = work->prims;
    if (n > 8) {
        n = 8;
    }
    y = 0;
    x = 0;
    for (k = 0; k < 8; k++) {
        if (k < n) {
            t.x = x + 26;
            t.y = y + 136;
            t.color = 0x643D472E;
            t.flags = 0;
            e = &l->entries[top + k];
            sprintf(buf, "%03d", (short)(e->freq / 100));
            menu_draw_text(prims, &t, buf);
            t.x = x + 46;
            sprintf(buf, "%02d", (short)(e->freq % 100));
            menu_draw_text(prims, &t, buf);
            tile = rmem_alloc(prims, sizeof(TILE));
            tile->x0 = x + 44;
            tile->y0 = y + 139;
            tile->w = 1;
            tile->h = 2;
            setlen(tile, 3);
            *(unsigned long *)&tile->r0 = t.color;
            setcode(tile, 0x60);
            addPrim(prims->ot, tile);
            s = rmem_alloc(prims, sizeof(SPRT));
            *(unsigned long *)&s->r0 = 0x80808080;
            if (k & 1) {
                s->u0 = 96;
            } else {
                s->u0 = 0;
            }
            setlen(s, 4);
            s->v0 = (k / 2) * 12 + 4;
            s->h = 12;
            s->clut = 32700;
            s->x0 = x + 64;
            s->y0 = y + 133;
            s->w = 96;
            setcode(s, 0x64);
            addPrim(ot, s);
            if (top + k == l->cur) {
                *(unsigned long *)&s->r0 = 0x66C0C0C0;
                for (dy = -1; dy < 2; dy++) {
                    for (dx = -1; dx < 2; dx++) {
                        if (dx != 0 || dy != 0) {
                            glow = rmem_alloc(prims, sizeof(SPRT));
                            *glow = *s;
                            *(unsigned long *)&glow->r0 = 0x66606060;
                            glow->x0 += dx;
                            glow->y0 += dy;
                            addPrim(ot, glow);
                        }
                    }
                }
            }
            tp = rmem_alloc(prims, sizeof(DR_TPAGE));
            setlen(tp, 1);
            tp->code[0] = 0xE100043F;
            addPrim(ot, tp);
        }
        tile = rmem_alloc(prims, sizeof(TILE));
        *(unsigned long *)&tile->r0 = 0x1A1F13;
        tile->x0 = x + 25;
        tile->y0 = y + 134;
        tile->w = 35;
        tile->h = 9;
        setlen(tile, 3);
        setcode(tile, 0x60);
        addPrim(prims->ot, tile);
        line = rmem_alloc(prims, sizeof(LINE_F2));
        line->x0 = x + 23;
        line->x1 = x + 159;
        line->y0 = y + 145;
        line->y1 = y + 145;
        *(unsigned long *)&line->r0 = 0x1A1F13;
        setlen(line, 3);
        setcode(line, 0x40);
        addPrim(prims->ot, line);
        tile = rmem_alloc(prims, sizeof(TILE));
        tile->x0 = x + 22;
        tile->y0 = y + 133;
        tile->w = 138;
        tile->h = 16;
        *(unsigned long *)&tile->r0 = 0;
        setlen(tile, 3);
        setcode(tile, 0x60);
        addPrim(prims->ot, tile);
        if ((k & 1) == 0) {
            x = 138;
        } else {
            x = 0;
            if (work->radio_timer > 0) {
                y += 20 - work->radio_timer * 5;
            } else {
                y += 20;
            }
        }
    }
    bracket = (LINE_F4 *)work->prims->next;
    work->prims->next += sizeof(LINE_F4);
    setlen(bracket, 6);
    bracket->x0 = 75;
    *(unsigned long *)&bracket->r0 = 0x1A1F13;
    bracket->y0 = 114;
    bracket->y1 = 114;
    bracket->x1 = 16;
    bracket->x2 = 16;
    bracket->y2 = y + 136;
    bracket->y3 = y + 136;
    bracket->x3 = 160;
    setcode(bracket, 0x4C);
    bracket->pad = 0x55555555;
    addPrim(ot, bracket);
    bracket = (LINE_F4 *)work->prims->next;
    work->prims->next += sizeof(LINE_F4);
    bracket->x0 = 244;
    *(unsigned long *)&bracket->r0 = 0x1A1F13;
    bracket->y0 = 114;
    bracket->y1 = 114;
    bracket->x1 = 304;
    bracket->x2 = 304;
    bracket->y2 = y + 136;
    bracket->y3 = y + 136;
    bracket->x3 = 160;
    setlen(bracket, 6);
    setcode(bracket, 0x4C);
    bracket->pad = 0x55555555;
    addPrim(ot, bracket);
    if (rmem_done) {
        work->radio_timer += rmem_done;
        if (work->radio_timer <= 0 || work->radio_timer >= 5) {
            rmem_done = 0;
        }
    }
}

// Opens the list in the codec: the entries kept, the cursor on the one chosen last, the window's text green.
void rmem_open(menu_work *work)
{
    rmem_list *l;
    int n;
    int i;

    radio_text_open(work);
    l = rmem_shown = mem_alloc(0, sizeof(rmem_list));
    if (l == 0) {
        assertion_failed("radiomem.c", 451);
    }
    n = 0;
    for (i = 0; i < 16; i++) {
        if (rmem_entries[i].freq != 0) {
            l->entries[n] = rmem_entries[i];
            n++;
        }
    }
    l->count = n;
    l->cur = rmem_last;
    rmem_shown->top = 0;
    l->dir = 2;
    l->delay = 14;
    rmem_done = -1;
    rmem_shown->font = (font_text *)work->radio_text;
    work->radio_timer = 4;
    rmem_move(0);
    font_set_color(rmem_shown->font, 2, 0x1D05, 0);
}

void rmem_close(menu_work *work)
{
    GV_FreeMemory(0, (char *)rmem_shown);
}

// The list's input: up and down by rows (2), left and right (1), repeating; circle chooses (sound 85), cross
// leaves (sound 104). Returns the frequency chosen (-1 none) once the codec has closed it, else 0.
int rmem_input(menu_work *work, pad_state *pad)
{
    rmem_list *l;
    int d;
    int status;

    status = pad->status;
    l = rmem_shown;
    d = 0;
    if (status & 0x5000) {
        d = 2;
        if (status & 0x1000) {
            d = -2;
        }
    } else if (status & 0xA000) {
        d = 1;
        if (status & 0x8000) {
            d = -1;
        }
    }
    if (d) {
        if (l->dir == d) {
            if (--l->delay < 0) {
                rmem_move(d);
                l->delay = 2;
            }
        } else {
            rmem_move(d);
            l->delay = 10;
            l->dir = d;
        }
    } else {
        l->dir = 0;
    }
    if (pad->press & 0x20) {
        rmem_freq = l->entries[l->cur].freq;
        rmem_done = 1;
        rmem_last = l->cur;
        sound_play_with(0, 63, 85);
    }
    if (pad->press & 0x40) {
        rmem_freq = -1;
        rmem_done = 1;
        sound_play_with(0, 63, 104);
    }
    if (rmem_done == 0 && work->radio_timer >= 5) {
        return rmem_freq;
    }
    return 0;
}

// Forgets them all (the script's start with v or c).
void rmem_clear(void)
{
    rmem_entry *e;
    int i;

    e = rmem_entries;
    for (i = 15; i >= 0; i--) {
        e->freq = 0;
        e++;
    }
}

// Keeps a frequency with a name, or forgets it for the name "clear" (the script's radio m; radiomes.c's
// command 4).
void rmem_set(int freq, char *name)
{
    rmem_entry *e;

    e = rmem_find(freq);
    if (e == 0) {
        e = rmem_find_free();
        if (e == 0) {
            assertion_failed("radiomem.c", 567);
        }
    }
    if (strcmp(name, "clear") == 0) {
        rmem_last = 0;
        e->freq = 0;
    } else {
        e->freq = freq;
        strcpy(e->name, name);
    }
    rmem_compact();
}

// Puts the list's cursor on a frequency kept (radio.c, when a call sets the frequency).
void rmem_select(int freq)
{
    rmem_entry *e;

    e = rmem_find(freq);
    if (e) {
        rmem_last = e - rmem_entries;
    }
}
