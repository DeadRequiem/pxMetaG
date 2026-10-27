// The save screen: saving and loading through the memory cards (a task of its own, 7), with the screen's
// animated parts.
#include "sdk.h"
#include "mem.h"
#include "menuman.h"
#include "menufont.h"
#include "radio.h"
#include "textfont.h"
#include "mts_new.h"
#include "card.h"
#include "gcl.h"
#include "sound.h"
#include "error.h"
#include "pad.h"
#include "gvd.h"
#include "datasave.h"

void radio_draw_frame(menu_prims *prims, int x, int y, int w, int h);

// A list: of files (down, two columns of text in the codec's window) or of choices (across, in the large font).
typedef struct {
    short x, y;
    short cur;
    short top;                          // the first shown
    unsigned char count;
    short dir;                          // the direction held, 0 none
    short delay;                        // frames before it repeats
    short cancel;                       // given for cross
    short step;                         // pixels between choices across
    short f18;                          // the box's width
    short box;                          // the choice boxed and the title lit
    short f22;
    short f24;
    font_text *font;
    char *title;
    ds_entry entries[1];
} ds_list;

// A part of the screen: drawn each frame while shown, moving for its time.
typedef struct ds_obj {
    int state;                          // 0 hidden, 1 moving, 2 still
    int time;                           // frames left to move; below 0, frames before it shows
    void (*draw)(menu_prims *prims, struct ds_obj *o);
    void *data;
} ds_obj;

// A value in 16.16 and the step added to it each frame while moving.
typedef struct {
    int pos;
    int step;
} ds_move;

typedef struct {
    int f0;
    char *text;
    ds_move x, y;
    unsigned long color;
} ds_text;

typedef struct {
    int f0;
    ds_move x0, y0, x1, y1;
    unsigned long color;
} ds_line;

typedef struct {
    int f0;
    ds_move x, y;
    ds_list *list;
} ds_list_obj;

typedef struct {
    int f0;
    ds_move x, y, w, h;
    int f24;
} ds_box;

// The parts: 0 to 3 texts, 4 the list, 5 to 10 lines, 11 the box.
typedef struct {
    ds_obj obj[12];
    ds_text text[4];
    ds_line line[6];
    ds_list_obj list;
    ds_box box;
} ds_parts;

// A memory card icon: its 16 colours and 16 by 16 pixels.
typedef struct {
    unsigned char data[160];
} ds_icon;

extern int gamed_no_reset;
extern ds_icon ds_icons[];
int ds_update(menu_work *work, pad_state *pad);
void ds_parts_new(void);
void ds_start_task(int mode);

void radio_load_frame(void);
void ds_list_text(ds_list *l);
extern char *card_file_prefix;
void ds_draw_text(menu_prims *prims, ds_obj *o);
void ds_draw_line(menu_prims *prims, ds_obj *o);
void ds_draw_box(menu_prims *prims, ds_obj *o);
void ds_draw_list_obj(menu_prims *prims, ds_obj *o);
void ds_draw_list(menu_prims *prims, ds_list *l);
void ds_task(void);
void ds_set_box(int x, int y, int w, int h, int time);
void ds_sprite_init(SPRT *s);

int ds_save_file(card_port *dir);
int ds_load_file(card_port *dir, int n);
void ds_make_title(char *title, card_port *dir, int hours, int minutes);
void ds_entry_text(char *buf, ds_entry *e);
void ds_make_body(char *buf);
void ds_list_ports(menu_work *work, char *title, ds_list *l);

int ds_last_file = 0;                   // the file chosen last, -1 none
int ds_port = -1;                       // the card used last
int ds_press_next = 0;                  // a press of circle made for the player (after formatting)
char ds_blank[] = "";
int ds_port_cur = -1;                   // the card in use, -1 none yet
int ds_ports = 0;                       // the cards there (bit by port); 0x80 when they changed
int ds_task_mode;                       // 0 save, 1 load; 2 after a load
ds_kind *ds_info;                       // what is saved
unsigned char *ds_stack;
int ds_task_state;                      // how the task ended: 0 done, 2 no card, 3 no file, 4 not formatted, 5 failed
int ds_request;                         // the card task's request
int ds_result;                          // the screen's answer
int ds_card_state[2];                   // card_check's last result for each port
card_port *ds_dirs[2];                  // each port's directory
ds_list *ds_file_list;
ds_list *ds_port_list;
ds_list *ds_yesno_list;
ds_parts *ds_pool;
int ds_state;                           // ds_update's
int ds_msg_time;                        // frames the text window's line stays; 1 for good
ds_list *ds_shown_list;                 // the list whose text is in the window
unsigned char *ds_args;                 // the script's arguments of the place
int ds_args_n;

// The memory card icons (palette and pixels), in the executable's own data.
extern ds_icon ds_icons[];

// The file's name: the region and product code (from card_file_prefix), then the kind, the time played, the
// state, the place and a letter.
char ds_name[] = "BISLPM-99999        ";

// Writes the save file to a card: the header ("SC", its icon, its blocks), the title, the icon by the game's state
// and the body; its name gives the time played, the difficulty, the disc and a letter to keep it apart from the
// others. Four tries. Returns 1 when written.
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
int ds_save_file(card_port *dir)
{
    unsigned char *buf;
    unsigned char *p;
    int size;
    int icon;
    int code;
    int hours;
    int minutes;
    int found;
    int k;
    int i;
    int tries;
    int ok;
    int v;

    gamed_no_reset = 1;
    size = ds_info->blocks << 13;
    buf = mem_alloc(0, size);
    if (buf == 0) {
        printf("NO MEMORY FOR FILE BODY\n");
        *(int *)1 = 0;
    }
    mem_clear((char *)buf, size);
    buf[0] = 'S';
    buf[1] = 'C';
    buf[2] = 0x11;
    buf[3] = ds_info->blocks;
    icon = ds_info->icon;
    p = buf;
    if (icon == 0) {
        code = var_link[3];
        icon = code;
        if (code >= 4) {
            icon = code != 6 ? 3 : 0;
        }
        code |= (var_link[4] - 1) << 3;
    } else {
        code = icon;
    }
    *(ds_icon *)(p + 96) = ds_icons[icon];
    minutes = var_link[92] / 60;
    hours = var_link[91];
    ds_info->make_title((char *)p + 4, dir, hours, minutes);
    strcpy(ds_name, card_file_prefix);
    ds_name[12] = ds_info->id;
    ds_name[13] = hours / 10 + '0';
    ds_name[14] = hours % 10 + '0';
    v = 0;
    if (ds_info->id == 'G') {
        v = var_link[1];
    }
    ds_name[17] = code + 64;
    ds_name[15] = minutes / 10 + '0' + ((v & 2) << 5);
    ds_name[16] = minutes % 10 + '0' + ((v & 1) << 6);
    ds_name[18] = ds_info->number + 64;
    for (k = 0; k < 16; k++) {
        ds_name[19] = k + 'A';
        found = 0;
        for (i = 0; i < dir->n_files; i++) {
            if (strcmp(dir->files[i].name, ds_name) == 0) {
                found = 1;
            }
        }
        if (!found) {
            break;
        }
    }
    ok = 0;
    ds_info->make_body((char *)p + 256);
    for (tries = 4; tries > 0; tries--) {
        card_write(dir->port, ds_name, 0, buf, size);
        while (card_transfer_left() > 0) {
            mts_wait_vbl(2);
        }
        if (card_transfer_left() == 0) {
            ok = 1;
            break;
        }
    }
    GV_FreeMemory(0, (char *)buf);
    gamed_no_reset = 0;
    return ok;
}

