#ifndef DGD_H
#define DGD_H

extern int dgd_vblanks;                 // vblanks per frame: 2 = 30 fps
extern int dgd_skip;                    // this frame is dropped: not drawn, buffers not flipped
extern int dgd_skipped;                 // the last frame was
extern int dgd_due;

void dgd_reset(void);
void dgd_reset_textures(void);
void dgd_init(void);

#endif
