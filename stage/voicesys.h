// voicesys.c: the stage voice streams, which other files' code drives too.
#ifndef VOICESYS_H
#define VOICESYS_H

int *voicesys_reset(int n);
void voicesys_go(void);
void voicesys_stop_playing(void);
void voicesys_stop_now(void);
void voicesys_set_flags(int flags);
void voicesys_stream_frame(void);
void voicesys_start_at(int n);
void voicesys_play_run(int i, int n);
int voicesys_in_run(void);
void voicesys_end_run(int n);
void voicesys_close(void);

#endif
