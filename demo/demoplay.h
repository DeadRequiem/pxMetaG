// demoplay.c: the demos' playback (set-up, frames, end), which the demo thread (demothrd.c) runs.
#ifndef DEMOPLAY_H
#define DEMOPLAY_H

#include "sdk.h"
#include "actor.h"
#include "control.h"
#include "object.h"
#include "chanl.h"

// A line: a point and a direction (line_through); a plane: its normal and offset (plane_through).
typedef struct {
    int px, py, pz;
    int dx, dy, dz;
} demo_line;

typedef struct {
    int nx, ny, nz;
    int d;
} demo_plane;

void line_through(demo_line *line, VECTOR *a, VECTOR *b);
void plane_through(demo_plane *plane, VECTOR *p0, VECTOR *p1, VECTOR *p2);
VECTOR line_cross_plane(demo_line *line, demo_plane *plane);

typedef struct demo_node {
    struct demo_node *prev;
    struct demo_node *next;
} demo_node;

typedef struct {
    int id;                             // a cache id that must be loaded
    int f4;
} demo_resource;

typedef struct {
    int f0;                             // the id the frames' model states and the events use
    int flags;                          // 1: no joints, placed by its control only
    int cache_id;
    int name;
    int ctrl_name;
} demo_model;

// The demo's header (its data's first words; offsets made addresses by the set-up).
typedef struct {
    int f0;
    int f4;
    int last;                           // the demo's last frame
    int n_resources;
    int n_models;
    demo_resource *resources;
    demo_model *models;
} demo_header;

typedef struct {
    int id;                             // the same event in following frames keeps its item
    int kind;                           // 1-74: demo_event_start's switch
    short a[3];                         // turn
    short b[3];                         // position
    union {
        int i[8];
        short s[16];
        unsigned char c[32];
    } arg;
} demo_event;

// A frame's record (offsets made addresses by demo_frame_play).
typedef struct {
    int size;
    int frame;
    short eye[3];
    short target[3];
    short roll;
    short dist;                         // the channel's screen distance
    short n_events;
    short f1A;
    demo_event *events;
    short n_models;
    short f22;
    void *models;                       // demo_mstate
} demo_frame;

// One per model.
typedef struct {
    control ctrl;
    gm_object_full obj;
    MATRIX light[2];
    void *extra;                        // the tank's parts and tracks, or the hind's rotors
} demo_object;

// The part of camera_cam kept over the demo.
typedef struct {
    int w[31];
} demo_camera;

typedef struct demothrd_work {
    actor head;
    int flags;                          // demodebug's: 4 one frame a call; 2 GM_GameStatus 0x1000000 at the end
    int start;                          // the time at the first frame, less 2
    int maps;
    int frame;                          // -1 before the set-up
    demo_header *header;
    demo_object *objects;
    demo_node list;                     // the events' items
    char path[128];                     // the file's (MakeFullPath)
    int *data;                          // the file demo's records: size, frame, ...
    control null_ctrl;                  // the camera's ("null.kmd")
    gm_object_full null_obj;
    MATRIX null_light[2];
    int f264;
    int f268;
    int f26C;
    dg_renderer old_renderer;           // channel 0's, put back at the end
    int old_status;                     // GM_GameStatus, put back at the end
    demo_camera camera;
    int item;                           // the current item and weapon, put back at the end
    int weapon;
} demothrd_work;

// The demos' cache at 0x80700000: entries (id, data, size), their data from 0x80700C00.
void demo_cache_init(int read, int write);
int demo_setup(demothrd_work *work, demo_header *data);  // 0 when it fails
int demo_end(demothrd_work *work);
int demo_frame_play(demothrd_work *work, demo_frame *f); // 0 when it fails

#endif