// Reads save file n of a card and loads its variables; the options kept as they were (sound with 0x10, the
// rest of them with 8). Four tries. Returns 1 when loaded.
int ds_load_file(card_port *dir, int n)
{
    unsigned char *buf;
    int tries;
    int flags;
    int ok;

    gamed_no_reset = 1;
    buf = mem_alloc(0, 8192);
    ok = 0;
    if (buf == 0) {
        printf("NO MEMORY FOR FILE BODY\n");
        *(int *)1 = 0;
    }
    tries = 4;
    do {
        card_read(dir->port, dir->files[n].name, 0, buf, 8192);
        while (card_transfer_left() > 0) {
            mts_wait_vbl(2);
        }
        if (card_transfer_left() == 0) {
            flags = (short)(var_link[2] & ~0x800);
            if (GCL_SetLoadFile((var_save_file *)(buf + 256))) {
                ok = 1;
                if (flags & 0x10) {
                    var_link[2] = (var_link[2] & 0x1FFF) | (flags & 0xE000);
                }
                if (flags & 8) {
                    var_link[2] = (var_link[2] & 0xEFF8) | (flags & 0x1007);
                }
                var_link[2] &= 0xFFE7;
                GCL_SaveLinkVar(&var_link[2]);
                if (var_link[2] & 0x8000) {
                    sound_send(0xFF000005, 0);
                } else {
                    sound_send(0xFF000006, 0);
                }
            }
            break;
        }
    } while (--tries > 0);
    GV_FreeMemory(0, (char *)buf);
    gamed_no_reset = 0;
    return ok;
}

// The card task's messages (by the low byte of its request), saving and loading.
char *ds_save_msgs[] = {
    ds_blank, ds_blank, "Save failed.", "Error occured while saving.", "No empty block.",
    "Memory Card is not formated.", "Data saved.", "Formating failed.", "Memory Card undetected.", ds_blank,
    "Now checking Memory Card.", "Now formating Memory Card."
};
char *ds_load_msgs[] = {
    ds_blank, ds_blank, "Load failed.", "Error occured while loading.", "No save file.",
    "Memory Card is not formated.", "Data loaded.", "Formating failed.", "Memory Card undetected.", ds_blank,
    "Now checking Memory Card.", "Now formating Memory Card."
};

// The questions: the text window's line and the title.
char *ds_ask_texts[] = {ds_blank, ds_blank};
char *ds_ask_titles[] = {"OVERWRITE OK?", "FORMAT OK?"};

// Asks the card task for a request and waits for its result.
int ds_ask(int request)
{
    ds_request = request;
    printf("REQUEST %X\n", request);
    mts_slp_tsk();
    printf("RESULT %X\n", ds_result);
    return ds_result;
}

// The card task (7). It asks the screen (ds_ask) and acts on the answers: finds the cards (both, until one is
// chosen; none, until the player gives up), offers to format a card that is not, then lets the player choose a
// file, and saves (asking before writing over a file) or loads. Its last request tells the screen how it ended.
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
void ds_task(void)
{
    card_port *dir;
    unsigned int r;
    int *state;
    int n;
    int i;
    int s;
    int k;

    mts_vbl_open();
again:
    ds_task_state = 1;
check:
    ds_ask(0x0100000A);
    n = 0;
    if (ds_port_cur == -1) {
        ds_ports = 0;
        state = ds_card_state;
        for (i = 0; i < 2; i++) {
            r = card_check(i);
            *state = r & 0xFF;
            if ((r & 0x01000000) && ds_port == i) {
                ds_port = -1;
            }
            if (*state != 3) {
                n++;
                ds_ports |= 1 << i;
            }
            state++;
        }
        if (n == 0) {
            ds_ask(0x41000008);
            for (i = 0; i < 2; i++) {
                if ((card_check(i) & 0xFF) != 3) {
                    goto again;
                }
            }
            ds_task_state = 2;
            ds_port = -1;
            ds_ask(0xC5000002);
            return;
        }
        ds_result = -2;
        ds_request = 0x20000001;
        ds_ports &= ~0x80;
        do {
            state = ds_card_state;
            for (i = 0; i < 2; i++) {
                s = card_check(i) & 0xFF;
                if (s != *state) {
                    *state = s;
                    if (s == 3) {
                        ds_ports &= ~(1 << i);
                        if (ds_port == i) {
                            ds_port = -1;
                        }
                    } else if (s != 0x80000000) {
                        ds_ports |= 1 << i;
                    }
                    ds_task_state = 1;
                    ds_ports |= 0x80;
                }
                state++;
            }
            if (ds_result >= 0) {
                if (ds_ports == 0 || !(ds_ports & (1 << ds_result))) {
                    ds_port_cur = -1;
                    ds_port = -1;
                    goto again;
                }
                ds_port_cur = ds_result;
                if (ds_port != ds_result) {
                    ds_last_file = -1;
                }
                ds_port = ds_result;
            } else if (ds_result == -1) {
                ds_ask(0x80000000);
                return;
            }
        } while (ds_result == -2);
    } else {
        r = card_check(ds_port_cur);
        if (r & 0x01000000) {
            ds_last_file = -1;
        }
        ds_card_state[ds_port_cur] = r & 0xFF;
        if ((r & 0xFF) == 3) {
            ds_port_cur = -1;
            ds_last_file = -1;
            goto check;
        }
    }
    s = ds_card_state[ds_port_cur];
    if (s == 0x80000000) {
        goto failed;
    }
    if (s == 1) {
        ds_ask(0x43000005);
        if (ds_task_mode != 0) {
            ds_task_state = 4;
            ds_port_cur = -1;
            goto check;
        }
        if (ds_ask(0x10000001) != 0) {
            ds_task_state = 4;
            ds_port_cur = -1;
            goto check;
        }
        k = card_check(ds_port_cur) & 0xFF;
        if (k != 1) {
            goto error;
        }
        ds_ask(0x0100000B);
        if (card_format(ds_port_cur) == 0) {
            ds_port_cur = -1;
            ds_ask(0x45000007);
            ds_task_state = 5;
            goto end;
        }
        s = card_check(ds_port_cur) & 0xFF;
        ds_card_state[ds_port_cur] = s;
        if (s != 0) {
            goto failed;
        }
        ds_press_next = k;
    }
    dir = card_get_port(ds_port_cur);
    ds_dirs[ds_port_cur] = dir;
    if (dir == 0) {
        goto error;
    }
choose:
    k = ds_ask(0x20000000);
    if (k < 0) {
        ds_port_cur = -1;
        goto check;
    }
    if (card_check(ds_port_cur) != 0) {
        goto error;
    }
    if (ds_task_mode != 0) {
        ds_ask(0x01000009);
        if (ds_load_file(dir, k)) {
            ds_task_mode = 2;
            goto done;
        }
        goto failed;
    }
    if (k < 16) {
        if (ds_ask(0x10000000) != 0) {
            goto choose;
        }
        if (card_check(ds_port_cur) != 0) {
            goto error;
        }
        if (card_delete(ds_port_cur, dir->files[k].name) == 0) {
            goto failed;
        }
        dir = card_get_port(ds_port_cur);
        ds_dirs[ds_port_cur] = dir;
        if (dir == 0) {
            assertion_failed("datasave.c", 603);
        }
    }
    if (dir->free == 0) {
        ds_ask(0x43200004);
        ds_task_state = 5;
        goto end;
    }
    ds_ask(0x01000009);
    if (ds_save_file(dir)) {
        goto done;
    }
failed:
    ds_ask(0x45000003);
    ds_task_state = 5;
end:
    ds_ask(0xC5000002);
    return;
error:
    ds_ask(0x45000003);
    goto check;
done:
    ds_task_state = 0;
    ds_ask(0xC1000001);
}

