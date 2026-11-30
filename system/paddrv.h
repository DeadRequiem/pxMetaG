// paddrv.c: the controllers' driver.
#ifndef PADDRV_H
#define PADDRV_H

// A port's pad as read at the last vertical blank.
typedef struct {
    short kind;                         // 0 none, 1 digital, 2 analog stick, 3 analog controller
    unsigned short buttons;             // 0 a button held
    int analog;                         // the sticks' four bytes
} paddrv_pad;

// paddrv_info_get's answer.
typedef struct {
    signed char port;                   // 1 or 2; -1 none
    unsigned char kind;
    unsigned short buttons;             // 1 a button held
    int analog;                         // kinds 2 and 3
} paddrv_info;

extern paddrv_pad paddrv_pads[2];

void paddrv_set_align(int port);
void paddrv_vsync(void);
void paddrv_init(void);
void paddrv_stop(void);
int paddrv_info_get(int n, paddrv_info *info);
int paddrv_buttons(int n);              // the buttons held on port n (0 the first in use)
int paddrv_buttons_both(int n);
unsigned char *paddrv_buffer(int n);
int paddrv_vib_enable(int on);
void paddrv_vibrate(int n, int time);
void paddrv_vib_level(int n, int level);
int paddrv_vib_kind(int n);

#endif
