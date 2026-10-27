// The stage script's commands (gamescript.c, the executable's script.c).
// Its variables stay out of here: declared here first, gamescript.c would reach them by full address.
#ifndef GAMESCRIPT_H
#define GAMESCRIPT_H

int cmd_reset_traps(void);
void cmd_init(void);

#endif
