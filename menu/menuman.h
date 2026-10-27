// The menu manager (menuman.c): the menu actor, and the primitives and text the menus draw with.
#ifndef MENUMAN_H
#define MENUMAN_H

#include "sdk.h"
#include "actor.h"
#include "pad.h"

struct menu_work;
typedef void (*menu_routine)(struct menu_work *work, unsigned long *ot);

// An entry of a menu's list: an item or weapon and its count.
typedef struct {
    short id;                           // -1 none
    short count;
    short pos;                          // its place in the turning list, 256 a step; 0 the one in front
    short cell;                         // 1 for the menu's own cell, 0 for an entry of the list
} menu_entry;

// A menu's list while it is open (menupanel.c): its entries, the one under the cursor, and its turning.
typedef struct menu_list {
    int count;
    int cur;
    int max, min;                       // the places past which an entry wraps round
    int turn_frames;                    // frames of turning left
    int turn_step;                      // added to each place each frame
    int repeat;                         // frames before a held direction turns again
    void (*turn)(struct menu_list *list, int step);
    menu_entry entries[0];
} menu_list;

// An item's or weapon's picture (menupanel.c), and its place in VRAM once loaded.
typedef struct {
    unsigned char *pixels;
    unsigned char *palette;
    signed char slot;                   // its VRAM slot: 0 to 8, 31 - n for fixed slot n, -1 none
    unsigned char dx, dy;               // drawn this far from the cell's corner (signed)
    unsigned char f11;
    unsigned long uv_clut;              // a SPRT's u0, v0 and clut; 0 until loaded
    short w, h;                         // in pixels
} menu_image;

// A menu's look (menupanel.c): where its cell is, the buttons, where the list's entries go, how a cell is drawn.
typedef struct menu_style {
    short x, y;                         // the cell's place
    int open;                           // the pad bit held to open the menu
    int next, prev;                     // the pad bits that turn the list
    void (*place_next)(struct menu_style *style, int pos, int *x, int *y);
    void (*place_prev)(struct menu_style *style, int pos, int *x, int *y);
    void (*draw)(struct menu_work *work, unsigned long *ot, int x, int y, menu_entry *e);
} menu_style;

// A menu's state in the menu actor.
typedef struct {
    menu_entry cur;                     // the one shown: equipped, or under the cursor while open
    menu_style *style;                  // its place, buttons and draw routine
    menu_list *list;                    // while open
    unsigned char state;                // 0 shut, 1 open, 2 opening, 3 closing
    signed char last;                   // the last one equipped
    short timer;                        // frames the cell blinks after the menu shuts
} menu_panel;

// A bar's label and colours (menulife.c): the colour at its left end and the colour 128 pixels on.
typedef struct {
    char *name;
    unsigned char left[3];
    unsigned char right[3];
    short thin;                         // pixels less than 5 high
} menu_bar;

// The life bar's state (menulife.c).
typedef struct {
    unsigned char state;                // 0 hidden, 1 sliding in, 2 shown, 3 sliding out, 4 hidden at once
    unsigned char o2;                   // frames the O2 bar still shows; 150 while the breath is short
    short x, y;                         // y -48 is off the screen
    short shown;                        // the life drawn, following var_link[11]; above it, the part lost is red
    short timer;                        // frames left before it slides out
    short delay;                        // frames the part lost stays before it shrinks
} menu_life;

// The menu actor; the fields past 0xCC belong to the menus.
typedef struct menu_work {
    actor head;
    struct menu_prims *prims;
    pad_state *pad;                     // GM_CurrentPadData[2]
    unsigned char active;               // bit n: routines[n] runs
    unsigned char f29;
    unsigned char open;                 // the menu open: 0 none, 1 the weapons, 2 the items (4 not read yet)
    unsigned char f2B;                  // bit 2: the description panel is shown
    menu_routine routines[8];
    DR_ENV env[2];                      // per buffer
    DR_ENV radar_env[2];                // the radar's, per buffer (radar.c)
    RECT radar_clip;
    DR_ENV env_copy[2];                 // env, copied: put back after the radar's
    short radar_x, radar_y;             // the radar's offset from its place; y -64 hides it
    unsigned char radar_on;
    unsigned char radar_phase;          // gamed_alert_phase when last drawn
    short radar_timer;                  // the radar's opening, counted down by 2
    menu_panel items;                   // the item menu's (menuitem.c)
    menu_panel weapons;                 // the weapon menu's (menuweapon.c)
    menu_life life;
    short radio_state;                  // the codec's state (radio.c)
    short radio_timer;
    unsigned char *radio_text;          // the codec's text window: its text state, then its buffer
    struct radio_cmd *radio_cmd;        // the codec command being run
    char f21C[0x220 - 0x21C];
} menu_work;

// The menus' primitives, from one of two 8 KB buffers per frame, added to channel 2's ordering table.
typedef struct menu_prims {
    unsigned char *next;
    unsigned long *ot;
    unsigned char *end;
    unsigned char *buf[2];
} menu_prims;

// Where the next text goes; its flags (0x10: drawn by menu_draw_large, not menu_draw_text; 0x20 half-transparent;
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
void menu_reset_weapon_images(void);
void menuman_add(void);
void menu_radar_on(void);
void menu_radar_off(void);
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
void menu_bar_below_at(int x, int dy, int value, int life, menu_bar *look);
void menu_bar_below(int dy, int value, int life, int max, menu_bar *look);

#endif