// Starts the card task (7) on a 2 KB stack.
void ds_start_task(int mode)
{
    ds_stack = mem_alloc(0, 2048);
    if (ds_stack == 0) {
        printf("NO MEMORY FOR STACK\n");
        *(int *)1 = 0;
    }
    ds_task_mode = mode;
    mts_set_stack(7, ds_stack + 2048, 2048);
    mts_sta_tsk(7, ds_task, ds_stack + 2048);
}

// The texts of the screen's text parts: 0 the title, 1 saving or loading, 3 none, set by ds_update.
char *ds_texts[] = {0, 0, "COMPLETE", 0, "ERROR"};

// Steps n moving values.
void ds_move_all(ds_move *m, int n)
{
    int unused[1];
    int i;

    for (i = 0; i < n; i++) {
        m->pos += m->step;
        m++;
    }
}

void ds_draw_text(menu_prims *prims, ds_obj *o)
{
    ds_text *t;
    menu_text mt;

    t = o->data;
    if (o->state == 1) {
        ds_move_all(&t->x, 2);
        t->color = 0x3D482E;
    }
    mt.x = (short)(t->x.pos >> 16);
    mt.y = (short)(t->y.pos >> 16);
    mt.flags = 18;
    mt.color = t->color | 0x66000000;
    menu_draw_large(prims, &mt, t->text);
}

void ds_draw_line(menu_prims *prims, ds_obj *o)
{
    ds_line *l;
    LINE_F2 *p;

    l = o->data;
    if (o->state == 1) {
        ds_move_all(&l->x0, 4);
    }
    if (l->x0.pos != l->x1.pos || l->y0.pos != l->y1.pos) {
        p = (LINE_F2 *)prims->next;
        prims->next += sizeof(LINE_F2);
        *(unsigned long *)&p->r0 = l->color;
        p->x0 = l->x0.pos >> 16;
        p->y0 = l->y0.pos >> 16;
        p->x1 = l->x1.pos >> 16;
        p->y1 = l->y1.pos >> 16;
        setlen(p, 3);
        setcode(p, 0x40);
        addPrim(prims->ot, p);
    }
}

void ds_draw_box(menu_prims *prims, ds_obj *o)
{
    ds_box *b;
    TILE *t;
    int x;
    int y;
    int w;
    int h;

    b = o->data;
    if (o->state == 1) {
        ds_move_all(&b->x, 4);
    }
    x = (short)(b->x.pos >> 16);
    y = (short)(b->y.pos >> 16);
    w = b->w.pos >> 16;
    h = b->h.pos >> 16;
    x -= w / 2;
    t = (TILE *)prims->next;
    prims->next += sizeof(TILE);
    y -= h / 2;
    *(unsigned long *)&t->r0 = 0x72A452;
    setcode(t, 0x60);
    setlen(t, 3);
    t->x0 = x;
    t->w = w;
    t->y0 = y;
    t->h = h;
    t->code &= ~2;
    addPrim(prims->ot, t);
    radio_draw_frame(prims, x, y, w, h);
    radio_draw_frame(prims, x, y, w, h);
}

void ds_draw_list_obj(menu_prims *prims, ds_obj *o)
{
    ds_list_obj *l;

    l = o->data;
    if (o->state == 1) {
        ds_move_all(&l->x, 2);
    }
    l->list->x = l->x.pos >> 16;
    l->list->y = l->y.pos >> 16;
    ds_draw_list(prims, l->list);
}

void ds_parts_new(void)
{
    int i;

    ds_pool = mem_alloc(0, sizeof(ds_parts));
    if (ds_pool == 0) {
        printf("NO MEMORY FOR OBJ\n");
        *(int *)1 = 0;
    }
    for (i = 11; i >= 0; i--) {
        ds_pool->obj[i].state = 0;
    }
}

void ds_parts_free(void)
{
    GV_FreeMemory(0, (char *)ds_pool);
}

// Shows text part n (message msg of ds_texts, none if negative) moving to x, y over time frames.
void ds_set_text(int n, int x, int y, int time, int msg)
{
    ds_text *t;
    ds_obj *o;

    t = &ds_pool->text[n];
    o = &ds_pool->obj[n];
    t->text = ds_texts[msg];
    o->draw = ds_draw_text;
    o->data = t;
    if (msg < 0) {
        o->state = 0;
        return;
    }
    if (time <= 0) {
        t->x.pos = x << 16;
        t->y.pos = y << 16;
        o->state = 2;
    } else {
        t->x.step = ((x << 16) - t->x.pos) / time;
        t->y.step = ((y << 16) - t->y.pos) / time;
        o->state = 1;
    }
    t->color = 0x748956;
    o->time = time;
}

