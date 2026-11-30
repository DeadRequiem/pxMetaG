// The stage select menu (select, select4): the 's' option's entries, each a text and a procedure; up and down move
// (again after 10 frames held, then every 2), button 0x20 runs the procedure shown and ends the menu.
#include "sdk.h"
#include "actor.h"
#include "pad.h"
#include "gcl.h"
#include "menuman.h"

typedef struct {
    actor head;
    unsigned char *list;
    char *text;
    int proc;
    int index;
    int repeat;
    int dir;
} select_work;

// In each stage's data:
extern char select_no_menu[];           // "NO MENU\n"
extern char select_file[];              // "select.c"

// The entry index + step on, kept to the list; its text and procedure read.
void select_move(select_work *work, int step)
{
    char *text;
    int proc;
    int i;

    work->index += step;
    if (work->index < 0) {
        work->index = 0;
    }
    GCL_SetArgTop(work->list);
    for (i = 0; work->index >= i;) {
        if (!parse_next()) {
            work->index = i;
            break;
        }
        i++;
        text = parse_string(parse_next());
        proc = parse_int(parse_next());
    }
    work->text = text;
    work->proc = proc;
}

void select_act(select_work *work)
{
    pad_state *pad;
    int dir;

    pad = pads;
    if (pad->status & 0x5000) {
        dir = 1;
        if (pad->status & 0x1000) {
            dir = -1;
        }
        if (work->dir == dir) {
            if (--work->repeat < 0) {
                select_move(work, dir);
                work->repeat = 2;
            }
        } else {
            select_move(work, dir);
            work->repeat = 10;
            work->dir = dir;
        }
    } else {
        work->dir = 0;
    }
    if (pad->press & 0x20) {
        GCL_ExecProc(work->proc, 0);
        GV_DestroyActor(&work->head);
    }
    menu_text_reset();
    menu_text_at(160, 120, 2);
    menu_printf(work->text);
}

int select_init(select_work *work, int map, int name)
{
    if (!GCL_GetOption('s')) {
        printf(select_no_menu);
        return -1;
    }
    work->list = parse_next();
    work->index = 0;
    work->dir = 0;
    select_move(work, 0);
    return 0;
}

void *select_new(int name, int map)
{
    select_work *work;

    work = actor_new(3, sizeof(select_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)select_act, 0, select_file);
        if (select_init(work, map, name) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}
