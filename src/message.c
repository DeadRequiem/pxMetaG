// Inter-actor messages, double-buffered: sent this frame, received next frame (gvd_act swaps, not while paused).
// Messages for one address are kept together, newest first; each carries the group's size.
#include "actor.h"
#include "error.h"
#include "message.h"

typedef struct {
    int count;
    message msg[16];
} message_buffer;

int message_current;                    // buffer read this frame; the other is written
message_buffer message_buffers[2];

void message_insert(message *m, int n)
{
    message *p;

    p = &m[n];
    for (n--; n >= 0; n--) {
        p[0] = p[-1];
        p--;
    }
}

void message_init(void)
{
    message_buffers[0].count = 0;
    message_buffers[1].count = 0;
    message_current = 0;
}

void message_swap(void)
{
    message_current = 1 - message_current;
    message_buffers[1 - message_current].count = 0;
}

// -1 when the buffer is full (16).
int message_send(message *msg)
{
    message_buffer *b;
    message *m;
    int n, count, address;

    b = &message_buffers[1 - message_current];
    n = b->count;
    if (n >= 16) {
        print_error("message-buffer full\n", 0);
        return -1;
    }
    m = b->msg;
    b->count = n + 1;
    address = msg->address;
    count = 0;
    for (; n > 0; n--) {
        if (m->address == address) {
            count = m->count;
            message_insert(m, n);
            break;
        }
        m++;
    }
    *m = *msg;
    m->count = count + 1;
    return 0;
}

// Returns the group's size (0 if none, or while anything is paused); *out = newest, the rest follow it.
int message_receive(int address, message **out)
{
    message_buffer *b;
    message *m;
    int n;

    if (actor_pause_mask) {
        return 0;
    }
    b = &message_buffers[message_current];
    n = b->count;
    if (n == 0) {
        return 0;
    }
    m = b->msg;
    for (n--; n >= 0; n--) {
        if (m->address == address) {
            *out = m;
            return m->count;
        }
        m++;
    }
    return 0;
}
