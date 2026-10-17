// Subtitles: an actor that reads a stream's subtitle block, shows and takes down its texts by the stream's
// position, and runs its mouth script, which sets six speakers' mouth levels (talk_mouth reads them).
#include "sdk.h"
#include "actor.h"
#include "error.h"
#include "fs.h"
#include "jimctrl.h"

extern int str_status;

int func_8008B734(void);
void func_800471D4(int kind, void *p);
void func_8004BCE0(char *text, int b);
void func_8004BD24(void);

// The start of a subtitle block; the offsets are from it.
typedef struct {
    int start;                          // in the script's time
    int end;
    short script;
    short entry;                        // the first text (all zero: none)
    int table;                          // 36-byte entries, func_800471D4's slot 3
} jimctrl_head;

typedef struct {
    actor head;
    int state;                          // 0 waiting for a block, 1 for its start, 2 running it
    int mode;                           // the stream's mode; 1: texts not drawn
    int f28;
    int f2C;
    int time;                           // the script's time (func_8008B734's position / 4); -1 before it starts
    jimctrl_head *block;                // the block running, or 0
    unsigned char *script;
    int speaker;
    int wait;                           // time to the script's next command
    int *entry;                         // the next text: next offset, time, length, then the text
    int end;                            // when the text shown goes, or 0
} jimctrl_work;

void jimctrl_act(jimctrl_work *work);
void jimctrl_die(jimctrl_work *work);

typedef struct {
    unsigned short name;
    unsigned char cue;
    unsigned char level;
} jimctrl_speaker;

char *jimctrl_text = 0;                 // the current text, or 0 (set whether or not it is drawn)

jimctrl_work jimctrl_actor;
char jimctrl_block[4096];
jimctrl_speaker jimctrl_speakers[6];
int jimctrl_count;                      // texts shown

// A speaker's mouth (1 to 6): 4 sets cue, below 4 is its level.
void jimctrl_set(int speaker, int level)
{
    jimctrl_speaker *s;

    s = &jimctrl_speakers[speaker - 1];
    if (level == 4) {
        s->cue = 1;
    } else if (level < 4) {
        s->level = level;
    }
}

// cue << 8 | level of the speaker named, cue cleared; 0 if none is.
int jimctrl_get(int name)
{
    jimctrl_speaker *s;
    unsigned char *p;
    int i, v;

    s = jimctrl_speakers;
    i = 0;
    p = &s->cue;
    for (; i < 6; i++) {
        if (s->name == name) {
            v = p[0];
            p[0] = 0;
            return v << 8 | p[1];
        }
        p += 4;
        s++;
    }
    return 0;
}

void jimctrl_clear_names(void)
{
    int i;

    for (i = 5; i >= 0; i--) {
        jimctrl_speakers[i].name = 0;
    }
}

void jimctrl_set_name(int speaker, int name)
{
    jimctrl_speakers[speaker - 1].name = name;
}

void jimctrl_nothing(int a, int b)
{
}

void jimctrl_close(jimctrl_work *work)
{
    jimctrl_speaker *s;
    int i;

    if (work->entry) {
        func_8004BD24();
    }
    if (work->script) {
        s = jimctrl_speakers;
        for (i = 0; i < 6; i++) {
            s->cue = 0;
            s->level = 0;
            s++;
        }
    }
}

