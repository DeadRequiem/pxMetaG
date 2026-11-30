// stageutil.c: helpers most stage binaries link.
#ifndef STAGEUTIL_H
#define STAGEUTIL_H

#include "sdk.h"
#include "hzd.h"

int option_int(char c, int value);      // option c's number, or value
int option_int0(char c);                // option c's number, or 0
unsigned short option_short(char c, unsigned short value);     // option c's first word's number, or value
unsigned short option_short0(char c);   // the same, or 0
void option_vector(char c, short x, short y, short z, SVECTOR *v);     // option c's vector, or x, y, z
void option_vector0(char c, SVECTOR *v);                                // option c's vector, or zeros

int message_which(unsigned short name, int n, unsigned short *codes);  // which of the codes came last, or -1
int message_found_arg(void);            // data[1] of the message message_which matched last
void message_send_one(unsigned short address, unsigned short code);

void hzd_wall_between(hzd_rec *wall, MATRIX *m, SVECTOR *a, SVECTOR *b);  // a to b, through m if given
void hzd_floor_box(hzd_floor *floor, SVECTOR *pos, SVECTOR *size);    // a level floor on top of the box pos +- size
int hzd_wall_listed(hzd_rec *rec, int n, hzd_rec *walls);
int hzd_floor_listed(int on, int n, hzd_floor *floors);    // on: the floor's address, top bit cleared
void hzd_clear_placed(int n_walls, hzd_rec *walls, int n_floors, hzd_floor *floors);  // ends the C4s and mines on them
void hzd_wall_round(hzd_rec *wall);     // its first end's x and z to the nearest 125 (the second end is left)

// The four corners' colours of n quads in both buffers, each lit at its place with the normal.
void light_quads(POLY_GT4 *p0, POLY_GT4 *p1, MATRIX *m, SVECTOR *verts, SVECTOR *normal, int n);

#endif
