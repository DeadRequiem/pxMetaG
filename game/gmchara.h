// The characters the game can make, by code: chara_table (every stage's), then the stage's own (gmchara.c).
#ifndef GMCHARA_H
#define GMCHARA_H

typedef void *(*chara_make)(int name, int maps, unsigned char *args, int x);

typedef struct {
    unsigned short id;
    chara_make make;
} chara_entry;

extern chara_entry chara_table[];       // startup.c's
extern chara_entry *stage_base;         // where the stage is loaded; it begins with its own table

void GM_InitChara(void);
void GM_ResetChara(void);
chara_make GM_GetChara(unsigned char *p);
chara_make GM_GetCharaID(int id);

#endif
