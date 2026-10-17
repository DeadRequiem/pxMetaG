// Characters by code: chara_table first, then the table that begins the stage's binary.
#include "sdk.h"
#include "error.h"
#include "gcl.h"
#include "gmchara.h"

chara_entry *stage_load_address(void);  // returns 0x800C5970, where the stages are linked

chara_entry *stage_base;

void GM_InitChara(void)
{
    stage_base = stage_load_address();
}

void GM_ResetChara(void)
{
    ((long *)stage_base)[1] = 0;
    ((long *)stage_base)[0] = 0;
}

chara_make GM_GetChara(unsigned char *p)
{
    return GM_GetCharaID(parse_int(p));
}

chara_make GM_GetCharaID(int id)
{
    chara_entry *t;
    int i;

    for (i = 0; i < 2; i++) {
        t = chara_table;
        if (i != 0) {
            t = stage_base;
        }
        for (; t->make; t++) {
            if (t->id == id) {
                return t->make;
            }
        }
    }
    print_error("unknown chara-class %d\n", id);
    return 0;
}
