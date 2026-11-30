// The task system (the file's own assertions name it): twelve tasks, the lowest number running first of those
// ready, each a BIOS thread switched with ChangeTh (from interrupts, through the thread table). Tasks pass 16-byte
// messages, wait for vertical blanks, sleep and wake, and wait on 32 locks; task 0 starts and ends tasks and task 11
// reads the debug console. The assertions give the original file's line numbers.
#define MTS_NEW_C                       // printf and fprintf are defined here, with no arguments
#include "sdk.h"
#include "mts_new.h"
#include "sysmisc.h"

// A task's vertical-blank wait (mts_vbl_table, one a task); waiting ones are listed from mts_vbl_head by task.
typedef struct mts_vbl {
    struct mts_vbl *next;
    int task;                           // 0: free
    int woke;                           // the count when it last woke
    unsigned int until;                 // the count to wake at
    int (*test)(void);                  // when set, must give nonzero too
} mts_vbl;

// A task. States: 0 none, 1 sending, 2 receiving, 3 ready, 4 sleeping, 5 waiting for a vertical blank, 6 waiting
// for a lock. While receiving, from is the sender wanted: -2 any, -1 or -4 a send from interrupts; after it, the
// sender (-3 when cancelled; for -4 with sends counted, their count).
typedef struct {
    signed char state;
    signed char next;                   // the next task sending to the same receiver
    signed char senders;                // the first task sending to this one, -1 none
    signed char from;
    mts_vbl *vbl;
    void *msg;                          // the message (from interrupts: a test, when set); before the start, the entry
    signed char wakeups;                // wakes while ready, kept for the next sleep
    signed char lock_next;              // the next task waiting for the lock this one holds
    unsigned char ipend;                // sends from interrupts while not receiving
    signed char want;                   // the task sent to or received from
    void *stack;                        // its top
    int stack_size;
    int thread;                         // the BIOS's (OpenTh)
    struct TCB *tcb;                    // the thread's registers
} mts_task;

// The file's assertion; line is the original file's.
#define MTS_ASSERT(cond, line, args) \
    if (!(cond)) { \
        printf("assertion faled : %s line %d : Task %d\n", "mts_new.c", line, mts_cur); \
        printf args; \
        printf("\n"); \
        mts_print_tasks(); \
    }

extern mts_vbl *mts_vbl_list;           // where mts_wait_vbl's search starts
extern mts_vbl *mts_vbl_prev;           // the node before the one searched
extern signed char mts_locks[32];       // each lock's holder, -1 none
extern mts_task mts_tasks[12];
extern int mts_cur;                     // the running task
extern int mts_ready;                   // a bit a ready task
extern char mts_stack0[512];            // task 0's stack
extern char mts_stack11[1024];          // task 11's stack
extern int mts_next;                    // the task chosen to run
extern mts_vbl mts_vbl_table[8];

// Every task's thread starts here: its entry, then its end. An inline function whose address is taken: the compiler
// writes it after the file's last function.
static __inline__ void task_start_body(void)
{
    ExitCriticalSection();
    printf("TASK START: %d %X\n", mts_cur, mts_tasks[mts_cur].msg);
    ((void (*)(void))mts_tasks[mts_cur].msg)();
    mts_ext_tsk();
    MTS_ASSERT(0, 421, ("task_start_body"));
}

static __inline__ mts_vbl *get_new_vbl_control_table(void)
{
    int i;

    for (i = 0; i < 8; i++) {
        if (!mts_vbl_table[i].task) {
            return &mts_vbl_table[i];
        }
    }
    MTS_ASSERT(0, 494, ("get_new_vbl_control_table"));
    return 0;
}

// The task to run: next, or else the lowest ready one; 1 when it is not the running one (the caller switches to it).
static __inline__ int mts_switch(int next)
{
    int i;
    int bit;

    mts_next = next;
    if (mts_next < 0) {
        for (bit = 1, i = 0; i < 12; i++, bit <<= 1) {
            if (mts_ready & bit) {
                break;
            }
        }
        mts_next = i;
    }
    if (mts_next == mts_cur) {
        return 0;
    }
    mts_cur = mts_next;
    return 1;
}