void ds_set_list(int n, int x, int y, int time, ds_list *list)
{
    ds_obj *o;
    ds_list_obj *l;

    o = &ds_pool->obj[n];
    l = &ds_pool->list;
    o->draw = ds_draw_list_obj;
    o->data = l;
    if (time <= 0) {
        l->x.pos = x << 16;
        l->y.pos = y << 16;
        o->state = 2;
    } else {
        l->x.step = ((x << 16) - l->x.pos) / time;
        l->y.step = ((y << 16) - l->y.pos) / time;
        o->state = 1;
    }
    l->list = list;
    o->time = time;
}

void ds_set_line(int n, int x0, int y0, int x1, int y1, int time)
{
    ds_obj *o;
    ds_line *l;

    o = &ds_pool->obj[n];
    o->draw = ds_draw_line;
    l = &ds_pool->line[n - 5];
    o->data = l;
    if (time <= 0) {
        l->x0.pos = x0 << 16;
        l->y0.pos = y0 << 16;
        l->x1.pos = x1 << 16;
        l->y1.pos = y1 << 16;
        o->state = 2;
    } else {
        l->x0.step = ((x0 << 16) - l->x0.pos) / time;
        l->y0.step = ((y0 << 16) - l->y0.pos) / time;
        l->x1.step = ((x1 << 16) - l->x1.pos) / time;
        l->y1.step = ((y1 << 16) - l->y1.pos) / time;
        o->state = 1;
    }
    l->color = 0x3D482E;
    o->time = time;
}

void ds_hide(int n)
{
    ds_pool->obj[n].state = 0;
}

void ds_set_box(int x, int y, int w, int h, int time)
{
    ds_obj *o;
    ds_box *b;

    ds_pool->obj[11].draw = ds_draw_box;
    ds_pool->obj[11].data = &ds_pool->box;
    o = &ds_pool->obj[11];
    b = &ds_pool->box;
    if (time <= 0) {
        b->x.pos = x << 16;
        b->y.pos = y << 16;
        b->w.pos = w << 16;
        b->h.pos = h << 16;
        o->state = 2;
    } else {
        o->state = 1;
        b->x.step = ((x << 16) - b->x.pos) / time;
        b->y.step = ((y << 16) - b->y.pos) / time;
        b->w.step = ((w << 16) - b->w.pos) / time;
        b->h.step = ((h << 16) - b->h.pos) / time;
    }
    o->time = time;
}

// Each frame: the parts shown drawn (a part waiting counts up first), a moving part still at its time's end.
void ds_draw_parts(menu_prims *prims)
{
    ds_obj *o;
    int i;

    o = ds_pool->obj;
    for (i = 0; i < 12; i++, o++) {
        if (o->state != 0) {
            if (o->time < 0) {
                o->time++;
            } else {
                o->draw(prims, o);
                if (o->state == 1 && --o->time == 0) {
                    o->state = 2;
                }
            }
        }
    }
}

void ds_sprite_init(SPRT *s)
{
    *(unsigned long *)&s->r0 = 0x80808080;
    setlen(s, 4);
    setcode(s, 0x64);
    s->clut = 32700;
}

// A line of text into the codec's text window (its top 14 lines cleared first).
void ds_print(menu_work *work, char *text)
{
    font_text *f;
    int h;

    f = (font_text *)work->radio_text;
    h = f->height;
    f->height = 14;
    font_clear(f);
    f->height = h;
    font_draw(f, 0, 0, (unsigned char *)text, 0);
    font_upload(f);
}

// Draws the list's visible entries (6, from its top; the fifth starts a second column) and its title into the
// codec's text window.
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
void ds_list_text(ds_list *l)
{
    font_text *f;
    char buf[40];
    int x;
    int y;
    int n;
    int i;
    int top;

    f = l->font;
    x = 0;
    font_clear(f);
    y = 14;
    top = l->top;
    n = l->count - top;
    if (n > 6) {
        n = 6;
    }
    for (i = 0; i < n; i++) {
        if (i == 4) {
            x = 128;
            y = 14;
        }
        if (l->entries[i + top].name[0] != 0) {
            ds_info->entry_text(buf, &l->entries[i + top]);
            font_draw(f, x, y, (unsigned char *)buf, 2);
        }
        y += 14;
    }
    font_draw(f, 0, 0, (unsigned char *)l->title, 0);
    font_upload(f);
}

// The text window as a sprite, centred at y 200.
void ds_list_sprite(menu_work *work, unsigned long *ot, ds_list *l)
{
    font_text *f;
    SPRT *s;

    s = (SPRT *)work->prims->next;
    f = (font_text *)work->radio_text;
    work->prims->next = (unsigned char *)(s + 1);
    ds_sprite_init(s);
    s->x0 = 160 - f->widest / 2;
    s->y0 = 200;
    s->v0 = 4;
    s->w = 252;
    s->h = 14;
    s->u0 = 0;
    addPrim(ot, s);
}

