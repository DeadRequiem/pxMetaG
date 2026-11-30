// The fog's depth range (depths / 256) and its cue table: 0 before the start, rising to 4096 over its length, 4096
// after. A file of ours (no name found), always just before bound2.c.
#include "fogset.h"

extern int fog_start;
extern int fog_length_set;              // as given; the length is cut to end by 255
extern int fog_end;
extern int fog_length;
extern short fog_table[768];            // 256 zeros, the cues, 256 of 4096
extern short *fog_before;
extern short *fog_cues;
extern short *fog_after;
extern short *fog_by_depth;             // fog_cues less the start: the cue at a depth

// The fog from depth start over length, and the cues worked out for it.
void fog_set(int start, int length)
{
    short *p;
    int z;

    fog_before = fog_table;
    fog_cues = fog_table + 256;
    fog_after = fog_table + 512;
    fog_length = length;
    fog_length_set = length;
    fog_end = start + length;
    fog_start = start;
    p = fog_cues;
    for (z = start; z < fog_end; z++) {
        *p++ = ((z - fog_start) << 12) / fog_length;
    }
    for (z = 255 - fog_length; z > 0; z--) {
        *p++ = 4096;
    }
    p = fog_before;
    for (z = 256; z > 0; z--) {
        *p++ = 0;
    }
    p = fog_after;
    for (z = 256; z > 0; z--) {
        *p++ = 4096;
    }
    fog_by_depth = fog_cues - start;
}

// The fog moved to start (255 at most), its length cut to end by 255; the cues as they were.
void fog_move(int start)
{
    if (start >= 256) {
        start = 255;
    }
    fog_start = start;
    if (start + fog_length_set > 255) {
        fog_length = 255 - start;
    } else {
        fog_length = fog_length_set;
    }
    fog_end = start + fog_length;
    fog_by_depth = fog_cues - start;
}
