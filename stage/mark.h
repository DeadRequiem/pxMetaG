// mark.c: a mark over a character's head ("!", "?" or a heart).
#ifndef MARK_H
#define MARK_H

#include "sdk.h"

// kind: 0 "!", 1 "?", 2 and 3 the same in a second look, 4 and 5 in a third, 6 the heart.
void *mark_show(MATRIX *follow, int kind);      // 800 above the matrix
void mark_show_mid(MATRIX *follow, int kind);   // 600 above
void mark_show_low(MATRIX *follow, int kind);   // 120 above

#endif
