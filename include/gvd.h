#ifndef GVD_H
#define GVD_H

extern int gv_frame_count;
extern int gv_buffer;                   // draw buffer 0/1

void gv_split_memory(void);
void gv_join_memory(void);
void gv_init_memory(void);
void gv_init_message_pad(void);
void gv_reset_memory(void);
void gv_start(void);

#endif
