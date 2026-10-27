// The stage's sound (stagesnd.c). Its other variables stay out of here: declared here first, stagesnd.c would
// reach them by full address.
#ifndef STAGESND_H
#define STAGESND_H

// No size, as the original's: with one, the compiler would put it in the small data.
extern unsigned char stagesnd_alert_args[];

void stagesnd_play(int code);
void stagesnd_set_music(int code);
int stagesnd_surface_se(int code, int which);
void stagesnd_resume(void);
void stagesnd_command(void);
void stagesnd_init(void);
void stagesnd_update(void);
void stagesnd_alert(int phase);
void stagesnd_clear_request(void);
void stagesnd_alert_none(void);

#endif
