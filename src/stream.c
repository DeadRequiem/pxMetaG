// Streaming from the disc (movies, voices, demos): a ring buffer kept filled by CD reads, holding packets.
// A packet is a word, size << 8 | type, then its data. Type 0xFF: back to the ring's start; 0xF0: the end;
// 0: used; bit 0x80: taken by a reader.
#include "sdk.h"
#include "error.h"
#include "fs.h"
#include "mts_new.h"

int func_8008B734(void);                // a position the clock can follow; negative for none

#define HEAD_TYPE(w) ((w) & 0xFF)
#define HEAD_SIZE(w) ((int)(w) >> 8)

int stream_tick_base = -1;              // the vertical blank the clock counts from, or -1
int stream_frame = 0;                   // 0: the clock counts vertical blanks; else it follows func_8008B734
int stream_stopped = 0;
int stream_ended = 1;
unsigned long *stream_pending = 0;      // a packet split at the ring's end, waiting to be moved

int stream_open_count;
int stream_reading;                     // a CD read is going on
int stream_sector;                      // the next sector to read
unsigned long *stream_ring;
unsigned long *stream_limit;            // how far the read may write
int stream_size;                        // bytes
unsigned long *stream_start;            // written, never read
unsigned long *now_data_top;            // the first packet not yet used
unsigned long *stream_write;            // where the read writes next
unsigned long *loaded_header;           // the last packet whose header is in
int stream_state;                       // -1 started, 1 running, 0 stopped

// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
int stream_read(cdbios_state *cd)
{
    unsigned long *h, *ring, *end;
    int size, room, used, ret;
    unsigned long *src, *dst;

    ret = 1;
    stream_write = cd->buffer + cd->got;
    if (stream_stopped || stream_ended) {
        goto stop;
    }
    h = loaded_header;
again:
    size = HEAD_SIZE(*h);
    if ((unsigned long *)((char *)h + size) > stream_write - 1) {
        goto full;
    }
    h = (unsigned long *)((char *)h + size);
    if (*(unsigned char *)h != 0xF0) {
        goto advance;
    }
    stream_ended = 1;
    loaded_header = h;
    goto stop;
full:
    if (stream_limit < (unsigned long *)((char *)h + size)) {
        goto wrap;
    }
    if (stream_limit >= stream_write + 512) {
        goto roomy;
    }
wrap:
    room = (char *)stream_ring + size - (char *)h;
    if (room < 0) {
        room += stream_size;
    }
    used = (char *)now_data_top - (char *)h;
    if (used < 0) {
        used += stream_size;
    }
    if (used < room) {
        goto pend;
    }
    dst = stream_ring;
    for (src = h; src < stream_write;) {
        *dst++ = *src++;
    }
    ring = stream_ring;
    cd->buffer = dst;
    *h = -1;
    stream_write = dst;
    stream_limit = (unsigned long *)((char *)dst + ((stream_size - ((char *)dst - (char *)ring)) & ~2047));
    loaded_header = ring;
    ret = 2;
    goto check;
advance:
    loaded_header = h;
    goto again;
roomy:
    if (stream_write < stream_limit) {
        goto check;
    }
    end = (unsigned long *)((char *)stream_ring + stream_size);
    if (stream_write < end) {
        *stream_write = -1;
    }
    ret = 2;
    stream_limit = end;
    cd->buffer = stream_ring;
    loaded_header = stream_ring;
    stream_write = stream_ring;
check:
    used = (char *)now_data_top - (char *)stream_write;
    if (used < 0) {
        used += stream_size;
    }
    if (used <= 2048) {
        goto stop;
    }
    if (stream_limit < stream_write) {
        assertion_failed("stream.c", 204);
    }
    return ret;
pend:
    stream_pending = h;
stop:
    stream_reading = 0;
    stream_sector = cd->sector + 1;
    if (stream_limit < stream_write) {
        assertion_failed("stream.c", 212);
    }
    return 0;
}

void stream_request(void)
{
    unsigned long *h, *src, *dst, *ring;
    int room, used;

    if (stream_pending) {
        h = stream_pending;
        room = (char *)stream_ring + HEAD_SIZE(*h) - (char *)h;
        if (room < 0) {
            room += stream_size;
        }
        used = (char *)now_data_top - (char *)h;
        if (used < 0) {
            used += stream_size;
        }
        if (used < room) {
            return;
        }
        SwEnterCriticalSection();
        dst = stream_ring;
        for (src = h; src < stream_write;) {
            *dst++ = *src++;
        }
        ring = stream_ring;
        *h = -1;
        stream_write = dst;
        stream_pending = 0;
        stream_limit = (unsigned long *)((char *)dst + ((stream_size - ((char *)dst - (char *)ring)) & ~2047));
        loaded_header = ring;
        SwExitCriticalSection();
    }
    stream_reading = 1;
    CDBIOS_ReadRequest(stream_write, stream_sector, 0, stream_read);
}

void FS_StreamTaskStart(int sector)
{
    if (stream_state) {
        assertion_failed("stream.c", 417);
    }
    stream_ended = 0;
    stream_stopped = 0;
    stream_sector = sector;
    stream_tick_base = -1;
    stream_frame = 0;
    stream_pending = 0;
    stream_state = -1;
    now_data_top = stream_ring;
    loaded_header = stream_ring;
    stream_write = stream_ring;
    stream_request();
}

int FS_StreamTaskState(void)
{
    return stream_state;
}

void FS_StreamTaskInit(void)
{
}

