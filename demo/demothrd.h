// demothrd.c: the demo thread.
#ifndef DEMOTHRD_H
#define DEMOTHRD_H

// A demo from the CD stream (its data come as stream records of type 5); 0 if no actor.
int demothrd_new_stream(int flags, int unused);
// A demo from a file on the development PC; 0 if no actor or no file.
int demothrd_new_file(int flags, char *name);

#endif