int mts_event = 0;                      // the trap event (mts_init)
void (*mts_vsync_cb)() = 0;
int mts_vbl_count = -1;                 // VSync(-1) at the last vertical blank; -1 until mts_vsync_start
mts_vbl mts_vbl_head = { 0, 0, -1, 0, 0 }; // the waiting list's head

// The running task's vertical-blank wait, taken from mts_vbl_table if it has none.
void mts_vbl_open(void)
{
    mts_vbl *v;
    mts_task *t;
    int task;

    if (!mts_tasks[mts_cur].vbl) {
        task = mts_cur;
        t = &mts_tasks[task];
        v = get_new_vbl_control_table();
        t->vbl = v;
        v->next = 0;
        v->task = task;
        v->woke = 0;
        v->until = 0;
        v->test = 0;
    }
}

// A test the running task's vertical-blank wait must also pass.
void mts_set_vbl_test(int (*test)(void))
{
    mts_tasks[mts_cur].vbl->test = test;
}

// Run first at each vertical blank.
void mts_set_vsync_cb(void (*cb)())
{
    mts_vsync_cb = cb;
}

// VSyncCallback's: the count; each waiting task whose time has come (and whose test passes) made ready; when the first
// of them (task 0 aside) comes before the running one, a switch through the thread table, as this runs in the
// interrupt.
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
void mts_vsync(void)
{
    mts_vbl *p;
    mts_vbl *prev;
    int first;
    mts_task *t;

    first = -1;
    mts_vbl_count = VSync(-1);
    if (mts_vsync_cb) {
        mts_vsync_cb();
    }
    prev = &mts_vbl_head;
    for (p = mts_vbl_head.next; p; p = p->next) {
        if (mts_vbl_count >= p->until && (!p->test || p->test())) {
            p->woke = mts_vbl_count;
            t = &mts_tasks[p->task];
            t->state = 3;
            mts_ready |= 1 << p->task;
            if (first < 0) {
                first = p->task;
            }
            prev->next = p->next;
        } else {
            prev = p;
        }
    }
    if (first > 0 && first < mts_cur && mts_switch(-1)) {
        **(struct TCB ***)0x108 = mts_tasks[mts_cur].tcb;
    }
}

void mts_vsync_start(void)
{
    if (mts_vbl_count == -1) {
        mts_vbl_count = VSync(-1);
        VSyncCallback(mts_vsync);
    }
}

// Waits frames vertical blanks from its last wake (at least to the next one). 1 when it woke on the one asked for, 0
// when later.
int mts_wait_vbl(int frames)
{
    mts_vbl *v;
    mts_vbl *p;

    v = mts_tasks[mts_cur].vbl;
    MTS_ASSERT(v, 657, ("waitvbl %d", mts_cur));
    v->until = v->woke + frames;
    if (v->until < mts_vbl_count) {
        v->until = mts_vbl_count + 1;
    }
    SwEnterCriticalSection();
    mts_vbl_prev = mts_vbl_list = &mts_vbl_head;
    for (p = mts_vbl_list; p; p = p->next) {
        if (v->task < p->task) {
            v->next = mts_vbl_prev->next;
            mts_vbl_prev->next = v;
            break;
        }
        if (!p->next) {
            p->next = v;
            v->next = 0;
            break;
        }
        mts_vbl_prev = p;
    }
    mts_tasks[mts_cur].state = 5;
    mts_ready &= ~(1 << mts_cur);
    if (mts_switch(-1)) {
        ChangeTh(mts_tasks[mts_cur].thread);
    }
    SwExitCriticalSection();
    return v->until >= mts_vbl_count;
}

