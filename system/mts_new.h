// mts_new.c: the task system. Twelve tasks, the lowest number running first of those ready; 16-byte messages,
// vertical-blank waits, sleep and wake, locks. Task 0 starts and ends tasks (mts_sta_tsk, mts_ext_tsk).
#ifndef MTS_NEW_H
#define MTS_NEW_H

// A message: task 0's are these; others use the four words as they please.
typedef struct {
    int code;                           // 0 start a task, 1 end the sender
    int task;
    void (*entry)();
    void *stack;
} mts_msg;

void mts_vbl_open(void);                // the running task's vertical-blank wait, made if it has none
void mts_set_vbl_test(int (*test)(void)); // a test that wait must also pass
void mts_set_vsync_cb(void (*cb)());    // run first at each vertical blank
void mts_vsync(void);
void mts_vsync_start(void);             // starts the vertical-blank count (VSyncCallback)
int mts_wait_vbl(int frames);           // waits that many vertical blanks from the last wake
void mts_send(int dst, mts_msg *msg);
int mts_isend(int dst);                 // from interrupts: wakes a task waiting for it
int mts_receive(int src, mts_msg *msg); // src a task, -2 any, -1 or -4 a send from interrupts; returns the sender
void mts_slp_tsk(void);                 // puts the running task to sleep, unless a wake-up is waiting for it
void mts_wup_tsk(int task);             // wakes a sleeping task, or keeps a wake-up for it
void mts_lock(int n);
void mts_unlock(int n);
void mts_cancel_receive(int task);
void mts_isend_clear(void);
void mts_boot(int task, void (*entry)(), void *stack, int size); // starts the task system with this task first
void mts_init(int task, void (*entry)(), void *stack);
void mts_shutdown(void);
void mts_system_task(void);
int mts_sta_tsk(int task, void (*entry)(), void *stack);
void mts_ext_tsk(void);
void mts_send2(int dst, int a, int b);
int mts_receive2(int src, int *a, int *b);
int mts_current(void);                  // the running task
int mts_task_state(int task);           // a task's state: 0 none, 3 ready, 4 asleep
int mts_task_want(int task);
void mts_set_stack(int task, void *stack, int size); // records a task's stack (top, size) and fills it with 0x12435687
void mts_stack_use(int *used, int *sp, int *size);
void mts_print_tasks(void);
void mts_console_off(void);
void mts_console_on(void);
void mts_console_task(void);
int func_8008E5F4(int v);
void func_8008E60C(void);
void mts_console_digit(int v);
#ifdef MTS_NEW_C
int printf();
int fprintf();
int mts_printf();
#else
int mts_printf(const char *format, ...); // empty, like printf
#endif
int mts_get_vbl_count(void);            // the vertical-blank count
void mts_trap(void);

#endif
