// GV actor-system core: the per-frame gvd actor (frame count/time, buffer flip, message swap) + memory area layout.
#include "sdk.h"
#include "actor.h"
#include "cache.h"
#include "mem.h"
#include "resident.h"
#include "message.h"
#include "pad.h"
#include "gvd.h"
#include "startup.h"
#include "dgd.h"
#include "mts_new.h"

void func_8008BD3C(void (*report)());

int gv_frame_count = 0;
int gv_last_time = 0;
int gv_buffer;                  // draw buffer 0/1; also picks memory area 0/1. Not flipped on a dropped frame (dgd_skip)
int gv_frame_time;

actor gvd_actor;

void gvd_act(actor *a)
{
    int now;

    gv_frame_count++;
    now = func_8008E644();
    gv_frame_time = now - gv_last_time;
    gv_last_time = now;
    if (dgd_skip == 0) {
        gv_buffer ^= 1;
    }
    if (actor_pause_mask == 0) {
        message_swap();
    }
}

// One dynamic area per draw buffer (see gv_buffer).
void gv_split_memory(void)
{
    mem_init_area(0, 1, (char *)0x80182000, 0x2F000);
    mem_init_area(1, 1, (char *)0x801B1000, 0x2F000);
}

// Both buffers' space as one fixed area 0; area 1 empty.
void gv_join_memory(void)
{
    mem_init_area(0, 0, (char *)0x80182000, 0x5E000);
    mem_init_area(1, 0, 0, 0);
}

void gv_init_memory(void)
{
    mem_clear_areas();
    gv_split_memory();
    mem_init_area(2, 0, (char *)0x80117000, 0x6B000);       // general heap (mem_alloc_area2); resident memory grows down from its base
    printf("RESIDENT TOP %X\n", resident_top);
}

void gv_init_message_pad(void)
{
    message_init();
    pad_init();
}

void gv_reset_memory(void)
{
    cache_restore_kept();
    gv_init_memory();
}

void gv_start(void)
{
    actor_init_levels();
    resident_reset();
    cache_clear_loaders();
    cache_clear();
    gv_init_message_pad();
    actor_add(0, &gvd_actor, 0);
    actor_set_routines(&gvd_actor, gvd_act, 0, "gvd.c");
    gv_buffer = 0;
    gv_frame_count = 0;
    func_8008BD3C(hangup_report);
}
