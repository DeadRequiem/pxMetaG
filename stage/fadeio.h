// fadeio.c: a screen fade, a tile over the whole screen subtracted from it or added to it.
#ifndef FADEIO_H
#define FADEIO_H

void *fadeio_new(int flags, int frames);    // flags 1: fade in (else out); 2: to white (else black)

#endif
