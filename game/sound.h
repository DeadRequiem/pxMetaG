// Sound effects placed in the world (sound.c): a pan and volume from where they are heard, and the codes to the
// sound system.
#ifndef SOUND_H
#define SOUND_H

#include "sdk.h"

typedef struct {
    short pan;                          // 0 the centre; to 31 one way, from 254 down the other
    short vol;                          // 0 to 63
} sound_level;

int sound_measure_less(sound_level *out, SVECTOR *pos, int less);
int sound_measure(sound_level *out, SVECTOR *pos);
int sound_measure_wide(sound_level *out, SVECTOR *pos);
int sound_measure_eye_only(sound_level *out, SVECTOR *pos);
int sound_measure_eye(sound_level *out, SVECTOR *pos);
void sound_play_at(SVECTOR *pos, int se);
void sound_play_with(int pan, int vol, int se);
void sound_play_kind(SVECTOR *pos, int se, int kind);
void sound_play_with2(int pan, int vol, int se);
void sound_play_at_vol(SVECTOR *pos, int se, int vol);
void sound_play_less(SVECTOR *pos, int se, int less);
void sound_send(int code, int b);

#endif
