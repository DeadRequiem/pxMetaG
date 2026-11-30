// In-game movie: one of the movie table's played from the disc, decoded a 16-pixel column at a time into the buffer
// not shown, with its subtitles, the rest of the game paused; button 0x40 ends it.
#include "sdk.h"
#include "actor.h"
#include "display.h"
#include "gvd.h"
#include "mem.h"
#include "fs.h"
#include "gcl.h"
#include "gamed.h"
#include "chanl.h"
#include "dgd.h"
#include "textfont.h"
#include "mts_new.h"
#include "paddrv.h"

typedef struct {
    unsigned short id;
    unsigned short type;                // 0x8001 a frame; else the subtitles' block
    unsigned short sector;
    unsigned short sectors;
    unsigned long frame;
    unsigned long size;
    unsigned short width;
    unsigned short height;
} movie_header;

typedef struct {
    int next;                           // bytes to the next, 0 for the last
    int start;                          // in the movie's clock (105/256 of a vertical blank)
    int length;
    int unknown_C;
    char text[4];
} movie_sub;

typedef struct {
    char unknown_0[10];
    short subs;                         // bytes to the first subtitle
    int kanji;                          // bytes to their kanji
} movie_subs;

typedef struct {
    actor head;
    fs_movie *info;
    RECT rect;                          // the column being drawn
    int decoded;                        // before the start, frames to wait
    int start_vbl;
    short width;
    short height;
    short end_x;
    short vlc;
    short image;
    short frame;
    short fade_in;                      // frames
    short fade_out;                     // the frame it starts at
    int proc;                           // run at the end, or -1
    movie_subs *subs;
    movie_sub *sub;
    int sub_end;
    unsigned short *table;
    unsigned long *ring;
    unsigned long *vlc_bufs[2];
    unsigned long *image_bufs[2];
} movie_work;

extern int GM_GameStatus;
extern int gv_buffer;
// In each stage's data:
extern movie_work movie_actor;          // the one movie's work, where its callbacks find it
extern char movie_found[];              // "MOVIE %d\n"
extern char movie_not_found[];          // "NOT FOUND\n"
extern char movie_file[];               // "movie.c"

void sd_xa_on(void);
void sd_xa_off(void);
void jimaku_set(char *text, int timer);
void jimaku_close(void);

#define BCD(n) ((n) / 10 * 16 + (n) % 10)

// Sets the disc's place to sector (until that takes) and starts reading (mode 480), again until the read starts.
void movie_start_cd(int sector)
{
    CdlLOC loc;
    int seconds;

    do {
        seconds = sector / 75;
        loc.sector = BCD(sector % 75);
        loc.second = BCD(seconds % 60);
        loc.minute = BCD(seconds / 60);
        while (!CdControl(2, (unsigned char *)&loc, 0)) {
        }
    } while (!CdRead2(480));
}

void movie_frame(movie_work *work);

// The next frame or block from the stream: 1 a frame started, -1 the subtitles read, 0 the end (or none for 300
// vertical blanks).
// Not built: kept as assembly until it matches (open-items.md).
int movie_next(movie_work *work)
{
    unsigned long *addr;
    movie_header *header;
    movie_subs *subs;
    movie_sub *sub;
    int size;
    int start;
    int result;

    start = VSync(-1);
    while (StGetNext(&addr, (unsigned long **)&header)) {
        if (VSync(-1) - start > 300) {
            return 0;
        }
    }
    if (header->type == 0x8001) {
        if (header->frame < work->frame) {
            return 0;
        }
        work->frame = header->frame;
        if (work->info->frame - 2 < header->frame) {
            return 0;
        }
        work->width = header->width;
        work->height = header->height;
        work->vlc = 1 - work->vlc;
        DecDCTvlc2(addr, work->vlc_bufs[work->vlc], work->table);
        result = 1;
    } else {
        size = header->sectors * 2016;
        mem_alloc_for(0, size, (int)&work->subs);
        mem_copy((char *)addr, (char *)work->subs, size);
        subs = work->subs;
        sub = (movie_sub *)((char *)subs + subs->subs);
        if (!sub->next && !sub->start && !sub->length) {
            sub = 0;
        }
        work->sub = sub;
        work->sub_end = 0;
        result = -1;
        font_set_kanji(3, (unsigned char *)subs + subs->kanji);
        work->start_vbl = mts_get_vbl_count();
    }
    StFreeRing(addr);
    return result;
}

// A column decoded: drawn, and the next started, or the frame done.
void movie_column_done(void)
{
    movie_work *work;

    work = &movie_actor;
    work->rect.x += 16;
    LoadImage(&work->rect, work->image_bufs[work->image]);
    work->image = 1 - work->image;
    if (work->rect.x < work->end_x) {
        DecDCTout(work->image_bufs[work->image], work->height * 8);
    } else {
        work->decoded = 1;
    }
}

void movie_fade(int level)
{
    TILE tile;
    DR_TPAGE mode;
    TILE *t;

    setlen(&mode, 1);
    mode.code[0] = 0xE1000440;
    DrawPrim(&mode);
    t = &tile;
    if (level > 255) {
        level = 255;
    }
    if (level < 0) {
        level = 0;
    }
    *(int *)&t->r0 = level << 16 | level << 8 | level;
    setlen(t, 3);
    setcode(t, 0x62);
    t->y0 = 24;
    t->w = 320;
    t->x0 = 0;
    t->h = 160;
    DrawPrim(t);
    DrawSync(0);
}