// The file list on screen: each line (its picture, the disc or TIME, the difficulty and the time played, or NEW
// FILE) is drawn below the screen at y 200 with the list's text, and that strip is drawn into the list, growing
// open; lines bracket it; the card's free blocks over it, and the arrows when there are more lines.
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
void ds_draw_files(menu_work *work, unsigned long *ot, ds_list *l)
{
    static menu_tri ds_up_arrow = {{0x004F009B, 0x004A00A0, 0x004F00A5}, 0x80808080};
    static menu_tri ds_down_arrow = {{0x00B8009C, 0x00BC00A0, 0x00B800A4}, 0x80808080};
    menu_text t;
    char time[8];
    char disc[16];
    char need[32];
    char free[32];
    menu_prims *prims;
    TILE *tile;
    POLY_FT4 *p;
    SPRT *s;
    DR_TPAGE *tp;
    LINE_F2 *line;
    ds_entry *e;
    card_port *port;
    int i;
    int n;
    int top;
    int u;
    int v;
    int w;
    int dy;
    int y;
    int h;
    int k;
    int half;
    int x;
    int tpage;

    prims = work->prims;
    if (l->count == 0) {
        return;
    }
    top = l->top;
    n = l->count - top;
    if (n > 6) {
        n = 6;
    }
    u = 0;
    v = 274;
    y = 80;
    if (l->f22 > 0) {
        if (--l->f22 >= 5) {
            return;
        }
        w = (4 - l->f22) * 52;
    } else {
        w = 210;
    }
    if (l->f24 > 0) {
        l->f24--;
        dy = l->f24 * (16 / 4);
    } else {
        dy = 16;
        if (l->f24 == 0) {
            dy = 0;
        }
    }
    half = w >> 1;
    x = half;
    k = top;
    for (i = 0; i < n; i++) {
        tile = (TILE *)prims->next;
        prims->next += sizeof(TILE);
        setlen(tile, 3);
        *(unsigned long *)&tile->r0 = 0;
        tile->x0 = 0;
        tile->y0 = 200;
        tile->w = 210;
        tile->h = 16;
        setcode(tile, 0x60);
        addPrim(prims->ot, tile);
        tpage = 293;
        if (gv_buffer == 0) {
            tpage = 288;
        }
        p = (POLY_FT4 *)prims->next;
        prims->next += sizeof(POLY_FT4);
        *(unsigned long *)&p->r0 = 0x80808080;
        h = dy;
        if (k == l->cur) {
            h = 16;
        }
        p->y0 = y;
        p->x0 = 160 - half;
        p->x2 = 160 - half;
        p->y2 = y + h;
        p->y3 = y + h;
        p->y1 = y;
        p->u0 = 0;
        p->v0 = 200;
        p->u1 = 210;
        p->v1 = 200;
        p->u2 = 0;
        p->u3 = 210;
        p->tpage = tpage;
        p->x1 = w + 160 - half;
        p->x3 = w + 160 - half;
        p->v2 = 216;
        p->v3 = 216;
        setlen(p, 9);
        setcode(p, 0x2E);
        addPrim(prims->ot, p);
        if (k == l->cur && l->box) {
            ds_set_box(160, y + 9, l->f18, 16, 2);
        }
        t.color = 0x66748956;
        t.flags = 0;
        y += h;
        if ((unsigned int)l->entries[k].value < 16) {
            e = &l->entries[k];
            if (e->name[0] == 'G') {
                t.x = 178;
                t.y = 203;
                sprintf(disc, "DISC %d", ((e->name[5] - 64) >> 3) + 1);
                menu_draw_text(prims, &t, disc);
            } else {
                t.x = 178;
                t.y = 203;
                menu_draw_text(prims, &t, "TIME");
            }
            if (e->name[0] == 'G') {
                static char *ds_difficulty[] = {"EZ", "NM", "HD", "EX"};

                t.x = 164;
                t.y = 210;
                menu_draw_text(prims, &t, ds_difficulty[((e->name[3] & 0x40) >> 5 | (e->name[4] & 0x40) >> 6)]);
            }
            t.x = 180;
            t.y = 210;
            time[0] = e->name[1];
            time[1] = e->name[2];
            time[2] = ':';
            time[3] = e->name[3] & 0x3F;
            time[4] = e->name[4] & 0x3F;
            time[5] = 0;
            menu_draw_text(prims, &t, time);
        } else {
            t.x = x;
            t.y = 208;
            t.flags = 2;
            sprintf(need, "NEW FILE [ NEED %d BLOCK%s ]", ds_info->blocks, ds_info->blocks >= 2 ? "S" : "");
            menu_draw_large(prims, &t, need);
        }
        if (i == 4) {
            u = 128;
            v = 274;
        }
        s = (SPRT *)prims->next;
        prims->next += sizeof(SPRT);
        ds_sprite_init(s);
        s->u0 = u;
        s->w = 128;
        s->h = 14;
        s->x0 = 0;
        s->y0 = 202;
        s->v0 = v;
        addPrim(ot, s);
        tp = (DR_TPAGE *)prims->next;
        prims->next += sizeof(DR_TPAGE);
        setlen(tp, 1);
        tp->code[0] = 0xE100023F;
        addPrim(prims->ot, tp);
        v += 14;
        k++;
    }
    x = -(w + 10) / 2;
    for (i = 0; i < 2; i++) {
        line = (LINE_F2 *)prims->next;
        prims->next += sizeof(LINE_F2);
        line->x1 = x + 160;
        line->x0 = x + 160;
        line->y0 = 78;
        line->y1 = y + 4;
        *(unsigned long *)&line->r0 = 0x748956;
        setlen(line, 3);
        setcode(line, 0x42);
        addPrim(prims->ot, line);
        x += 10 + w;
    }
    if (l->f24 < 0) {
        port = ds_dirs[ds_port_cur];
        if (ds_port_list->count == 1) {
            t.x = 160;
        } else if (ds_port_cur != 0) {
            t.x = 224;
        } else {
            t.x = 96;
        }
        t.y = 68;
        t.flags = 2;
        t.color = 0x66748956;
        sprintf(free, "FREE: %d BLOCK%s", port->free, port->free >= 2 ? "S" : "");
        menu_draw_large(prims, &t, free);
        if (gv_frame_count % 32 >= 11) {
            if (top > 0) {
                menu_draw_triangle(work->prims, &ds_up_arrow);
            }
            if (top + 6 < l->count) {
                menu_draw_triangle(work->prims, &ds_down_arrow);
            }
        }
    }
}

// A file's entry: its name past the 13 characters all the game's files share.
void ds_entry_name(ds_entry *e, card_file *f)
{
    strcpy(e->name, f->name + 12);
}

void ds_list_free(ds_list *l)
{
    printf("close info\n");
    if (l) {
        GV_FreeMemory(0, (char *)l);
    }
}

// A list of n entries, unless there is one.
void ds_list_alloc(ds_list **l, int n)
{
    if (*l == 0) {
        *l = mem_alloc(0, n * sizeof(ds_entry) + (sizeof(ds_list) - sizeof(ds_entry)));
        if (*l == 0) {
            printf("NO MEMORY FOR INFO\n");
            *(int *)1 = 0;
        }
        printf("alloc info %X\n", *l);
    }
}

// Moves the cursor (kept on the list, the six lines shown following it), with sound 31 if it moved; redraws.
void ds_list_move(ds_list *l, int d)
{
    int unused[2];
    int old;
    int c;

    old = l->cur;
    c = old + d;
    l->cur = c;
    if (l->cur < 0) {
        l->cur = 0;
    } else if (l->cur >= l->count) {
        l->cur = l->count - 1;
    } else if (l->cur < l->top) {
        l->top = c;
    } else if (l->cur >= l->top + 6) {
        l->top = c - 5;
    }
    if (l->cur != old) {
        sound_play_with(0, 63, 31);
    }
    ds_list_text(l);
}

