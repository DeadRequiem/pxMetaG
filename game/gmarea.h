// The stage area in use and the eight most recent (gmarea.c). Areas go by their names' name codes.
#ifndef GMAREA_H
#define GMAREA_H

void GM_InitArea(void);
void GM_GetAreaHistory(short *buf);
void GM_SetAreaHistory(short *buf);
int GM_SetArea(int id, char *name);
int GM_AreaHistory(int id);
char *GM_GetArea(int unused);

#endif