void jimctrl_act(jimctrl_work *work)
{
    int time, size, next, c;
    unsigned long *data;
    jimctrl_head *h;
    char *b;
    int *e, *p;
    char *text;

    if (stream_is_stopped()) {
        GV_DestroyActor(&work->head);
    }
    time = func_8008B734();
    if (time < 0 || !str_status) {
        if (work->time >= 0) {
            GV_DestroyActor(&work->head);
        }
        return;
    }
    time >>= 2;
    switch (work->state) {
    case 0:
        data = FS_StreamGetData(3);
        if (!data) {
            return;
        }
        size = stream_data_size(data);
        if (size >= 4096) {
            assertion_failed("jimctrl.c", 208);
        }
        memcpy(jimctrl_block, data, size);
        stream_data_free(data);
        if (!work->block) {
            b = jimctrl_block;
            h = (jimctrl_head *)b;
            work->block = h;
            work->script = (unsigned char *)b + h->script;
            e = (int *)(b + h->entry);
            if (e[0] == 0 && e[1] == 0 && e[2] == 0) {
                e = 0;
            }
            work->entry = e;
            work->end = 0;
            work->wait = 0;
            func_800471D4(3, b + h->table);
        }
        work->state = 1;
    case 1:
        if (time < work->block->start) {
            return;
        }
        work->time = work->block->start;
        work->state = 2;
    case 2:
        p = work->entry;
        if (p) {
            if (work->end == 0) {
                if (time >= p[1]) {
                    text = (char *)(p + 4);
                    switch (work->mode) {
                    case 0:
                    case 2:
                        func_8004BCE0(text, 0);
                        break;
                    case 1:
                        break;
                    }
                    jimctrl_text = text;
                    jimctrl_count++;
                    work->end = p[1] + p[2];
                }
            } else if (time >= work->end) {
                switch (work->mode) {
                case 0:
                case 2:
                    func_8004BD24();
                    break;
                case 1:
                    break;
                }
                work->end = 0;
                next = p[0];
                jimctrl_text = 0;
                p = next ? (int *)((char *)p + next) : 0;
                work->entry = p;
            }
        }
        if (work->script) {
            while (work->time < time) {
                work->time++;
                if (--work->wait > 0) {
                    continue;
                }
                // Top bit set: the level in bits 4-6 and the wait in the low 4. Otherwise by the high 4 bits:
                // 0 end, 1 a level and a wait byte, 2 a speaker's name (2 bytes), 4 the speaker to set,
                // 5 a level and a 2-byte wait, 6 a wait byte and two 2-byte values (unused).
                do {
                    c = *work->script++;
                    if (c & 0x80) {
                        jimctrl_set(work->speaker, (c >> 4) & 7);
                        work->wait = c & 0xF;
                    } else {
                        switch (c >> 4) {
                        case 0:
                            printf("KUTIPAKU END\n");
                            jimctrl_set(work->speaker, 0);
                            work->script = 0;
                            goto done;
                        case 1:
                            jimctrl_set(work->speaker, c & 0xF);
                            work->wait = *work->script++;
                            break;
                        case 2:
                            jimctrl_set_name(c & 0xF, work->script[0] << 8 | work->script[1]);
                            work->script += 2;
                            break;
                        case 4:
                            work->speaker = c & 0xF;
                            break;
                        case 5:
                            jimctrl_set(work->speaker, c & 0xF);
                            work->wait = work->script[0] << 8 | work->script[1];
                            work->script += 2;
                            break;
                        case 6:
                            work->wait = *work->script++;
                            jimctrl_nothing(work->script[0] << 8 | work->script[1],
                                            work->script[2] << 8 | work->script[3]);
                            break;
                        }
                    }
                } while (work->wait <= 0);
            }
        }
done:
        if (work->block->end < time) {
            work->block = 0;
            work->state = 0;
        }
    }
}

void jimctrl_die(jimctrl_work *work)
{
    jimctrl_close(work);
    jimctrl_text = 0;
    FS_StreamClose();
}

// The subtitle actor for the stream playing; mode 1 shows no texts.
void *jimctrl_new(int mode)
{
    jimctrl_work *work;
    unsigned long *data;

    work = &jimctrl_actor;
    data = FS_StreamGetData(4);
    if (data) {
        work->f28 = *data;
        stream_data_free(data);
        jimctrl_clear_names();
        actor_add(1, &work->head, 0);
        actor_set_routines(&work->head, (actor_routine)jimctrl_act, (actor_routine)jimctrl_die, "jimctrl.c");
        work->mode = mode;
        FS_StreamOpen();
        work->f2C = 0;
        work->time = -1;
        work->block = 0;
        work->state = 0;
        jimctrl_count = 0;
        return work;
    }
    // No return here: the value left is FS_StreamGetData's 0. StreamPlay ignores it.
}

char *jimctrl_current_text(void)
{
    return jimctrl_text;
}

int jimctrl_text_count(void)
{
    return jimctrl_count;
}

jimctrl_speaker *jimctrl_get_speakers(void)
{
    return jimctrl_speakers;
}