// The save files of a card's directory (by the name they share), and while saving a new file if there is room.
// Returns whether the list has any.
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
int ds_list_files(menu_work *work, card_port *port, char *title, ds_list *l)
{
    ds_entry *e;
    card_file *f;
    int i;
    int n;

    strcpy(ds_name, card_file_prefix);
    ds_name[12] = ds_info->id;
    e = l->entries;
    for (i = 0; i < port->n_files; i++) {
        f = &port->files[i];
        printf("FILE %s\n", f->name);
        if (strncmp(f->name, ds_name, 13) == 0) {
            ds_entry_name(e, f);
            e->value = i;
            e++;
        }
    }
    if (ds_task_mode == 0 && port->free >= ds_info->blocks) {
        strcpy(e->name, "");
        e->value = 16;
        e++;
    }
    l->font = (font_text *)work->radio_text;
    l->count = e - l->entries;
    if (ds_info->id != 'G') {
        if (l->count != 0 && e[-1].value == 16) {
            l->cur = l->count - 1;
        } else {
            l->cur = 0;
        }
    } else if (ds_last_file != -1 && ds_last_file < l->count) {
        l->cur = ds_last_file;
    } else if (ds_task_mode == 0 && l->count != 0 && e[-1].value == 16) {
        l->cur = l->count - 1;
    } else {
        l->cur = 0;
    }
    l->x = 40;
    l->y = 40;
    l->f22 = 8;
    l->f18 = 240;
    l->top = 0;
    l->title = title;
    l->cancel = -1;
    l->dir = 0;
    l->f24 = -1;
    l->box = 1;
    ds_list_move(l, 0);
    return l->count != 0;
}

// The list's input: up and down move (repeating after 10 frames, then every 3), circle chooses (sound 32;
// -1 for an empty list) and cross gives its cancel value (sound 33). Returns 1 when either was pressed.
int ds_list_input(pad_state *pad, int *out, ds_list *l)
{
    int d;
    int status;

    if (ds_press_next) {
        ds_press_next = 0;
        pad->press |= 0x20;
    } else {
        status = pad->status;
        if (l->count != 0) {
            if (status & 0x5000) {
                d = 1;
                if (status & 0x1000) {
                    d = -1;
                }
                if (l->dir == d) {
                    if (--l->delay < 0) {
                        ds_list_move(l, d);
                        l->delay = 2;
                    }
                } else {
                    ds_list_move(l, d);
                    l->delay = 10;
                    l->dir = d;
                }
            } else {
                l->dir = 0;
            }
        }
    }
    if (pad->press & 0x20) {
        sound_play_with(0, 63, 32);
        if (l->count == 0) {
            *out = -1;
            return 1;
        }
        *out = l->entries[l->cur].value;
        if (ds_info->id == 'G') {
            if (*out < 16) {
                ds_last_file = l->cur;
            } else {
                ds_last_file = -1;
            }
        }
        return 1;
    }
    if (pad->press & 0x40) {
        sound_play_with(0, 63, 33);
        *out = l->cancel;
        return 1;
    }
    return 0;
}

// The cards found (MEMORY CARD 1 and 2), or NO CARD; the cursor on the one used last.
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
void ds_list_ports(menu_work *work, char *title, ds_list *l)
{
    static char *ds_port_names[] = {"MEMORY CARD 1", "MEMORY CARD 2"};
    ds_entry *e;
    int i;
    int sel;

    e = l->entries;
    sel = -1;
    for (i = 0; i < 2; i++) {
        if (ds_ports & (1 << i)) {
            strcpy(e->name, ds_port_names[i]);
            e->value = i;
            if (i == ds_port) {
                sel = e - l->entries;
            }
            e++;
        }
    }
    if (e == l->entries) {
        strcpy(l->entries[0].name, "NO CARD");
        l->entries[0].value = 2;
        e = &l->entries[1];
    }
    l->count = e - l->entries;
    l->font = (font_text *)work->radio_text;
    if (sel < 0) {
        sel = 0;
    }
    l->x = 160;
    l->y = 100;
    l->f22 = 4;
    l->cur = sel;
    l->top = 0;
    l->title = title;
    l->cancel = -1;
    l->step = 128;
    l->f24 = -1;
    l->f18 = 128;
    l->box = 1;
    l->dir = 0;
}

// A list of n strings across (as YES and NO).
void ds_list_strings(menu_work *work, char **strs, int n, int cur, char *title, ds_list *l)
{
    int i;
    ds_entry *e;
    font_text *f;
    int count;

    e = l->entries;
    for (i = 0; i < n; i++) {
        strcpy(e->name, strs[i]);
        e->value = i;
        e++;
    }
    count = e - l->entries;
    f = (font_text *)work->radio_text;
    l->count = count;
    l->x = 160;
    l->y = 128;
    l->step = 64;
    l->cur = cur;
    l->top = 0;
    l->title = title;
    l->cancel = 1;
    l->dir = 0;
    l->f18 = 32;
    l->box = 1;
    l->font = f;
}

// The list across: its title, then its entries side by side, the one under the cursor lit (and boxed).
void ds_draw_list(menu_prims *prims, ds_list *l)
{
    menu_text t;
    int x;
    int i;

    t.flags = 18;
    if (l->box) {
        t.color = 0x66748956;
    } else {
        t.color = 0x663D482E;
    }
    t.x = l->x;
    t.y = l->y;
    menu_draw_large(prims, &t, l->title);
    if (l->count == 1) {
        x = l->x;
    } else {
        x = l->x - l->step / 2;
    }
    for (i = 0; i < l->count; i++) {
        t.x = x;
        t.y = l->y + 12;
        if (i == l->cur) {
            t.color = 0x66748956;
            if (l->box) {
                ds_set_box(t.x, t.y + 4, l->f18, 12, 2);
            }
        } else {
            t.color = 0x663D482E;
        }
        menu_draw_large(prims, &t, l->entries[i].name);
        x += l->step;
    }
}

// Left and right for a list of two (sound 31), circle chooses (sound 32), cross cancels (sound 33).
int ds_list_input_lr(pad_state *pad, int *out, ds_list *l)
{
    int status;

    status = pad->status;
    if (l->count >= 2) {
        if (status & 0x8000) {
            if (l->cur != 0) {
                sound_play_with(0, 63, 31);
                l->cur = 0;
            }
        } else if (status & 0x2000) {
            if (l->cur == 0) {
                sound_play_with(0, 63, 31);
                l->cur = 1;
            }
        }
    }
    if (pad->press & 0x20) {
        *out = l->entries[l->cur].value;
        sound_play_with(0, 63, 32);
        return 1;
    }
    if (pad->press & 0x40) {
        sound_play_with(0, 63, 33);
        *out = l->cancel;
        return 1;
    }
    return 0;
}