// The thread's status register given 0x400.
static __inline__ void task_create(int task, void (*entry)(), void *stack)
{
    mts_task *t;

    SwEnterCriticalSection();
    t = &mts_tasks[task];
    MTS_ASSERT(entry && stack, 717, ("task_create %x %x", entry, stack));
    t->senders = -1;
    t->next = -1;
    t->msg = entry;
    t->vbl = 0;
    t->thread = OpenTh(task_start_body, (unsigned long)stack, GetGp());
    t->tcb = *(struct TCB **)0x110 + (t->thread & 0xFF);
    t->tcb->reg[35] = 0x400;
    t->state = 3;
    mts_ready |= 1 << task;
    t->ipend = 0;
    SwExitCriticalSection();
}

// Straight into the receiver's message when it waits for this task or any; otherwise the sender waits, last in the
// receiver's queue.
void mts_send(int dst, mts_msg *msg)
{
    mts_task *t;
    mts_task *me;
    signed char n;
    mts_msg *d;

    MTS_ASSERT(dst >= 0 && dst < 12U, 776, ("send dst %d", dst));
    t = &mts_tasks[dst];
    MTS_ASSERT(t->state, 779, ("send state DEAD %d", dst));
    SwEnterCriticalSection();
    if (t->state == 2 && (t->from == -2 || t->from == mts_cur)) {
        t->from = mts_cur;
        d = t->msg;
        d->code = msg->code;
        d->task = msg->task;
        d->entry = msg->entry;
        d->stack = msg->stack;
        t->state = 3;
        mts_ready |= 1 << dst;
        t->msg = 0;
    } else {
        me = &mts_tasks[mts_cur];
        me->state = 1;
        me->msg = msg;
        mts_ready &= ~(1 << mts_cur);
        me->want = dst;
        if (t->senders < 0) {
            t->senders = mts_cur;
        } else {
            t = &mts_tasks[t->senders];
            while (t->next >= 0) {
                n = t->next;
                t = &mts_tasks[n];
            }
            t->next = mts_cur;
        }
        me->next = -1;
    }
    if (mts_switch(-1)) {
        ChangeTh(mts_tasks[mts_cur].thread);
    }
    SwExitCriticalSection();
}

// From interrupts: wakes a task receiving -1 or -4 (its message pointer then a test, when set); otherwise counted. 1
// when a task woke.
int mts_isend(int dst)
{
    mts_task *t;

    MTS_ASSERT(dst >= 1 && dst <= 10, 845, ("isend dst %d", dst));
    t = &mts_tasks[dst];
    MTS_ASSERT(t->state, 847, ("isend state DEAD %d", dst));
    if (t->state == 2 && (t->from == -1 || t->from == -4)) {
        if (t->msg && !((int (*)(void))t->msg)()) {
            return 0;
        }
        t->state = 3;
        mts_ready |= 1 << dst;
        t->msg = 0;
    } else {
        t->ipend++;
        return 0;
    }
    if (dst < mts_cur && mts_switch(-1)) {
        **(struct TCB ***)0x108 = mts_tasks[mts_cur].tcb;
    }
    return 1;
}

