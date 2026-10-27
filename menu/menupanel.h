// The menus' shared parts (menupanel.c): pictures in VRAM, the turning lists, the menus' styles, cell frames and
// the menus' resources.
#ifndef MENUPANEL_H
#define MENUPANEL_H

#include "sdk.h"
#include "pad.h"
#include "menuman.h"

typedef void (*menu_draw_fn)(menu_work *work, unsigned long *ot, int x, int y, menu_entry *e);

void menu_slots_init(menu_work *work);
void menu_images_reset(menu_image *images, int n);
void menu_slots_unmark(void);
void menu_slots_sweep(void);
void menu_image_load(menu_image *image);
void menu_image_load_fixed(menu_image *image, int n);
void menu_image_from_tim(menu_image *image, unsigned short *tim);
void menu_image_sprite(SPRT *s, menu_image *image, int x, int y);
menu_list *menu_list_new(int n);
void menu_list_free(menu_list *list);
void menu_entry_set(menu_entry *e, int id, int count);
void menu_entry_copy(menu_entry *to, menu_entry *from);
void menu_list_layout(menu_list *list);
int menu_list_start(menu_list *list, int id);
void menu_list_turn_up(menu_list *list, int step);
void menu_list_turn_down(menu_list *list, int step);
void menu_list_step(menu_list *list, int dir);
void menu_list_move(menu_list *list, int dir, int frames);
int menu_list_turning(menu_list *list);
void menu_unfold_reset(void);
int menu_unfold_get(void);
int menu_unfold_open(void);
int menu_unfold_close(void);
void menu_place_up(menu_style *style, int pos, int *x, int *y);
void menu_place_left(menu_style *style, int pos, int *x, int *y);
void menu_place_right(menu_style *style, int pos, int *x, int *y);
void menu_panel_style(menu_panel *panel, int n, menu_draw_fn draw);
void menu_panel_cursor(menu_panel *panel, pad_state *pad);
void menu_panel_draw_list(menu_work *work, unsigned long *ot, menu_panel *panel);
void menu_panel_draw(menu_work *work, unsigned long *ot, menu_panel *panel);
void menu_panel_draw_at(menu_work *work, unsigned long *ot, menu_panel *panel, int dx, int dy);
int menu_panel_held(menu_panel *panel, pad_state *pad);
int menu_panel_released(menu_panel *panel, pad_state *pad);
TILE *menu_tile(menu_prims *prims, int x, int y, int w, int h, unsigned long color);
void menu_cell_frame(menu_prims *prims, int x, int y, int lit);
unsigned char **menu_res_load(char *name);
unsigned char *menu_res_palette(int n);
unsigned char *menu_res_image(int n);
void menu_image_from_res(menu_image *image, int n, int palette);

#endif
