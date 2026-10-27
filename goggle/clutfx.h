// clutfx.c: the stage's colour tables changed and put back.
#ifndef CLUTFX_H
#define CLUTFX_H

void clutfx_reset(void);
void clutfx_flash_on(void);             // the white flash of explosions and stun grenades
void clutfx_flash_off(void);
void clutfx_start(void (*area)(void), unsigned short (*pixel)(unsigned short c)); // the goggles' colours
void clutfx_stop(void);

#endif
