#ifndef RESIDENT_H
#define RESIDENT_H

extern char *resident_top;

void resident_reset(void);
void resident_keep(void);
char *resident_alloc(int size);

#endif
