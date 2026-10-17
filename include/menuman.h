// The menu manager (menuman.c): the menu actor, and the primitives and text the menus draw with.
#ifndef MENUMAN_H
#define MENUMAN_H

#include "sdk.h"
#include "actor.h"
#include "pad.h"

struct menu_work;
typedef void (*menu_routine)(struct menu_work *work, unsigned long *ot);

// The menu actor; the fields past 0xCC belong to the menus.
typedef struct menu_work {
    actor head;
    struct menu_prims *prims;
    pad_state *pad;                     // GM_CurrentPadData[2]
    unsigned char active;               // bit n: routines[n] runs
    unsigned char f29;
    unsigned char f2A;
    unsigned char f2B;
    menu_routine routines[8];
    DR_ENV env[2];                      // per buffer
    char f0CC[0x1D8 - 0xCC];
    unsigned char f1D8;
    unsigned char f1D9;
    short f1DA;
    char f1DC[0x1EE - 0x1DC];
    short f1EE;
    char f1F0[0x202 - 0x1F0];
    short f202;
    char f204[0x220 - 0x204];
} menu_work;

// The menus' primitives, from one of two 8 KB buffers per frame, added to channel 2's ordering table.
typedef struct menu_prims {
    unsigned char *next;
    unsigned long *ot;
    unsigned char *end;
    unsigned char *buf[2];
} menu_prims;

// Where the next text goes; its flags (0x10: drawn by func_800457E8, not func_800451A0; 0x20 half-transparent;
// bits 8-9 the mode primitive's blend); and its colour with the sprite's code (0x64, 0x66 half-transparent).
typedef struct {
    int x;
    int y;
    int flags;
    unsigned long color;
} menu_text;

extern menu_work menu_actor;

void menuman_start(void);
void menuman_reset(void);
void func_8003ACE0(void);
void menuman_add(void);
void menu_flag_set(void);
void menu_flag_clear(void);
void menu_prims_swap(void);
void menu_text_at(int x, int y, int flags);
void menu_text_color(int r, int g, int b);
void menu_text_reset(void);
// Callers' declaration: menuman.c defines it with the format and four values, passed on to sprintf.
#ifndef MENUMAN_C
int menu_printf(char *format, ...);
#endif
int menu_number(int n);
menu_prims *menu_get_prims(void);
void func_8003B0A4(int a, int b, int c, int d, int e);
void func_8003B110(int a, int b, int c, int d, int e);

#endif