// src: a task, -2 any, -1 or -4 a send from interrupts (-4 takes those counted before at once). Returns from.
int mts_receive(int src, mts_msg *msg)
{
    mts_task *me;
    mts_task *t;
    mts_task *p;
    int s;
    int prev;
    mts_msg *d;

    MTS_ASSERT(src == -2 || src == -1 || src == -4 || (src >= 0 && src < 12U), 896, ("rcv src %d", src));
    if (src >= 0) {
        MTS_ASSERT(mts_tasks[src].state, 897, ("rcv state DEAD %d", src));
    }
    me = &mts_tasks[mts_cur];
    SwEnterCriticalSection();
    me->want = src;
    if (src == -1) {
        me->from = -1;
        me->state = 2;
        me->msg = msg;
        mts_ready &= ~(1 << mts_cur);
        me->ipend = 0;
    } else if (src == -4) {
        if (me->ipend) {
            me->from = me->ipend;
            me->ipend = 0;
        } else {
            me->from = -4;
            me->state = 2;
            me->msg = msg;
            mts_ready &= ~(1 << mts_cur);
        }
    } else if (src == -2 && me->senders >= 0) {
        MTS_ASSERT(me->senders < 12U, 937, ("rcv caller %d", me->senders));
        t = &mts_tasks[me->senders];
        MTS_ASSERT(t->state == 1, 939, ("rcv sp %d state %d", me->senders, t->state));
        MTS_ASSERT(t->msg, 940, ("rcv sp message %X", t->msg));
        d = t->msg;
        msg->code = d->code;
        msg->task = d->task;
        msg->entry = d->entry;
        msg->stack = d->stack;
        me->from = me->senders;
        mts_ready |= 1 << me->senders;
        me->senders = t->next;
        t->state = 3;
        t->msg = 0;
    } else {
        s = me->senders;
        prev = -1;
        if (src >= 0) {
            while (s >= 0) {
                if (s == src) {
                    break;
                }
                MTS_ASSERT(s < 12U, 960, ("send t %d", s));
                prev = s;
                s = mts_tasks[s].next;
            }
        }
        if (s >= 0) {
            p = &mts_tasks[s];
            MTS_ASSERT(p->state == 1, 970, ("rcv sp %d state %d", s, p->state));
            MTS_ASSERT(p->msg, 971, ("rcv sp %d message %x", s, p->msg));
            d = p->msg;
            msg->code = d->code;
            msg->task = d->task;
            msg->entry = d->entry;
            msg->stack = d->stack;
            me->from = s;
            p->state = 3;
            mts_ready |= 1 << s;
            p->msg = 0;
            if (prev < 0) {
                me->senders = p->next;
            } else {
                mts_tasks[prev].next = p->next;
            }
        } else {
            me->state = 2;
            me->msg = msg;
            mts_ready &= ~(1 << mts_cur);
            me->from = src;
        }
    }
    if (mts_switch(-1)) {
        ChangeTh(mts_tasks[mts_cur].thread);
    }
    SwExitCriticalSection();
    MTS_ASSERT(me->from != -2, 1004, ("RECV ?? SRC %d", me->from));
    return mts_tasks[mts_cur].from;
}

// Sleeps, unless woken while ready since the last sleep.
void mts_slp_tsk(void)
{
    mts_task *me;

    SwEnterCriticalSection();
    me = &mts_tasks[mts_cur];
    if (me->wakeups > 0) {
        me->state = 3;
        mts_ready |= 1 << mts_cur;
    } else {
        me->state = 4;
        mts_ready &= ~(1 << mts_cur);
    }
    me->wakeups = 0;
    if (mts_switch(-1)) {
        ChangeTh(mts_tasks[mts_cur].thread);
    }
    SwExitCriticalSection();
}

// Wakes a sleeping task; a ready one keeps the wake for its next sleep.
void mts_wup_tsk(int task)
{
    mts_task *t;

    t = &mts_tasks[task];
    MTS_ASSERT(t->state, 1039, ("wup DEAD %d", task));
    if (t->state == 4) {
        SwEnterCriticalSection();
        t->state = 3;
        mts_ready |= 1 << task;
        if (task < mts_cur && mts_switch(-1)) {
            ChangeTh(mts_tasks[mts_cur].thread);
        }
        SwExitCriticalSection();
    } else if (t->state == 3) {
        t->wakeups++;
    }
}

// A waiting task runs the holder at once, whatever its number.
void mts_lock(int n)
{
    mts_task *p;
    signed char i;

    SwEnterCriticalSection();
    mts_tasks[mts_cur].lock_next = -1;
    if (mts_locks[n] >= 0) {
        p = &mts_tasks[mts_locks[n]];
        while (p->lock_next >= 0) {
            i = p->lock_next;
            p = &mts_tasks[i];
        }
        p->lock_next = mts_cur;
        mts_tasks[mts_cur].state = 6;
        mts_ready &= ~(1 << mts_cur);
        if (mts_switch(mts_locks[n])) {
            ChangeTh(mts_tasks[mts_cur].thread);
        }
    }
    mts_locks[n] = mts_cur;
    SwExitCriticalSection();
}

