// The subtitle actor (jimctrl.c).
#ifndef JIMCTRL_H
#define JIMCTRL_H

void *jimctrl_new(int mode);
int jimctrl_get(int name);
char *jimctrl_current_text(void);
int jimctrl_text_count(void);

#endif
