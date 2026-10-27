// The demo thread (0x8007BE1C-0x8007C37C): a recorded demo played from the CD stream (StreamPlay's, or the
// demodebug command's) or from a file on the development PC (demodebug's f option). The demo's own set-up, frame
// and end are demoplay.c's (demo_setup, demo_frame_play, demo_end).

#include "sdk.h"
#include "actor.h"
#include "control.h"
#include "display.h"
#include "fs.h"
#include "gcl.h"
#include "pad.h"
#include "startup.h"
#include "demothrd.h"
#include "demoplay.h"

extern int cmd_demo_proc;               // gamescript.c's: demodebug's p option, else -1

void demothrd_stream_act(demothrd_work *work);
void demothrd_stream_die(demothrd_work *work);
void PlayDemoSound(demothrd_work *work);
void demothrd_file_die(demothrd_work *work);

// Level 1. The second argument is not read.
int demothrd_new_stream(int flags, int unused)
{
    demothrd_work *work;

    work = actor_new(1, sizeof(demothrd_work));
    if (!work) {
        return 0;
    }
    work->flags = flags;
    work->frame = -1;
    actor_set_routines(&work->head, (actor_routine)demothrd_stream_act, (actor_routine)demothrd_stream_die,
                       "demothrd.c");
    work->maps = GM_CurrentMap;
    FS_StreamOpen();
    return 1;
}

// The file read whole to 0x80200000, 32 KB at a time. MakeFullPath, PCopen, PCread and PCclose do nothing in
// this build (fs.c, startup.c).
int demothrd_new_file(int flags, char *name)
{
    demothrd_work *work;
    int fd, size, n;
    char *p;

    work = actor_new(1, sizeof(demothrd_work));
    if (!work) {
        return 0;
    }
    work->flags = flags;
    work->frame = -1;
    actor_set_routines(&work->head, (actor_routine)PlayDemoSound, (actor_routine)demothrd_file_die, "demothrd.c");
    work->maps = GM_CurrentMap;
    demo_cache_init(0, 0);
    work->data = (int *)0x80200000;
    MakeFullPath(name, work->path);
    printf("Demo file = \"%s\"\n", work->path);
    fd = PCopen(work->path, 0, 0);
    if (fd < 0) {
        printf("\"%s\" not found\n", work->path);
        GV_DestroyActor(&work->head);
        return 0;
    }
    size = PClseek(fd, 0, 2);
    PClseek(fd, 0, 0);
    p = (char *)work->data;
    while (size > 0) {
        n = size;
        if (n > 0x8000) {
            n = 0x8000;
        }
        n = PCread(fd, p, n);
        if (n < 0) {
            PCclose(fd);
            GV_DestroyActor(&work->head);
            return 0;
        }
        size -= n;
        p += n;
    }
    PCclose(fd);
    return 1;
}

// Set up from the stream's first record; then the frame by the stream's time (in halves), the records
// before it skipped, until the demo's last frame or the stream's end.
void demothrd_stream_act(demothrd_work *work)
{
    int now, ok;
    int *p, *q;

    now = stream_time();
    if (work->frame == -1) {
        p = (int *)FS_StreamGetData(5);
        if (p) {
            ok = demo_setup(work, (demo_header *)(p - 1));
            stream_data_free((unsigned long *)p);
            if (!ok) {
                GV_DestroyActor(&work->head);
            }
            work->frame = 0;
        }
        return;
    }
    if (work->start == 0) {
        work->start = now - 2;
    }
    work->frame = (now - work->start) / 2;
    if (work->header->last < work->frame) {
        ok = 0;
    } else {
        ok = 1;
        while (1) {
            p = (int *)FS_StreamGetData(5);
            if (!p) {
                if (stream_is_ended() == 1) {
                    GV_DestroyActor(&work->head);
                }
                return;
            }
            q = p - 1;
            if (p[0] >= work->frame) {
                break;
            }
            stream_data_free((unsigned long *)p);
        }
        ok = demo_frame_play(work, (demo_frame *)q);
        if (!ok) {
            FS_StreamStop();
        } else {
            stream_data_free((unsigned long *)p);
        }
    }
    if (!ok) {
        GV_DestroyActor(&work->head);
    }
}

// The picture held after (display_hold 0x7FFF0000).
void demothrd_stream_die(demothrd_work *work)
{
    demo_end(work);
    FS_StreamClose();
    display_hold = 0x7FFF0000;
}

// The file demo's frame (the name is the string it prints at its first frame): the frame by VSync's count
// in halves, or one a call with flag 4, the records walked to it; ended after the last frame or by
// pad 2's button 0x40.
void PlayDemoSound(demothrd_work *work)
{
    int now, n;

    now = VSync(-1);
    if (work->frame == -1) {
        if (!demo_setup(work, (demo_header *)work->data)) {
            printf("Error:Initialize demo\n");
            GV_DestroyActor(&work->head);
        }
        work->frame = 0;
        return;
    }
    if (work->start == 0) {
        work->start = now - 2;
        printf("PlayDemoSound\n");
    }
    if (work->flags & 4) {
        n = work->frame + 1;
    } else {
        n = (now - work->start) / 2;
    }
    work->frame = n;
    if (work->header->last < n) {
        n = 0;
    } else {
        while (work->frame != work->data[1]) {
            work->data = (int *)((char *)work->data + work->data[0]);
        }
        n = demo_frame_play(work, (demo_frame *)work->data);
    }
    if (pads[1].status & 0x40) {
        n = 0;
    }
    if (!n) {
        GV_DestroyActor(&work->head);
    }
}

// demo_cache_init(1, 1), where the file demo began with (0, 0); then demodebug's procedure, if it gave one.
void demothrd_file_die(demothrd_work *work)
{
    demo_end(work);
    demo_cache_init(1, 1);
    if (cmd_demo_proc != -1) {
        GCL_ExecProc(cmd_demo_proc, 0);
    }
}