// The lock goes to the first waiting task, which runs at once.
void mts_unlock(int n)
{
    mts_task *me;

    SwEnterCriticalSection();
    me = &mts_tasks[mts_cur];
    if (me->lock_next >= 0) {
        mts_tasks[me->lock_next].state = 3;
        mts_ready |= 1 << me->lock_next;
        if (mts_switch(me->lock_next)) {
            ChangeTh(mts_tasks[mts_cur].thread);
        }
    } else {
        mts_locks[n] = -1;
    }
    SwExitCriticalSection();
}

// A receive ended with -3.
void mts_cancel_receive(int task)
{
    mts_task *t;

    t = &mts_tasks[task];
    SwEnterCriticalSection();
    if (t->state == 2) {
        t->from = -3;
        t->state = 3;
        mts_ready |= 1 << task;
        t->msg = 0;
    }
    if (mts_switch(-1)) {
        ChangeTh(mts_tasks[mts_cur].thread);
    }
    SwExitCriticalSection();
}

void mts_isend_clear(void)
{
    mts_tasks[mts_cur].ipend = 0;
}

int mts_event2 = 0;                     // closed by mts_shutdown, never opened
int mts_boot_stack_size = 0;            // mts_boot's

// main()'s: size is the first task's stack size.
void mts_boot(int task, void (*entry)(), void *stack, int size)
{
    mts_boot_stack_size = size;
    mts_init(task, entry, stack);
}

// 16 events, 12 threads and the stack at 0x801FFF00; a trap event that hangs (mts_trap); tasks 0 and 11, then the first
// task. Does not return. The date and time are the original's __DATE__ and __TIME__.
void mts_init(int task, void (*entry)(), void *stack)
{
    int i;
    int ev;

    SetConf(16, 12, 0x801FFF00);
    ResetCallback();
    printf("Multi Task Scheduler for PSX ver2.02 %s %s\n", "Jul 11 1998", "22:16:33");
    printf("PROGRAM BOTTOM %X\n", stage_load_address());
    EnterCriticalSection();
    ev = OpenEvent(0xF0000010, 0x1000, 0x1000, (long (*)())mts_trap);
    mts_event = ev;
    EnableEvent(ev);
    TestEvent(ev);
    ExitCriticalSection();
    for (i = 0; i < 12U; i++) {
        mts_tasks[i].state = 0;
        mts_tasks[i].stack = 0;
        mts_tasks[i].stack_size = 0;
    }
    for (i = 0; i < 32; i++) {
        mts_locks[i] = -1;
    }
    mts_ready = 0;
    mts_set_stack(0, mts_stack0 + sizeof(mts_stack0), sizeof(mts_stack0));
    task_create(0, mts_system_task, mts_stack0 + sizeof(mts_stack0));
    mts_set_stack(11, mts_stack11 + sizeof(mts_stack11), sizeof(mts_stack11));
    task_create(11, mts_console_task, mts_stack11 + sizeof(mts_stack11));
    MTS_ASSERT(task >= 1 && task <= 10, 1199, ("boot tasknr %d", task));
    if (mts_boot_stack_size > 0) {
        mts_set_stack(task, stack, mts_boot_stack_size);
    }
    task_create(task, entry, stack);
    for (i = 0; i < 8; i++) {
        mts_vbl_table[i].task = 0;
    }
    mts_cur = -1;
    SwEnterCriticalSection();
    if (mts_switch(0)) {
        ChangeTh(mts_tasks[mts_cur].thread);
    }
    SwExitCriticalSection();
}

