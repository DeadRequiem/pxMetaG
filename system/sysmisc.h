// sysmisc.c: odds and ends before Sony's libraries.
#ifndef SYSMISC_H
#define SYSMISC_H

void sysmisc_graph_reset(void);
void sysmisc_breakpoint(void);
void *stage_load_address(void);         // returns 0x800C5970, where the stages are linked
void func_8008F03C(void);
void func_8008F044(void);
void func_8008F04C(void);
void func_8008F054(void);
void func_8008F05C(void);
int sysmisc_console_read(void);                // -1 (a character from the debug console, none here)
int func_8008F06C(void);
void func_8008F074(void);
void func_8008F07C(void);
void func_8008F084(void);
void func_8008F08C(void);
void func_8008F094(void);

#endif
