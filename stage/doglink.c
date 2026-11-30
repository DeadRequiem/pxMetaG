// dog_point and dog_flags (dog.c's names) cleared: Meryl's place each frame, and her call to the dogs and their answer.
// meryl72.c's init calls both in s07c and s09a; in s12b and s12c nothing refers to either (relocations searched).
#include "sdk.h"
#include "doglink.h"

extern SVECTOR zero_vector;
extern SVECTOR dog_point;
extern int dog_flags;                   // bit 0 asked, bit 1 answered

void doglink_clear(void)
{
    dog_point = zero_vector;
    dog_flags = 0;
}

void doglink_none(void)
{
}
