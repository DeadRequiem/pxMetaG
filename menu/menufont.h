// The menus' lettering (menufont.c).
#ifndef MENUFONT_H
#define MENUFONT_H

#include "menuman.h"

// A flat triangle's corners (each x and y in one word) and its colour word (with the POLY_F3 code).
typedef struct {
    long v[3];
    unsigned long color;
} menu_tri;

void menufont_init(menu_work *work);
void menufont_die(menu_work *work);
void menu_draw_number(menu_prims *prims, menu_text *t, int n);
int menu_text_align(SPRT *first, SPRT *end, int x, int w, int flags);
void menu_draw_text(menu_prims *prims, menu_text *t, char *s);
void menu_draw_rounds(menu_work *work, unsigned long *ot, int x, int y, int rounds, int size, int red);
int menu_number_at(menu_work *work, unsigned long *ot, int x, int y, int n, int flags);
int menu_number_of(menu_work *work, int x, int y, int n, int most);
int menu_print(menu_work *work, unsigned long *ot, int x, int y, char *s, int flags);
void menufont_load_large(void);
void menu_draw_large(menu_prims *prims, menu_text *t, char *s);
void menufont_marks_load(void);
void menufont_marks_get(void);
void menu_draw_mark(menu_prims *prims, int x, int y, menu_image *image);
void menu_draw_blocked(menu_prims *prims, int x, int y);
void menu_draw_frozen(menu_prims *prims, int x, int y);
void menu_draw_triangle(menu_prims *prims, menu_tri *tri);

#endif