int FS_StreamSync(void)
{
    unsigned long *h, *ring, *end;
    int ended, reading, w, t, d;

    ended = stream_ended;
    reading = stream_reading;
    if (ended || stream_stopped) {
        stream_state = 0;
        return 0;
    }
    if (stream_state == -1) {
        if (reading == 1) {
            return 1;
        }
        stream_state = 1;
        stream_start = stream_ring;
    }
    h = now_data_top;
    if (h != loaded_header) {
        ring = stream_ring;
        end = (unsigned long *)((char *)ring + stream_size);
        do {
            w = *h;
            t = HEAD_TYPE(w);
            w = HEAD_SIZE(w);
            if (t == 0xFF) {
                h = stream_ring;
            } else {
                if (t != 0) {
                    break;
                }
                h = (unsigned long *)((char *)h + w);
                if (h == end) {
                    h = ring;
                }
            }
        } while (h != loaded_header);
    }
    now_data_top = h;
    if (reading || ended) {
        return 1;
    }
    d = (char *)stream_write - (char *)h;
    if (d < 0) {
        d += stream_size;
    }
    if (d < stream_size * 2 / 3) {
        stream_request();
    }
    return 1;
}

void FS_StreamCD(void)
{
}

// Other values leave i unset: the original reads whatever the register holds (docs/open-items.md).
int FS_StreamGetTop(int which)
{
    int i;

    switch (which) {
    case 0:
        i = 4;
        break;
    case 1:
        i = 5;
        break;
    }
    return fs_files[i].sector;
}

int FS_StreamInit(void *buf, int size)
{
    stream_ring = buf;
    stream_size = size;
    stream_limit = (unsigned long *)((char *)buf + size);
    printf("stream init %X %X\n", buf, size);
    stream_open_count = 0;
    return 1;
}

void FS_StreamStop(void)
{
    stream_stopped = 1;
    stream_ended = 1;
    stream_state = 0;
    CDBIOS_ForceStop();
}

void FS_StreamOpen(void)
{
    func_8008D160(1);
    stream_open_count++;
    func_8008D2F0(1);
}

void FS_StreamClose(void)
{
    func_8008D160(1);
    stream_open_count--;
    func_8008D2F0(1);
}

int FS_StreamIsEnd(void)
{
    return stream_open_count == 0;
}

unsigned long *FS_StreamGetData(int type)
{
    unsigned long *h, *ring, *end;
    int t, size;

    if (stream_stopped) {
        return 0;
    }
    h = now_data_top;
    if (h != loaded_header) {
        ring = stream_ring;
        end = (unsigned long *)((char *)ring + stream_size);
        do {
            t = HEAD_TYPE(*h);
            size = HEAD_SIZE(*h);
            if (t == 0xFF) {
                h = stream_ring;
            } else {
                if (t == type) {
                    *(unsigned char *)h = type | 0x80;
                    return h + 1;
                }
                h = (unsigned long *)((char *)h + size);
                if (h >= end) {
                    h = ring;
                }
            }
        } while (h != loaded_header);
    }
    return 0;
}

int stream_data_size(unsigned long *data)
{
    return HEAD_SIZE(data[-1]);
}

void stream_data_untake(unsigned long *data)
{
    if (data[-1] & 0x80) {
        *(unsigned char *)&data[-1] = data[-1] & 0x7F;
    }
}

void stream_data_free(unsigned long *data)
{
    data[-1] &= ~0xFF;
}

void stream_clear_type(unsigned long *data, int type)
{
    unsigned long *h, *stop;
    int size;

    if (stream_stopped) {
        return;
    }
    h = now_data_top;
    stop = data - 1;
    while (h != stop) {
        if (h == loaded_header) {
            return;
        }
        size = HEAD_SIZE(*h);
        if ((*h & 0xF) == type) {
            *(unsigned char *)h = 0;
            printf("clear %X\n", size);
        }
        h = (unsigned long *)((char *)h + size);
        if (h == (unsigned long *)((char *)stream_ring + stream_size)) {
            h = stream_ring;
        }
    }
}

void stream_dump(void)
{
    unsigned long *h;
    int t, size;

    h = now_data_top;
    printf("now_data_top %X loaded_header %X\n", h, loaded_header);
    printf("Tick %d\n", stream_time());
    while (h != loaded_header) {
        t = HEAD_TYPE(*h);
        size = HEAD_SIZE(*h);
        if (t == 0xFF) {
            h = stream_ring;
            continue;
        }
        if (t == 5) {
            printf("%08X TYPE %X size %d time %d\n", h, t, size, h[1]);
        } else {
            printf("%08X TYPE %X size %d\n", h, t, size);
        }
        h = (unsigned long *)((char *)h + size);
        if (h == (unsigned long *)((char *)stream_ring + stream_size)) {
            h = stream_ring;
        }
    }
}

int stream_is_ended(void)
{
    return stream_ended;
}

int stream_is_stopped(void)
{
    return stream_stopped;
}

void stream_clock_start(void)
{
    stream_tick_base = VSync(-1);
}

void stream_clock_follow(void)
{
    stream_tick_base = -1;
    stream_frame = 1;
}

// Following func_8008B734: 64 frames for each 105 of it; while it gives none, the clock counts on in vertical blanks.
int stream_time(void)
{
    int now, n;

    now = func_8008E644();
    if (stream_frame) {
        n = func_8008B734();
        if (n < 0) {
            if (stream_tick_base < 0) {
                return -1;
            }
            return now - stream_tick_base + stream_frame;
        }
        stream_tick_base = now;
        stream_frame = n * 64 / 105 + 1;
        return stream_frame;
    }
    return now - stream_tick_base;
}
