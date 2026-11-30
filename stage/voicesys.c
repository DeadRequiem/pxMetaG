// Stage voice streams: the 'v' option's list of up to 32 played in turn, each loaded and held until let begin, or a
// run of its entries out of turn; the messages to its name and other files' code drive it.
#include "sdk.h"
#include "actor.h"
#include "mem.h"
#include "message.h"
#include "strctrl.h"
#include "gcl.h"
#include "voicesys.h"

typedef struct {
    actor head;
    int name;
    int over;
} voicesys_work;

typedef struct {
    int flags;                          // 1 the list stays on its entry, 2 a run out of turn
    int held;                           // the list's stream loaded and held, -1 once let begin
    int wait;                           // frames before the next look
    int starts;                         // the list's held streams yet to begin
    int index;
    int next;                           // the list's next stream, -1 none
    int run_starts;                     // the run's streams yet to begin
    int run_index;
    int run_next;
    int stop;                           // this frame: 1 a stream playing stopped, 2 one at any stage
    int closing;                        // 1 none after the next that plays, 2 none more
    int list[33];                       // the 'v' option's, -1 ended
} voicesys_stream_work;

extern int gamed_over_state;            // gamed.c's
// In each stage's data:
extern voicesys_stream_work voicesys_stream;   // the one stream state
extern char voicesys_file[];            // "voicesys.c"

// The stream state cleared and any stream stopped; the list, to fill.
int *voicesys_reset(int n)
{
    mem_clear((char *)&voicesys_stream, sizeof(voicesys_stream));
    voicesys_stream.starts = 0;
    voicesys_stream.index = 0;
    voicesys_stream.next = -1;
    voicesys_stream.list[0] = -1;
    voicesys_stream.stop = 0;
    voicesys_stream.wait = 5;
    GM_StreamPlayStop();
    return voicesys_stream.list;
}

// One more of the list's held streams may begin.
void voicesys_go(void)
{
    if (voicesys_stream.closing == 0) {
        voicesys_stream.starts++;
    }
}

void voicesys_stop_playing(void)
{
    voicesys_stream.stop = 1;
}

void voicesys_stop_now(void)
{
    voicesys_stream.stop = 2;
}

void voicesys_set_flags(int flags)
{
    voicesys_stream.flags = flags;
}

// The frame's stream work: with none loaded the next of the list or the run, held; a held one let begin when asked.
void voicesys_stream_frame(void)
{
    int n;

    if (voicesys_stream.wait) {
        voicesys_stream.wait--;
        return;
    }
    switch (strctrl_status()) {
    case 0:
        if (voicesys_stream.stop == 2) {
            GM_StreamPlayStop();
            voicesys_stream.wait = 1;
        }
        break;
    case 1:
        if (actor_pause_mask) {
            return;
        }
        if (voicesys_stream.stop == 2) {
            GM_StreamPlayStop();
            voicesys_stream.wait = 0;
        }
        if (!(voicesys_stream.flags & 2)) {
            if (voicesys_stream.starts) {
                voicesys_stream.starts--;
                strctrl_start();
                voicesys_stream.held = -1;
            }
        } else if (voicesys_stream.run_starts) {
            voicesys_stream.run_starts--;
            strctrl_start();
        }
        break;
    case 2:
        if (voicesys_stream.stop) {
            GM_StreamPlayStop();
            voicesys_stream.wait = 5;
        } else if (voicesys_stream.closing == 1) {
            voicesys_stream.closing = 2;
        }
        break;
    default:
        if (voicesys_stream.closing == 2) {
            break;
        }
        if (!(voicesys_stream.flags & 2)) {
            n = voicesys_stream.next;
            if (n != -1) {
                VoxStream(n, 0x40000000);
                voicesys_stream.held = n;
                if (!(voicesys_stream.flags & 1)) {
                    voicesys_stream.index++;
                    voicesys_stream.next = voicesys_stream.list[voicesys_stream.index];
                }
            }
        } else if (voicesys_stream.run_starts <= 0) {
            voicesys_stream.flags &= ~2;
            n = voicesys_stream.held;
            if (n != -1) {
                VoxStream(n, 0x40000000);
            }
        } else {
            n = voicesys_stream.run_next;
            if (n != -1) {
                VoxStream(n, 0x40000000);
                voicesys_stream.run_index++;
                voicesys_stream.run_next = voicesys_stream.list[voicesys_stream.run_index];
            }
        }
        break;
    }
    voicesys_stream.stop = 0;
}

// The list from entry n; a stream not playing stopped.
void voicesys_start_at(int n)
{
    int status;

    status = strctrl_status();
    if (voicesys_stream.closing == 0) {
        voicesys_stream.starts = 0;
        voicesys_stream.index = n;
        voicesys_stream.next = voicesys_stream.list[n];
        if (status != 2) {
            GM_StreamPlayStop();
        }
    }
}

// A run of the list's entries from entry i, n of them let begin; a stream not playing stopped. Then the list's held
// stream again.
void voicesys_play_run(int i, int n)
{
    int status;

    status = strctrl_status();
    if (voicesys_stream.closing == 0) {
        voicesys_stream.run_index = i;
        voicesys_stream.run_next = voicesys_stream.list[i];
        voicesys_stream.run_starts = n;
        if (status != 2) {
            GM_StreamPlayStop();
            voicesys_stream.wait = 5;
        }
        voicesys_stream.flags |= 2;
    }
}

int voicesys_in_run(void)
{
    if (voicesys_stream.flags & 2) {
        return 1;
    }
    return 0;
}

// The run cut short: a stream not playing stopped; with 1, one playing too.
void voicesys_end_run(int n)
{
    if (voicesys_stream.closing == 0 && (voicesys_stream.flags & 2)) {
        voicesys_stream.run_starts = 0;
        if (strctrl_status() != 2) {
            GM_StreamPlayStop();
            voicesys_stream.wait = 5;
        } else if (n == 1) {
            voicesys_stop_playing();
        }
    }
}

void voicesys_close(void)
{
    if (voicesys_stream.closing == 0) {
        voicesys_stream.closing = 1;
    }
}

void voicesys_empty(void)
{
}

void voicesys_act(voicesys_work *work)
{
    message *msg;
    int n;

    if (gamed_over_state > 0) {
        work->over = 1;
        return;
    }
    for (n = message_receive(work->name, &msg); n > 0; n--, msg++) {
        switch (msg->data[0]) {         // words not found, but for "kill"
        case 0x8298:
            voicesys_go();
            break;
        case 0x4B0D:
            voicesys_play_run(msg->data[1], 1);
            break;
        case 0xF7E9:
            voicesys_stop_playing();
            break;
        case 0x3223:
            GM_StreamPlayStop();
            GV_DestroyActor(&work->head);
            return;
        }
    }
    if (!work->over) {
        voicesys_stream_frame();
    }
}

void voicesys_die(voicesys_work *work)
{
    voicesys_empty();
}

int voicesys_init(voicesys_work *work, int name, int map)
{
    unsigned char *p;
    int *list;
    int i;

    if (GCL_GetOption('v')) {
        list = voicesys_reset(0);
        for (i = 32; i > 0; i--) {
            p = parse_next();
            if (!p) {
                *list = -1;
                break;
            }
            *list = parse_int(p);
            list++;
        }
    }
    voicesys_start_at(0);
    work->name = name;
    return 0;
}

void *voicesys_new(int name, int map)
{
    voicesys_work *work;

    work = actor_new(3, sizeof(voicesys_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)voicesys_act, (actor_routine)voicesys_die, voicesys_file);
        if (voicesys_init(work, name, map) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}
