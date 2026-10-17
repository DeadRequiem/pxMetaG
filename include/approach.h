// Moving values towards targets, alone or as halfword arrays (_v); angles are 0-4095 a turn, the short way round.
#ifndef APPROACH_H
#define APPROACH_H

extern short approach_rates[16];

int approach_half(int a, int b);
int approach_quarter(int a, int b);
int approach_eighth(int a, int b);
int angle_near_to(int a, int b);
int clamp_around(int x, int c, int r);
int approach_step(int a, int b, int s);
int approach_frames(int a, int b, int n);
int approach_angle_half(int a, int b);
int approach_angle_quarter(int a, int b);
int approach_angle_eighth(int a, int b);
int approach_angle_frames(int a, int b, int n);
void approach_half_v(short *a, short *b, int n);
void approach_quarter_v(short *a, short *b, int n);
void approach_eighth_v(short *a, short *b, int n);
void angle_near_to_v(short *a, short *b, int n);
void clamp_around_v(short *a, short *b, int r, int n);
void approach_step_v(short *a, short *b, int s, int n);
void approach_frames_v(short *a, short *b, int frames, int n);
void approach_angle_half_v(short *a, short *b, int n);
void approach_angle_quarter_v(short *a, short *b, int n);
void approach_angle_eighth_v(short *a, short *b, int n);
void approach_half_snap_v(short *a, short *b, int limit, int n);
void approach_quarter_snap_v(short *a, short *b, int limit, int n);
void approach_eighth_snap_v(short *a, short *b, int limit, int n);
void approach_angle_frames_v(short *a, short *b, int frames, int n);

#endif