// Each frame of the save screen. State 0 opens it; 1 follows the card task's requests (messages, a file or a card
// to choose, a question, its end) and wakes the task when one is answered; 2 waits for a button after a message;
// 3 the cards; 4 the files; 5 yes or no; 6 waits for the task to end, then closes and returns 1 (2 after a load).
// Otherwise returns 0.
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
int ds_update(menu_work *work, pad_state *pad)
{
    menu_text t;
    int card;
    int yes;
    menu_text t2;
    int file;
    unsigned long *ot;
    char **msgs;
    ds_list *l;
    DR_TPAGE *tp;
    unsigned int req;
    int time;
    int x;
    int y;
    int k;

    ot = work->prims->ot;
    if (ds_task_mode == 0) {
        msgs = ds_save_msgs;
        ds_texts[0] = ds_info->name;
        ds_texts[1] = "SAVING...";
        ds_texts[3] = "NO SPACE";
    } else {
        msgs = ds_load_msgs;
        ds_texts[0] = "LOAD DATA";
        ds_texts[1] = "LOADING...";
        ds_texts[3] = "NO FILE";
    }
    switch (ds_state) {
    case 0:
        radio_load_frame();
        ds_msg_time = 0;
        font_set_color((font_text *)work->radio_text, 1, 0x19F2, 0);
        font_upload_clut((font_text *)work->radio_text);
        ds_state = 1;
        ds_shown_list = 0;
        ds_yesno_list = 0;
        ds_port_list = 0;
        ds_file_list = 0;
        ds_set_text(0, 160, 100, 0, 0);
        ds_set_box(160, 103, 96, 12, 0);
        sound_play_with(0, 63, 32);
        ds_press_next = 0;
        ds_port_cur = -1;
        break;
    case 1:
        ds_set_text(3, 160, 128, 0, -1);
        req = ds_request;
        if (req == 0) {
            break;
        }
        if (req == 0xC1000001) {
            if (ds_task_mode == 0) {
                strcpy(ds_file_list->entries[ds_file_list->cur].name, ds_name + 12);
                ds_file_list->entries[ds_file_list->cur].value = 0;
                ds_list_text(ds_file_list);
            }
            ds_set_text(2, 160, 128, 0, 2);
        }
        if (req == 0x01000009) {
            ds_set_text(2, 160, 128, 0, 1);
            ds_set_line(8, 160, 110, 160, 122, 0);
            ds_set_box(160, 131, 96, 12, 4);
        }
        if (req & 0x04000000) {
            ds_set_text(2, 160, 128, 0, 4);
            ds_set_box(160, 131, 96, 12, 4);
        }
        if (req & 0x01000000) {
            ds_print(work, msgs[ds_request & 0xFF]);
            ds_msg_time = 15;
        }
        if (req & 0x40000000) {
            ds_state = 2;
            ds_msg_time = 1;
            break;
        }
        if (req & 0x20000000) {
            ds_msg_time = 0;
            switch (ds_request & 0xFF) {
            case 0:
                ds_state = 4;
                ds_list_alloc(&ds_file_list, 17);
                ds_shown_list = ds_file_list;
                if (!ds_list_files(work, ds_dirs[ds_port_cur], "", ds_file_list)) {
                    ds_print(work, msgs[4]);
                    ds_msg_time = 1;
                    ds_set_text(3, 160, 128, 0, 3);
                    ds_set_box(160, 131, 96, 12, 4);
                    ds_task_state = 3;
                }
                time = 4;
                if (ds_port_list == 0) {
                    ds_list_alloc(&ds_port_list, 3);
                    ds_list_ports(work, "SELECT MEMORY CARD", ds_port_list);
                    ds_port_list->box = 0;
                    time = -4;
                }
                ds_set_text(0, 64, 24, 4, 0);
                ds_set_list(4, 160, 40, time, ds_port_list);
                ds_set_line(5, 108, 26, 160, 26, time);
                ds_set_line(6, 160, 26, 160, 36, time);
                l = ds_port_list;
                if (l->count == 1) {
                    x = l->x;
                } else {
                    x = l->x - l->step / 2;
                    if (l->cur == 1) {
                        x += l->step;
                    }
                }
                y = 64;
                if (ds_shown_list->count == 0) {
                    x = l->x;
                    y = 122;
                }
                ds_set_line(7, x, 60, x, y, -4);
                ds_hide(8);
                break;
            case 1:
                time = -4;
                if (ds_port_list) {
                    time = 4;
                }
                if (ds_file_list) {
                    ds_list_free(ds_file_list);
                    ds_file_list = 0;
                }
                ds_list_alloc(&ds_port_list, 3);
                ds_shown_list = ds_port_list;
                ds_list_ports(work, "SELECT MEMORY CARD", ds_port_list);
                ds_state = 3;
                ds_set_text(0, 160, 24, 4, 0);
                ds_set_list(4, 160, 100, time, ds_port_list);
                ds_set_line(5, 160, 26, 160, 26, time);
                ds_set_line(6, 160, 32, 160, 96, time);
                ds_hide(7);
                ds_hide(8);
                break;
            }
            break;
        }
        if (req & 0x10000000) {
            static char *ds_yes_no[] = {"YES", "NO"};

            k = ((req >> 20) ^ 1) & 1;
            ds_state = 5;
            ds_list_alloc(&ds_yesno_list, 2);
            ds_shown_list = ds_yesno_list;
            ds_list_strings(work, ds_yes_no, 2, k, ds_ask_titles[ds_request & 0xFF], ds_yesno_list);
            ds_print(work, ds_ask_texts[ds_request & 0xFF]);
            ds_msg_time = 1;
            break;
        }
        if (req & 0x80000000) {
            ds_state = 6;
        } else {
            ds_state = 1;
        }
        ds_request = 0;
        mts_wup_tsk(7);
        break;
    case 2:
        if (pad->press & 0xF0) {
            ds_msg_time = 0;
            if (ds_request < 0) {
                ds_state = 6;
            } else {
                ds_state = 1;
            }
            ds_request = 0;
            mts_wup_tsk(7);
            ds_set_text(3, 160, 128, 0, -1);
            ds_set_text(2, 160, 128, 0, -1);
        } else {
            radio_draw_more(work, ot);
        }
        break;
    case 3:
        if (ds_ports & 0x80) {
            ds_list_ports(work, "SELECT MEMORY CARD", ds_port_list);
            ds_ports &= ~0x80;
        }
        t.x = 160;
        t.y = 200;
        t.flags = 18;
        t.color = 0x66748956;
        menu_draw_large(work->prims, &t, "PRESS * TO EXIT");
        if (ds_list_input_lr(pad, &card, ds_port_list)) {
            printf("Res %d\n", card);
            ds_request = 0;
            ds_state = 1;
            ds_msg_time = 0;
            ds_port_list->box = 0;
            ds_result = card;
        }
        break;
    case 5:
        if (ds_list_input_lr(pad, &yes, ds_yesno_list)) {
            printf("Res %d\n", yes);
            ds_yesno_list->box = 0;
            if (yes == -1) {
                ds_hide(8);
            }
            ds_request = 0;
            ds_result = yes;
            mts_wup_tsk(7);
            ds_state = 1;
            ds_msg_time = 0;
        } else {
            ds_draw_list(work->prims, ds_shown_list);
            if (ds_file_list) {
                ds_set_line(8, 160, 110, 160, 122, 0);
            }
        }
        break;
    case 4:
        if (ds_file_list->count != 0) {
            t2.x = 160;
            t2.y = 200;
            t2.flags = 18;
            t2.color = 0x66748956;
            menu_draw_large(work->prims, &t2, "PRESS * TO SELECT MEMORY CARD");
        }
        if (ds_list_input(pad, &file, ds_file_list)) {
            printf("Res %d\n", file);
            ds_file_list->box = 0;
            if (file == -1) {
                ds_list_free(ds_file_list);
                ds_file_list = 0;
            } else {
                ds_file_list->f24 = 4;
            }
            ds_result = file;
            if (ds_state == 4) {
                ds_request = 0;
                mts_wup_tsk(7);
            }
            ds_state = 1;
            ds_msg_time = 0;
        }
        break;
    case 6:
        if (mts_task_state(7) == 0) {
            printf("END SAVE MODE\n");
            ds_list_free(ds_file_list);
            ds_list_free(ds_port_list);
            ds_list_free(ds_yesno_list);
            ds_parts_free();
            GV_FreeMemory(0, (char *)ds_stack);
            var_link[5] = ds_task_state;
            printf("END STATE %d\n", var_link[5]);
            if (ds_task_mode == 2) {
                return 2;
            }
            font_set_color((font_text *)work->radio_text, 1, 0x3BEF, 0);
            return 1;
        }
        break;
    }
    if (ds_msg_time >= 2) {
        ds_msg_time--;
    } else if (ds_msg_time > 0) {
        ds_list_sprite(work, ot, ds_shown_list);
    }
    tp = (DR_TPAGE *)work->prims->next;
    work->prims->next += sizeof(DR_TPAGE);
    setlen(tp, 1);
    tp->code[0] = 0xE100023F;
    addPrim(ot, tp);
    if (ds_file_list) {
        ds_draw_files(work, ot, ds_file_list);
    }
    ds_draw_parts(work->prims);
    return 0;
}

