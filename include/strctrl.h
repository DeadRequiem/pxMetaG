// The stream player (strctrl.c).
#ifndef STRCTRL_H
#define STRCTRL_H

void *NewStream(int code, int flags, int mode);
int strctrl_status(void);
void strctrl_start(void);
void GM_StreamPlayStop(void);
void strctrl_cancel(void);
int strctrl_last_code(void);
void *strctrl_demo(int code, int flags);
void *VoxStream(int code, int flags);
void *strctrl_play(int code, int flags);

#endif
