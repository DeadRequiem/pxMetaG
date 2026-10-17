// Resident memory: a stack growing down from 0x80117000 (just below memory area 2) toward stage_base.
// Never freed piece by piece; resident_reset only goes back to the last resident_keep.

#include "sdk.h"
#include "gmchara.h"

char *resident_base = (char *)0x80117000;
char *resident_top;

void resident_reset(void)
{
    resident_top = resident_base;
}

void resident_keep(void)
{
    resident_base = resident_top;
}

// Fatal (store to address 1) if the top goes below stage_base.
char *resident_alloc(int size)
{
    size = (size + 3) & ~3;
    resident_top -= size;
    if (resident_top < (char *)stage_base) {
        printf("Resident Memory Over !!\n");
        *(int *)1 = 0;
    }
    return resident_top;
}
