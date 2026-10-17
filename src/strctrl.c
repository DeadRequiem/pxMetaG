// The stream player: one actor that reads a stream from the CD (a voice's sound, a demo, subtitles) and starts
// each part when the stream's clock reaches it; a stream asked for while one plays is kept and begun after it.
#include "sdk.h"
#include "actor.h"
#include "control.h"
#include "display.h"
#include "fs.h"
#include "gcl.h"
#include "jimctrl.h"
#include "sound.h"
#include "strctrl.h"

extern int GM_GameStatus;               // gamed.c's
extern unsigned short D_800B2D50;       // bit 6 prints the stream's status

int sd_str_play(void);
void func_8007BE1C(int a, int b);

typedef struct {
    actor head;
    short state;                        // 0 none, 1 starting, 2 ready, 3 playing
    short phase;                        // 1 held until strctrl_start, 2 a part begun
    short demo;                         // a demo was begun: the picture held at the end
    short mode;                         // 0 a voice, 1 a script's, 2 a demo
    int f28;
    int map;
    int code;                           // the last asked for
    unsigned long *data;                // the part waiting for its time
    int proc;                           // run when it ends, or -1
} strctrl_work;

void strctrl_wait(strctrl_work *work);
void StreamPlay(strctrl_work *work);
void strctrl_die(strctrl_work *work);

// The stream asked for while one played.
int strctrl_next_code = 0;
int strctrl_next_flags = 0;
int strctrl_next_mode = 0;
strctrl_work strctrl_actor;

// While the stream's task stops: then the actor goes.
void strctrl_wait(strctrl_work *work)
{
    printf("FS_StreamTaskState = %d\n", FS_StreamTaskState());
    if (!FS_StreamTaskState()) {
        GV_DestroyActor(&work->head);
    }
}

void StreamPlay(strctrl_work *work)
{
    int head;
    int time;

    GM_CurrentMap = work->map;
    FS_StreamSync();
    switch (work->state) {
    case 1:
        if (FS_StreamTaskState() < 0) {
            return;
        }
        work->state = 2;
    case 2:
        if (work->phase) {
            return;
        }
        work->state = 3;
        GM_GameStatus |= 0x20;
        work->data = FS_StreamGetData(16);
        stream_clock_start();
        work->phase = 1;
        return;
    case 3:
next:
        if (!work->data) {
            work->data = FS_StreamGetData(16);
            if (!work->data) {
                goto wait;
            }
        }
        head = *work->data;
        time = head >> 8;
        if (stream_time() < time || stream_is_stopped()) {
            goto wait;
        }
        switch (head & 0xFF) {
        case 1:
            if (!sd_str_play()) {
                stream_clear_type(work->data, 1);
                printf("START PCM %d\n", time);
                stream_clock_follow();
                sound_send(work->mode == 0 ? 0xE0000001 : 0xE0000000, 0);
                break;
            }
            printf("Double Pcm !!\n");
            return;
        case 5:
            printf("START DEMO\n");
            display_hold = 3;
            func_8007BE1C(1, 0);
            work->demo = 1;
            break;
        case 3:
            printf("START JIMAKU( type %d )\n", work->mode);
            jimctrl_new(work->mode);
            break;
        default:
            printf("??? WRONG TYPE HEADER!!\n");
        }
        stream_data_free(work->data);
        work->data = 0;
        work->phase = 2;
        goto next;
wait:
        if (work->phase == 2 && !FS_StreamIsEnd()) {
            work->phase = 0;
        }
        if (work->phase && !stream_is_stopped()) {
            return;
        }
        if (FS_StreamIsEnd() && !FS_StreamSync()) {
            printf("StreamPlay end\n");
            if (work->demo) {
                display_hold = 0x7FFF0000;
            }
            work->head.act = (actor_routine)strctrl_wait;
        }
    }
}

