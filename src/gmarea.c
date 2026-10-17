// The stage area in use, its name and name code, and the codes of the eight most recent, newest first.
#include "sdk.h"
#include "gmarea.h"

typedef struct {
    short ids[8];
} area_list;

area_list area_recent;
char area_name[8] = "";                 // the area in use
short area_current;                     // its name code

void GM_InitArea(void)
{
    memset(&area_recent, 0, sizeof(area_recent));
}

void GM_GetAreaHistory(short *buf)
{
    *(area_list *)buf = area_recent;
}

void GM_SetAreaHistory(short *buf)
{
    area_recent = *(area_list *)buf;
}

int GM_SetArea(int id, char *name)
{
    int i;

    area_current = id;
    strcpy(area_name, name);
    for (i = 7; i > 0; i--) {
        area_recent.ids[i] = area_recent.ids[i - 1];
    }
    area_recent.ids[0] = id;
    return id;
}

// How far back area id was in use: 1 the one before this, up to 7; 8 if not in the last seven.
int GM_AreaHistory(int id)
{
    int i;

    for (i = 1; i < 8; i++) {
        if (area_recent.ids[i] == id) {
            break;
        }
    }
    return i;
}

char *GM_GetArea(int unused)
{
    return area_name;
}
