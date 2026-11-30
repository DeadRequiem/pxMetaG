// The camera (camera.c): the stage's eight cameras the script sets, the view it follows and the one it shows.
#ifndef CAMERA_H
#define CAMERA_H

#include "sdk.h"

// A view: where the eye is, what it looks at, and the turn and distance between them (one makes the other:
// camera_view_from_points and the two ways back).
typedef struct {
    SVECTOR eye;
    SVECTOR target;
    SVECTOR rot;
    int len;
} camera_view;

// A stage camera, as the script's camera command sets it (20 bytes).
typedef struct {
    SVECTOR pos;                        // the eye, or the target (mode 2); its pad shifted into the stage view's bits
    SVECTOR rot;                        // the turn (vx, vy) and distance (vz); its pad bit 0 sets GM_GameStatus 0x40,
                                        // bit 1 holds it in the alert
    signed char type;                   // -1 not set; 0 the eye and target given, 1 and 2
    unsigned char speed;                // how the view moves to it (camera_speeds)
    unsigned char mode;                 // 0 eye and target, 1 eye and turn, 2 target and turn
    unsigned char flags;                // into the stage view's bits
} camera_entry;

extern camera_entry camera_entries[8];

// The view followed.
typedef struct {
    SVECTOR eye;
    SVECTOR target;
    SVECTOR rot;
    unsigned int flags;
    int len;
    short screen_dist;                  // the screen's distance (channel 1's, display_look_at)
    short mode;
    short alert_from;                   // in the alert, the cameras below this one are not chosen
    short frames;
    short interp;
    short shake;
    SVECTOR shift;                      // its pad 1 while it is to be added
    SVECTOR max[2];
    SVECTOR min[2];
    SVECTOR max2[2];
    SVECTOR min2[2];
    void (*funcs[2])(void);
    int f7C;
} camera_work;

extern camera_work camera_cam;

// The subject's view.
typedef struct {
    camera_view v;
    SVECTOR f1C;
    int frames;
    SVECTOR rot2;                       // rot2.vx the first-person view's pitch (snakeutil.c)
} camera_subject_work;

extern camera_subject_work camera_subject;

// The view shown.
typedef struct {
    camera_view v;
    int screen_dist;
    int held;
    int f24;
} camera_final_work;

extern camera_final_work camera_final;

void camera_set_entry_flags(int i, int flags);
void camera_set_bounds(SVECTOR *min, SVECTOR *max, int i);
void camera_set_bounds2(SVECTOR *min, SVECTOR *max, int i);
void camera_set_default_rot(SVECTOR *rot);
void camera_set_default_len(int len);
void *camera_start(void);
void camera_reset(void);
void camera_set_callback(int i, void (*func)(void));

#endif
