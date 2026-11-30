// The rest before Sony's libraries: a graphics reset, a breakpoint, the stages' address and empty routines (the
// console task reads its characters through sysmisc_console_read, which has none to give).
#include "sdk.h"
#include "sysmisc.h"

extern char stage_area[];                      // the stage binaries' place, after the executable

int sysmisc_graph_ready = 0;

// ResetGraph(0), its debugging off and the GTE set up the first time; ResetGraph(1) after.
void sysmisc_graph_reset(void)
{
    if (!sysmisc_graph_ready) {
        ResetGraph(0);
        SetGraphDebug(0);
        InitGeom();
        sysmisc_graph_ready = 1;
    } else {
        ResetGraph(1);
    }
}

// A breakpoint (code 0x406).
void sysmisc_breakpoint(void)
{
    __asm__ volatile("break 0x406");
}

// Where the stage binaries are linked (their first words are a chara table).
void *stage_load_address(void)
{
    return stage_area;
}

void func_8008F03C(void)
{
}

void func_8008F044(void)
{
}

void func_8008F04C(void)
{
}

void func_8008F054(void)
{
}

void func_8008F05C(void)
{
}

int sysmisc_console_read(void)
{
    return -1;
}

int func_8008F06C(void)
{
    return 0;
}

void func_8008F074(void)
{
}

void func_8008F07C(void)
{
}

void func_8008F084(void)
{
}

void func_8008F08C(void)
{
}

void func_8008F094(void)
{
}
