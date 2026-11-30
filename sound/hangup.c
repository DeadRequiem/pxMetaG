// The routine given for reports (gv_start gives hangup_report), kept at 0x800A6498 after the table of the CPU's
// exception names (0x800A6458); nothing in the executable reads it.

#include "hangup.h"

extern void (*hangup_func)();

void hangup_set(void (*report)())
{
    hangup_func = report;
}
