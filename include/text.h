// text_get is declared in dg.h, with dg_texture.
#ifndef TEXT_H
#define TEXT_H

#include "sdk.h"

void text_clear(void);
void text_set(int code, int mode, int abr, RECT *img, RECT *clut, int extra);
void text_clear_resident(void);
void text_save_resident(void);
void text_restore_resident(void);

#endif
