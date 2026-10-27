// The codec (radio.c).
#ifndef RADIO_H
#define RADIO_H

#include "menuman.h"

// A digit's look: each segment's place and size (x, y, w, h), and the colours of lit and unlit segments (an unlit
// segment of colour 0 is not drawn).
typedef struct {
    unsigned char seg[7][4];
    unsigned long on;
    unsigned long off;
} radio_digits;

// A tile of the screen's frame: its colour word holds the TILE code.
typedef struct {
    unsigned char x, y, w, h;
    unsigned long color;
} radio_tile;

typedef struct {
    unsigned char steps[4];
    radio_tile frame[19];
} radio_layout;

typedef struct {
    POLY_F3 tri;
    LINE_F4 line;
} radio_arrow_prim;

typedef struct {
    DR_TPAGE tpage;
    SPRT sprt;
} radio_glow_prim;

// FACE.DAT's entries: a face's code and its still picture (kind 0: palette line, picture and six more pointers) or
// its animation (kind 1); data is an offset in the block until face_load_data makes it a pointer.
typedef struct {
    unsigned short kind;
    unsigned short code;
    int f4;
    unsigned char *data;
} face_entry;

// An animation's frame: a palette line and a picture, or neither and a command (0 a sound, 1 a loop).
typedef struct {
    unsigned char *clut;
    unsigned char *image;
    short cmd;
    short time;                         // frames shown; a command's sound or loop count
} face_frame;

typedef struct {
    int count;
    face_frame frame[1];
} face_anim;

// A still: its palette line, the face, and pictures put over it: the eyes as they shut and the mouth by its level.
typedef struct {
    unsigned char *clut;
    unsigned char *face;
    unsigned char *eyes[3];
    unsigned char *mouth[3];
} face_still;

// One of the codec's two faces.
typedef struct {
    short state;                        // 0 not shown, 1 a still, 2 an animation, 3 noise (face code 0), 4 off
    unsigned short name;                // the speaker's name code (jimctrl_get)
    short open;                         // 1 to 4 its bracket moves out, from 5 its picture grows (full at 10)
    short step;                         // added to open each frame: 1 with sound 84, 10 at once, -1 closing
    short frame;
    short time;                         // frames left of the fade from the picture kept
    short length;                       // the fade's length
    short count;                        // a still's blink (1 to 6); an animation's frames to hold its picture
    short loops;                        // an animation's loops left; a still's mouth (0 shut, 1 to 3)
    short f18;
    void *data;
} face_slot;

struct radio_cmd;

// A face change waiting.
typedef struct {
    short on;
    short wake;                         // the script task waits for the change: woken when it is made
    int name;
    int code;
    int time;
    struct radio_cmd *cmd;
} face_change;

// The codec command being run (radiomes.c's). Its kind: 0 its script running, 1 a text and its voice, 2 the script
// done (radio.c keeps the frequency and closes), 3 the save screen (ds_open_save), 4 a choice, 5 loading.
typedef struct radio_cmd {
    int kind;
    int f4;                             // radio_open_call's second argument
    unsigned char *call;                // the call in buf: a header, then its block and its kanji
    unsigned char *args;                // the text, or the script's strings for a choice
    char *shown;                        // the subtitle last shown
    int voice;                          // set while its voice plays
    unsigned short flags;               // 1: not to be skipped; 0x100 skipped
    short cur;                          // a choice's cursor
    unsigned char *buf;                 // the call's sectors of RADIO.DAT
    unsigned char *faces;               // its faces' block of FACE.DAT
    unsigned char *clut;                // the codec's 256-colour palette
    unsigned char *stack;               // the loading task's stack
    unsigned char *saved;               // the faces' VRAM while the codec is open
    int n_entries;                      // FACE.DAT's entries
    face_entry *entries;
    int faces_on;                       // the faces shown (radio_faces_open)
    face_slot face[2];
} radio_cmd;

// A call: its frequency (0 none; 1 the load screen, 2 the save screen, opened at once), the frames it rings
// (negative: the codec opens by itself), the radiomes.c message and whether it waits for the player.
typedef struct {
    short freq;
    short timer;
    int proc;
    int forced;
} radio_call_state;

typedef struct {
    short flags;
    short freq;
} radio_how;

void radio_draw_digit(menu_prims *prims, int x, int y, int n, radio_digits *look, int semi);
void radio_load_call(void);
void radio_draw_call(menu_prims *prims);
void radio_text_open(menu_work *work);
void radio_text_print(menu_work *work, char *s);
void radio_text_clear(menu_work *work);
void radio_text_close(menu_work *work);
void radio_draw_more(menu_work *work, unsigned long *ot);
void radio_init(menu_work *work);
void radio_die(menu_work *work);
void radio_set_call(int freq, int proc, int kind);
void radio_call_now(int script_proc, int proc, int freq);
void radio_call_reset(void);
void radio_set_proc(int proc);

#endif
