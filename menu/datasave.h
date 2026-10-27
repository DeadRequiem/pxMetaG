// datasave.c: the save screen, for the game's data or another kind of file.
#ifndef DATASAVE_H
#define DATASAVE_H

#include "card.h"
#include "pad.h"

// A list's entry: its text and what choosing it gives.
typedef struct {
    char name[32];
    int value;
} ds_entry;

// What is saved: the game's data (id 'G') or another kind.
typedef struct {
    unsigned char id;
    unsigned char icon;                 // ds_icons' entry; 0 (the game's) picks it by the rank, var_link[3]
    unsigned char number;               // letter 18 of the file's name, less 64: the photo's number, the game's places
    unsigned char blocks;               // the file's size in 8 KB blocks
    char *name;
    void (*make_title)(char *title, card_port *dir, int hours, int minutes);
    void (*entry_text)(char *buf, ds_entry *e);
    void (*make_body)(char *buf);
} ds_kind;

extern char ds_name[];                  // the file's name on the card, as it is being made

void ds_open_kind(ds_kind *kind);
int ds_run(pad_state *pad);
void ds_close(void);

#endif
