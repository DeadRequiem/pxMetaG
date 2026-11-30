// voxqueue.c: a queue of voices played one after another.
#ifndef VOXQUEUE_H
#define VOXQUEUE_H

void voxqueue_reset(void);
int voxqueue_add(int code);
void voxqueue_add_later(int code, int time);   // added after time frames
void voxqueue_act(void);                // each frame
int voxqueue_get_code(void);
int voxqueue_ended_now(void);
int voxqueue_started_now(void);
int voxqueue_playing(void);
int voxqueue_just_heard(int code);
int voxqueue_take_end(int code);
int voxqueue_get_status(void);

#endif