void movie_frame(movie_work *work)
{
    movie_sub *sub;
    int result;
    short h;
    short unused[4];
    int last;
    int time;

    DrawSync(0);
    work->rect.x = gv_buffer == 0 ? 304 : -16;
    work->rect.y = 24;
    work->rect.w = 16;
    h = work->height;
    if (work->height > 224) {
        h = 224;
    }
    work->rect.h = h;
    work->end_x = work->rect.x + work->width;
    work->decoded = 0;
    DecDCTout(work->image_bufs[work->image], work->height * 8);
    DecDCTin(work->vlc_bufs[work->vlc], 2);
    while ((result = movie_next(work)) < 0) {
    }
    while (!work->decoded) {
    }
    time = mts_get_vbl_count() - work->start_vbl;
    time = time * 105 / 256;
    sub = work->sub;
    if (sub) {
        if (!work->sub_end) {
            if (time >= sub->start) {
                jimaku_set(sub->text, 0);
                work->sub_end = sub->start + sub->length;
            }
        } else if (time >= work->sub_end) {
            jimaku_close();
            work->sub_end = 0;
            if (sub->next) {
                sub = (movie_sub *)((char *)sub + sub->next);
            } else {
                sub = 0;
            }
            work->sub = sub;
        }
    }
    if (work->fade_in > work->frame) {
        movie_fade((work->fade_in - work->frame) * 255 / work->fade_in);
    } else if (work->fade_out < work->frame) {
        last = work->info->frame - 1;
        last -= work->fade_out;
        movie_fade((work->frame - work->fade_out) * 255 / last);
    }
    if (paddrv_buttons(0) & 0x40) {
        result = 0;
    }
    if (!result) {
        sd_xa_off();
        GV_DestroyActor(&work->head);
    }
}

void movie_setup(movie_work *work)
{
    int result;
    int i;

    if (work->decoded-- > 0) {
        chanl_stop_render();
        return;
    }
    sd_xa_on();
    gv_split_memory();
    mem_alloc_for(0, 0x11000, (int)&work->table);
    mem_alloc_for(0, 0x10000, (int)&work->ring);
    for (i = 0; i < 2; i++) {
        mem_alloc_for(1, 0x17800, (int)&work->vlc_bufs[i]);
        mem_alloc_for(0, 7680, (int)&work->image_bufs[i]);
    }
    DecDCTReset(0);
    DecDCToutCallback(movie_column_done);
    StSetRing(work->ring, 32);
    StSetStream(0, 0, -1, 0, 0);
    movie_start_cd(work->info->pos);
    DecDCTvlcBuild(work->table);
    work->head.act = (actor_routine)movie_frame;
    work->vlc = 0;
    work->image = 0;
    dgd_vblanks = 1;
    work->start_vbl = mts_get_vbl_count();
    while ((result = movie_next(work)) < 0) {
    }
    if (!result) {
        sd_xa_off();
        GV_DestroyActor(&work->head);
    }
}

void movie_die(movie_work *work)
{
    DecDCToutCallback(0);
    StUnSetRing();
    CdControlB(9, 0, 0);
    gv_split_memory();
    actor_pause_mask &= ~1;
    chanl_resume_render();
    dgd_vblanks = 2;
    work->info = 0;
    jimaku_close();
    display_hold = 0x7FFF0000;
    GM_GameStatus &= 0x7FFFFFFF;
    if (work->proc >= 0) {
        GCL_ExecProc(work->proc, 0);
    }
}

movie_work *movie_start(int id)
{
    movie_work *work;
    fs_movie *info;
    int frames;

    GM_GameStatus |= 0x80000000;
    if (movie_actor.info) {
        return 0;
    }
    work = &movie_actor;
    mem_clear((char *)work, sizeof(movie_work));
    printf(movie_found, id);
    info = FS_GetMovieInfo(id);
    if (!info) {
        printf(movie_not_found);
        return 0;
    }
    actor_add(1, &work->head, 0);
    actor_set_routines(&work->head, (actor_routine)movie_setup, (actor_routine)movie_die, movie_file);
    movie_actor.info = info;
    movie_actor.decoded = 1;
    display_hold = 1;
    movie_actor.fade_in = 1;
    frames = info->frame;
    movie_actor.proc = -1;
    actor_pause_mask |= 1;
    movie_actor.fade_out = frames - 1;
    movie_actor.fade_in = 11;
    movie_actor.fade_out = frames - 11;
    return work;
}

void *movie_new(int name, int map)
{
    movie_work *work;

    work = movie_start(name);
    if (!work) {
        return 0;
    }
    if (GCL_GetOption('i')) {
        work->fade_in += parse_int(parse_next());
    }
    if (GCL_GetOption('o')) {
        work->fade_out -= parse_int(parse_next());
    }
    if (GCL_GetOption('p')) {
        work->proc = parse_int(parse_next());
    }
    return work;
}
