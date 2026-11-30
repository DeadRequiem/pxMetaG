// vr.c: a VR mission's rules; its stage variables vrclear.c reads too.
#ifndef VR_H
#define VR_H

// In each stage's data:
extern unsigned int vr_bits;            // 8 'r' given, 0x10 's', 0x20 't'; bits 1-2 the rank; from bit 8 's''s value
extern int vr_times[4];                 // the best three ('r'), then the last

#endif
