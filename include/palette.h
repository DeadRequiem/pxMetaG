#ifndef PALETTE_H
#define PALETTE_H

#include "sdk.h"

extern RECT palette_rect;
extern RECT palette_saved;

void DG_StorePalette(void);
void DG_ReloadPalette(void);

#endif
