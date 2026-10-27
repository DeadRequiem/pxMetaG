// Traps a stage's script sets with its trap command, and the events tested against them (trapcmd.c).
// Codes are name_code's of the script's names; 0 answers any.
#ifndef TRAPCMD_H
#define TRAPCMD_H

#include "sdk.h"
#include "hzd.h"

// 24 bytes.
typedef struct {
    unsigned short name;
    unsigned short code;
    unsigned short what;                // the event's what, or one of its list
    unsigned short maps;                // the map bits it holds in
    unsigned char flags;                // 0x80 while met; 0x02 also answers 0x21CA; low bits as trap_check_flags' mask
    unsigned char status;               // condition 2's entry of trap_status_bits
    unsigned char button;               // condition 4's entry of trap_buttons
    unsigned char test;                 // low bits the conditions (1 facing, 2 status, 4 a button); 0x40 runs each
                                        // time; 0x80 a procedure, else a block
    unsigned short dir;                 // condition 1: the facing
    unsigned short range;               // and how far from it
    int delay;                          // frames to wait first, or 0
    int proc;                           // the procedure, or the block
} trap_entry;

// 28 bytes; a control holds one.
typedef struct {
    unsigned short name;
    unsigned short code;
    unsigned short what;
    short n;                            // how many of list
    unsigned short list[6];
    SVECTOR pos;                        // where; pad the facing
} trap_event;

void trap_set(int unused, trap_entry *table, int n);
void trap_clear(int maps);
void trap_event_init(trap_event *ev, int name);
void trap_check(hzd_handler *hzd, trap_event *ev, int mode);
void trap_check_flags(hzd_handler *hzd, trap_event *ev, int flags);
void trap_check_list_any(hzd_handler *hzd, trap_event *ev);

#endif