// mts_event2 is never opened.
void mts_shutdown(void)
{
    EnterCriticalSection();
    if (mts_event) {
        CloseEvent(mts_event);
    }
    if (mts_event2) {
        CloseEvent(mts_event2);
    }
    ExitCriticalSection();
}

// Task 0: code 0 starts a task (the reply's code 0, or -1 when the task exists or the message is wrong); code 1 ends
// the sender, with no reply.
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
void mts_system_task(void)
{
    mts_msg msg;
    int client;
    int reply;
    int task;
    void (*entry)();
    void *stack;

    while (1) {
        client = mts_receive(-2, &msg);
        MTS_ASSERT(client >= 0 && client < 12U && client != 0 && client != 11, 1278, ("system client %d", client));
        reply = 1;
        switch (msg.code) {
        case 0:
            task = msg.task;
            entry = msg.entry;
            stack = msg.stack;
            printf("TASK %d START:", task);
            if (task >= 0 && task < 12U && !mts_tasks[task].state && entry && stack) {
                task_create(task, entry, stack);
                msg.code = 0;
            } else {
                MTS_ASSERT(0, 1293, ("TASK %d already exist\n", task));
                msg.code = -1;
            }
            break;
        case 1:
            MTS_ASSERT(mts_tasks[client].state, 1299, ("system exit DEAD %d", client));
            MTS_ASSERT(mts_tasks[client].senders < 0, 1300, ("system exit caller %d", mts_tasks[client].senders));
            printf("TASK EXIT");
            SwEnterCriticalSection();
            mts_tasks[client].state = 0;
            if (mts_tasks[client].vbl) {
                mts_tasks[client].vbl->task = 0;
            }
            mts_ready &= ~(1 << client);
            CloseTh(mts_tasks[client].thread);
            reply = 0;
            SwExitCriticalSection();
            break;
        default:
            MTS_ASSERT(0, 1320, ("system wrong code %d", msg.code));
            break;
        }
        if (reply) {
            mts_send(client, &msg);
        }
    }
}

// Through task 0; its reply's code.
int mts_sta_tsk(int task, void (*entry)(), void *stack)
{
    mts_msg msg;
    int src;

    msg.code = 0;
    msg.task = task;
    msg.entry = entry;
    msg.stack = stack;
    mts_send(0, &msg);
    src = mts_receive(0, &msg);
    MTS_ASSERT(src == 0, 1344, ("mts_sta_tsk server %d", src));
    return msg.code;
}

// The running task ends: task 0 closes its thread.
void mts_ext_tsk(void)
{
    mts_msg msg;

    msg.code = 1;
    mts_send(0, &msg);
    MTS_ASSERT(0, 1359, ("mts_ext_tsk"));
}

// A message of two words.
void mts_send2(int dst, int a, int b)
{
    mts_msg msg;

    msg.code = a;
    msg.task = b;
    mts_send(dst, &msg);
}

// A message of two words.
int mts_receive2(int src, int *a, int *b)
{
    mts_msg msg;
    int r;

    r = mts_receive(src, &msg);
    *a = msg.code;
    *b = msg.task;
    return r;
}

int mts_current(void)
{
    return mts_cur;
}

int mts_task_state(int task)
{
    return mts_tasks[task].state;
}

int mts_task_want(int task)
{
    return mts_tasks[task].want;
}

// The stack filled with 0x12435687 from its top down, to show later how much was used.
void mts_set_stack(int task, void *stack, int size)
{
    mts_tasks[task].stack = stack;
    mts_tasks[task].stack_size = size;
    while (size > 0) {
        stack = (int *)stack - 1;
        size -= 4;
        *(int *)stack = 0x12435687;
    }
}

// From the bottom, up to the first word no longer the fill.
static __inline__ int mts_stack_used(int task)
{
    int i;
    int n;
    int *p;

    n = mts_tasks[task].stack_size;
    if (!n) {
        return 0;
    }
    p = (int *)((char *)mts_tasks[task].stack - n);
    for (i = 0; i < n; i += 4, p++) {
        if (*p != 0x12435687) {
            return (char *)mts_tasks[task].stack - (char *)p;
        }
    }
    return n;
}

