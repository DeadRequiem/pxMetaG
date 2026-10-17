// mts_new.c: the executable's task scheduler and frame wait (its name from the file's assertions).
// Still assembly; the functions the game's C calls, unnamed until the file is decompiled.
#ifndef MTS_NEW_H
#define MTS_NEW_H

void func_8008BD4C(void);
void func_8008BE48(int (*draw_done)(void));
void func_8008C040(void);               // starts the vertical-blank count (VSyncCallback)
void func_8008C088(int frames);         // waits that many vertical blanks
void func_8008D160(int n);
void func_8008D2F0(int n);
void func_8008D558(int task, void (*entry)(), void *stack, int size); // starts the task system with this task first
void func_8008DAD8(void);
void func_8008E0DC(int task, void *stack, int size); // records a task's stack (top, size) and fills it with 0x12435687
int func_8008E63C(const char *format, ...); // empty, like printf
int func_8008E644(void);                // the vertical-blank count
void mts_sta_tsk(int task, void (*entry)(), void *stack);

#endif
