// vibrate.c: actors that drive pad 1's motors from (level, time) pairs. motor: 1 the small one, 2 the big one.
#ifndef VIBRATE_H
#define VIBRATE_H

void *vibrate_new(int name, int map, unsigned char *args, int x);
void *vibrate_new_pattern(unsigned char *pattern, int motor);

#endif