// The running task's stack: used, in use now (from its top), size.
void mts_stack_use(int *used, int *sp, int *size)
{
    unsigned long now;
    mts_task *t;

    now = GetSp();
    t = &mts_tasks[mts_cur];
    *used = mts_stack_used(mts_cur);
    *sp = (char *)t->stack - (char *)now;
    *size = t->stack_size;
}

// States 1 to 6.
char *mts_state_names[] = { "Sending", "Receiving", "Ready", "Sleeping", "WaitVBL", "Pending" };

// Through mts_printf, which prints nothing.
void mts_print_tasks(void)
{
    int i;
    mts_vbl *p;

    mts_printf("\nProcess list\n");
    for (i = 0; i < 12; i++) {
        if (!mts_tasks[i].state) {
            continue;
        }
        if (mts_tasks[i].stack) {
            mts_printf("%c", mts_tasks[i].vbl ? 'v' : ' ');
            mts_printf("Task %02d SP %04d USE %04d/%04d", i,
                       (int)mts_tasks[i].stack - mts_tasks[i].tcb->reg[29], mts_stack_used(i),
                       mts_tasks[i].stack_size);
        } else {
            mts_printf(" Task %02d SP ---- USE ----/----", i);
        }
        mts_printf(" %s", i == mts_cur ? "Running" : mts_state_names[mts_tasks[i].state - 1]);
        if (mts_tasks[i].state == 5) {
            mts_printf(" %d\n", mts_tasks[i].vbl->woke);
        } else if (mts_tasks[i].state == 3) {
            mts_printf("\n");
        } else if (mts_tasks[i].state == 1 || mts_tasks[i].state == 2) {
            mts_printf(" %d\n", mts_tasks[i].want);
        } else {
            mts_printf("\n");
        }
    }
    mts_printf("TASK STATE = %08X\n", mts_ready);
    p = mts_vbl_head.next;
    if (p) {
        mts_printf("VBL wait cue");
        do {
            mts_printf(" : %02d (%d)", p->task, p->until);
            p = p->next;
        } while (p);
        mts_printf("\n");
    }
    mts_printf("Tick count %d\n\n", mts_vbl_count);
}

int mts_console = 1;                    // the console task reads the console while set

void mts_console_off(void)
{
    mts_console = 0;
}

void mts_console_on(void)
{
    mts_console = 1;
}

// Task 11. mts_console is read once: when it is 0 the task spins for good. p prints the tasks, s calls func_8008F044, -
// and the digits set mts_console_number.
void mts_console_task(void)
{
    int c;

    while (1) {
        while (!mts_console) {
        }
        c = sysmisc_console_read();
        if (c < 0) {
            continue;
        }
        func_8008F03C();
        switch (c | 0x20) {
        case 'p':
            mts_print_tasks();
            break;
        case 's':
            func_8008F044();
            break;
        case '-':
            mts_console_digit(-1);
            break;
        default:
            if ((unsigned int)(c - '0') < 10) {
                mts_console_digit(c - '0');
            }
            break;
        }
    }
}

int D_800A64E4 = 0;                     // swapped by func_8008E5F4; not read here

int func_8008E5F4(int v)
{
    int old;

    old = D_800A64E4;
    D_800A64E4 = v;
    return old;
}

void func_8008E60C(void)
{
    D_800A64E4 = 0;
}

int mts_console_number = 0;                     // the console's - (-1) and digits; not read here

void mts_console_digit(int v)
{
    mts_console_number = v;
}

// Empty: the game prints nothing.
int fprintf()
{
}

// Empty: the game prints nothing.
int printf()
{
}

// Empty.
int mts_printf()
{
}

int mts_get_vbl_count(void)
{
    return mts_vbl_count;
}

// The trap event's handler: hangs.
void mts_trap(void)
{
    while (1) {
    }
}