// The procedure asked for at the end, then the stream kept for after this one.
void strctrl_die(strctrl_work *work)
{
    int proc;

    proc = work->proc;
    work->state = 0;
    GM_GameStatus &= ~0x20;
    if (proc >= 0) {
        work->proc = -1;
        GCL_ExecProc(proc, 0);
    }
    if (strctrl_next_code) {
        NewStream(strctrl_next_code, strctrl_next_flags, strctrl_next_mode);
        strctrl_next_code = 0;
    }
}

// Flags: negative, a procedure in the low 16 bits to run at the end; 0x40000000, held until strctrl_start.
void *NewStream(int code, int flags, int mode)
{
    printf("NewStream %d\n", code);
    if (strctrl_actor.state) {
        printf("pend!!\n");
        if (strctrl_next_code && strctrl_next_flags < 0) {
            GCL_ExecProc(strctrl_next_flags & 0xFFFF, 0);
        }
        GM_StreamPlayStop();
        strctrl_next_code = code;
        strctrl_next_flags = flags;
        strctrl_next_mode = mode;
        return &strctrl_actor;
    }
    FS_StreamInit((void *)0x801E7800, 0x18000);
    actor_add(1, &strctrl_actor.head, 0);
    actor_set_routines(&strctrl_actor.head, (actor_routine)StreamPlay, (actor_routine)strctrl_die, "strctrl.c");
    strctrl_actor.state = 1;
    if (flags < 0) {
        strctrl_actor.proc = flags & 0xFFFF;
    } else {
        strctrl_actor.proc = -1;
    }
    if (flags & 0x40000000) {
        strctrl_actor.phase = 1;
    } else {
        strctrl_actor.phase = 0;
    }
    strctrl_actor.mode = mode;
    strctrl_actor.demo = 0;
    strctrl_actor.map = GM_CurrentMap;
    FS_StreamTaskStart(code);
    return &strctrl_actor;
}

// -1 none, 0 starting, 1 ready (or starting with the task still busy: 2), 2 playing.
int strctrl_status(void)
{
    int s;
    int stopped;

    s = strctrl_actor.state - 1;
    if (D_800B2D50 & 0x40) {
        stopped = stream_is_stopped();
        printf("stream status = %d %d %d\n", s, stopped, FS_StreamIsEnd());
    }
    if (s == -1 && FS_StreamTaskState()) {
        return 2;
    }
    return s;
}

// A held stream let begin.
void strctrl_start(void)
{
    if (strctrl_actor.state == 1 || strctrl_actor.state == 2) {
        strctrl_actor.phase = 0;
    } else {
        printf("stream is not ready\n");
    }
}

void GM_StreamPlayStop(void)
{
    printf("GM_StreamPlayStop\n");
    FS_StreamStop();
    if (strctrl_actor.state == 1 || strctrl_actor.state == 2) {
        actor_destroy_listed(&strctrl_actor.head);
    }
}

void strctrl_cancel(void)
{
    strctrl_actor.proc = -1;
}

int strctrl_last_code(void)
{
    return strctrl_actor.code;
}

// A demo's stream (its code counted from the demo file's start).
void *strctrl_demo(int code, int flags)
{
    strctrl_actor.code = code;
    GM_GameStatus |= 0x20;
    code += FS_StreamGetTop(1);
    srand(1);
    return NewStream(code, flags, 2);
}

// A voice (from the voice file's start), unless GM_GameStatus has 0x4000000.
void *VoxStream(int code, int flags)
{
    strctrl_actor.code = code;
    if (GM_GameStatus & 0x4000000) {
        return 0;
    }
    printf("VoxStream %d\n", code);
    if (!(flags & 0x40000000)) {
        GM_GameStatus |= 0x20;
    }
    return NewStream(code + FS_StreamGetTop(0), flags, 0);
}

// A voice with the subtitles' mode 1 (the script's).
void *strctrl_play(int code, int flags)
{
    strctrl_actor.code = code;
    return NewStream(code + FS_StreamGetTop(0), flags, 1);
}
