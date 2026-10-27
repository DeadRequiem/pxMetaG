#ifndef CHANL_H
#define CHANL_H

#include "sdk.h"
#include "dg.h"

typedef struct dg_chanl {
    unsigned long *ot[2];               // per buffer
    short bits;                         // 1 << bits entries
    short link;                         // slot in channel 0's table this one is linked into, -1 none
    short shift;                        // buffer 1's area moved right by chanl_buffer_shift
    short refresh;                      // clears left that copy dr_src into dr
    MATRIX view;                        // world -> screen
    MATRIX eye;                         // camera; translation = eye position (display_look_at)
    short screen_dist;                  // GTE projection distance (H)
    short size;                         // queue length
    short prims;                        // primitives fill the queue down from size to here
    short objs;                         // objects fill it up from 0
    void **queue;
    RECT area;
    RECT clip;
    DR_ENV dr[2];                       // drawn first, per buffer
    DR_ENV dr_end[2];                   // drawn last
    DR_ENV dr_src[2];                   // what dr is refreshed from
} dg_chanl;

typedef void (*dg_renderer)(dg_chanl *chanl, int buffer);

extern short chanl_time_count;
extern short chanl_draw_end_time;
extern char chanl_render_ot[1024];
extern dg_chanl chanl_channels[3];
extern short chanl_times[10];

void chanl_draw_done(void);
void chanl_init(dg_chanl *chanl, unsigned long *ot, int bits, void **queue, short size, int link, int shift);
void chanl_set_env(dg_chanl *chanl, DRAWENV *env, int ends);
void chanl_apply_env(dg_chanl *chanl, int buffer);
void chanl_init_all(int shift);
void chanl_draw(int buffer);
void chanl_clear(int buffer);
void chanl_render(int buffer);
void chanl_change_env(int n, DRAWENV *env);
int chanl_queue_obj(dg_obj *obj);
void chanl_dequeue_obj(dg_obj *obj);
int chanl_queue_prim(dg_prim *prim);
void chanl_dequeue_prim(dg_prim *prim);
void chanl_default_env(DRAWENV *env, int x, int y, int w, int h);
void chanl_stop_render(void);
void chanl_resume_render(void);
void chanl_show_bg(int r, int g, int b);
void chanl_set_bg(int r, int g, int b);
void chanl_black_bg(void);
void chanl_restore_bg(void);
dg_renderer chanl_set_renderer(int n, dg_renderer r);

#endif