// The save's place from the script's arguments (ds_args): for n entries the next item, then its name, and while
// saving its area; with none, NO PLACE and a blank.
void ds_read_args(int n, char **name, char **area)
{
    int i;

    if (n == 0) {
        *name = "NO PLACE";
        *area = "\x81\x40";
    }
    GCL_SetArgTop(ds_args);
    printf("code %d\n", n);
    for (i = 0; i < n; i++) {
        if (parse_next() == 0) {
            break;
        }
        *name = parse_string(parse_next());
        if (ds_args_n > 0 && ds_task_mode == 0) {
            *area = parse_string(parse_next());
        }
    }
}

// The file's title (in the card's directory): MGS, the difficulty, the time played (in full-width digits) and
// the area.
void ds_make_title(char *title, card_port *dir, int hours, int minutes)
{
    static char ds_dock[] = "\x82\x63\x82\x8F\x82\x83\x82\x8B";
    static char *ds_difficulty_names[] = {
        "\x81\x6D\x82\x64\x82\x79\x81\x6E", "\x81\x6D\x82\x6D\x82\x6C\x81\x6E",
        "\x81\x6D\x82\x67\x82\x63\x81\x6E", "\x81\x6D\x82\x64\x82\x77\x81\x6E"};
    unsigned char time[12];
    char *name;
    char *area;

    time[0] = 0x82;
    time[1] = hours / 10 + 0x4F;
    time[2] = 0x82;
    time[3] = hours % 10 + 0x4F;
    time[4] = 0x81;
    time[5] = 0x46;
    time[6] = 0x82;
    time[7] = minutes / 10 + 0x4F;
    time[8] = 0x82;
    time[9] = minutes % 10 + 0x4F;
    time[10] = 0;
    if (ds_args_n == 0) {
        ds_read_args(1, &name, &area);
        area = ds_dock;
    } else {
        ds_read_args(ds_args_n, &name, &area);
    }
    sprintf(title, "%s%s%s%s%s%s%s", "\x82\x6C\x82\x66\x82\x72", "\x81\x40",
            ds_difficulty_names[var_link[1]], "\x81\x40",
            time, "\x81\x40", area);
}

// A file's line in the list: its colour by the game's state, then its place.
void ds_entry_text(char *buf, ds_entry *e)
{
    char *name;
    char *area;
    int c;

    ds_read_args(e->name[6] - 64, &name, &area);
    c = (e->name[5] - 64) & 7;
    if (c == 0) {
        c = 2;
    } else if (c < 3) {
        c = 1;
    } else {
        c = 3;
    }
    sprintf(buf, "\f%c%s", c | '0', name);
}

// The file's body: the save count up one, then the script's save data (GCL_MakeSaveFile) while it fits in the
// 8 KB.
void ds_make_body(char *buf)
{
    char *p;
    int size;
    int n;

    size = 256;
    p = buf;
    var_link[88]++;
    for (;;) {
        n = GCL_MakeSaveFile(p);
        size += n;
        if (size + n > 8192) {
            break;
        }
        p += n;
        printf("*");
    }
}

// The game's saves: id G, one 8 KB block.
ds_kind ds_game = {'G', 0, 0, 1, "SAVE DATA", ds_make_title, ds_entry_text, ds_make_body};

void ds_open(ds_kind *kind, int mode)
{
    ds_state = 0;
    ds_info = kind;
    ds_parts_new();
    ds_start_task(mode);
}

// Opens the save screen to save the game (the codec's save command): its place from the script, n of them.
void ds_open_save(unsigned char *args, int n)
{
    ds_game.icon = 0;
    if (n == 0) {
        ds_game.number = 1;
    } else {
        ds_game.number = n;
    }
    ds_args = args;
    ds_args_n = n;
    ds_open(&ds_game, 0);
}

// Opens it to load a saved game.
void ds_open_load(unsigned char *args)
{
    ds_args = args;
    ds_open(&ds_game, 1);
}

// Opens it for another kind of save, with the codec's text window.
void ds_open_kind(ds_kind *kind)
{
    radio_text_open(&menu_actor);
    ds_open(kind, 0);
}

int ds_run(pad_state *pad)
{
    return ds_update(&menu_actor, pad);
}

void ds_close(void)
{
    radio_text_close(&menu_actor);
}
