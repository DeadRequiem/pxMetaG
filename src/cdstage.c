// Stage directory (STAGE.DIR) and stage loading: a stage is one stream whose head lists its parts,
// each handed on as its sectors come in.
#include "sdk.h"
#include "error.h"
#include "mem.h"
#include "resident.h"
#include "cache.h"
#include "dgd.h"
#include "startup.h"
#include "fs.h"
#include "mts_new.h"
#include "gmchara.h"

// The sound code's.
unsigned long *LoadInit(void);         // where a wave bank is read
unsigned long *SD_SngDataLoadInit(void); // where a song is read
unsigned long *func_80086A00(void);    // where effects are read
void func_800869EC(void);              // run when a song or effects are in
void func_80086ED4(void);              // run when a wave bank is in
unsigned long *func_80086CEC(unsigned long *p); // takes each sector of a wave bank; returns where the next goes

typedef struct {
    char name[8];
    int offset;                         // sectors from the directory's start
} cdstage_dir_entry;

typedef struct {
    unsigned short id;
    unsigned char kind;                 // 's' read straight to its place, 'n' files, 'r' resident files, 'c' a cache block file, 0 the end
    unsigned char ext;                  // 's': 'b' stage code, 'w' waves, 'm' song, 'e' effects; else the file's letter, 255 on a block's last
    int size;                           // bytes; a block file's place in the block, the block's size on its last
} cdstage_entry;

typedef struct {
    unsigned short id;
    short ext;                          // the file's letter
    int size;
} cdstage_tag;

struct cdstage_load {
    int kind;                           // 0, or 's' once such a part has started
    cdbios_state *cd;
    unsigned long *buffer;              // where the stream is read
    unsigned char *head;
    cdstage_entry *entries;
    cdstage_entry *next;
    unsigned long *data;                // where the parts start, after the list
    unsigned long *files;               // where 'n' and 'r' files go
    unsigned long *limit;               // how far the stream has come in
    int left;                           // bytes of the coming part still to read
    int phase;                          // 2 between parts, 0 in a files part, 1 in a block
    cdstage_entry *done;                // the first part not yet handed on
    unsigned char *now;                 // where handing on has got to
    int part_left;                      // bytes of that part not yet handed on
};

int cdstage_sector = 0;                 // the directory's first sector
int cdstage_dir_size = 0;
int cdstage_count = 0;
cdstage_dir_entry *cdstage_dir = 0;     // kept resident
unsigned long *(*cdstage_feed)(unsigned long *p) = 0; // takes each sector of a wave bank
void (*cdstage_finish)(void) = 0;       // run when a sound part is in
unsigned short cdstage_wave_ids[2] = { 0, 0 }; // the wave banks loaded
unsigned short cdstage_wave_n = 0;
unsigned short cdstage_song_id = 0;
unsigned short cdstage_effect_id = 0;
unsigned short cdstage_unused_id = 0;   // never read

cdstage_load *cdstage_loading;
int cdstage_start_time;
int cdstage_stage_size;                 // gamed.c's; nothing sets it, so 0
int cdstage_resident;                   // set by an 'r' part

int cdstage_dir_read(cdbios_state *cd)
{
    int size;

    if (!cd->sectors) {
        size = cd->buffer[0];
        cd->total = (unsigned int)(size + 3) / 4;
        cd->remaining = cd->total - 512; // the first sector is in already
        cdstage_dir_size = size;
    }
    return 1;
}

void FS_CdStageFileInit(void *buf, int sector)
{
    cdstage_dir_entry **d;
    char *p;
    int kept, size;

    kept = cdstage_dir_size;
    cdstage_sector = sector;
    CDBIOS_ReadRequest(buf, sector, 2048, cdstage_dir_read);
    while (CDBIOS_ReadSync() > 0) {
        func_8008C088(1);
    }
    size = cdstage_dir_size;
    if (!cdstage_dir) {
        cdstage_dir = (cdstage_dir_entry *)resident_alloc(size);
    } else if (kept != size) {
        assertion_failed("cdstage.c", 73);
    }
    p = (char *)buf + 4;
    d = &cdstage_dir;
    printf("%X %X %d\n", p, *d, size);
    mem_copy(p, (char *)*d, size);
    cdstage_count = (unsigned int)size / sizeof(cdstage_dir_entry);
}

int FS_CdGetStageFileTop(char *name)
{
    cdstage_dir_entry *e;
    int i;

    e = cdstage_dir;
    for (i = cdstage_count; i > 0; i--, e++) {
        if (!strncmp(e->name, name, 8)) {
            return e->offset + cdstage_sector;
        }
    }
    return -1;
}

// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
int cdstage_start_part(cdstage_entry *e, cdbios_state *cd)
{
    cdstage_load *ld;
    cdstage_entry *p, *r;
    int id;

    ld = cdstage_loading;
    if (cdstage_finish) {
        cdstage_finish();
        cdstage_finish = 0;
    }
    cdstage_feed = 0;
    switch (e->kind) {
    case 's':
        switch (e->ext) {
        case 'b':
            cd->buffer = (unsigned long *)stage_base;
            break;
        case 'w':
            id = e->id;
            if (cdstage_wave_ids[cdstage_wave_n] != id) {
                cd->buffer = LoadInit();
                cdstage_finish = func_80086ED4;
                cdstage_feed = func_80086CEC;
                cdstage_wave_ids[cdstage_wave_n] = e->id;
            } else {
                cd->buffer = 0;
            }
            cdstage_wave_n++;
            break;
        case 'm':
            id = e->id;
            if (cdstage_song_id != id) {
                cd->buffer = SD_SngDataLoadInit();
                cdstage_finish = func_800869EC;
                cdstage_song_id = e->id;
            } else {
                cd->buffer = 0;
            }
            break;
        case 'e':
            id = e->id;
            if (cdstage_effect_id != id) {
                cd->buffer = func_80086A00();
                cdstage_finish = func_800869EC;
                cdstage_effect_id = e->id;
            } else {
                cd->buffer = 0;
            }
            break;
        }
        ld->left = e->size;
        ld->kind = e->kind;
        return 1;
    case 'r':
        cdstage_resident = 1;           // falls through
    case 'n':
        if (e->size < 0x14000) {        // small parts go 0x19000 bytes on
            ld->files = ld->data + 0x6400;
        } else {
            ld->files = ld->data;
        }
        ld->limit = cd->buffer = ld->files;
        ld->left = e->size;
        break;
    case 'c':
        if (ld->kind == 'c') {          // never: kind is only 0 or 's'
            return 1;
        }
        p = ld->next;
        while (p->kind == 'c') {
            p++;
        }
        if (p[-1].ext != 255) {
            // No way out: the list is printed, then the memory past it, for ever.
            for (r = ld->entries;; r++) {
                printf("%d %c %c %d\n", r->id, r->kind, r->ext, r->size);
                if (r == p - 1) {
                    printf("HERE !!\n");
                }
            }
        }
        ld->limit = cd->buffer = ld->data;
        ld->left = p[-1].size;
        ld->next = p - 1;
        break;
    case 0:
        return 0;
    default:
        printf("WRONG mode %02X (%c)\n", e->kind, e->kind);
        break;
    }
    return 1;
}

int cdstage_read(cdbios_state *cd)
{
    cdstage_load *ld;
    int ret;

    ld = cdstage_loading;
    ld->left -= 2048;
    if (ld->left <= 0) {
        if (!cdstage_start_part(ld->next, cd)) {
            if (cd->remaining > 0) {
                printf("!!! WRONG %d !!!\n", cd->remaining);
            }
            ret = 0;
        } else {
            ret = 2;
        }
        ld->next++;
        return ret;
    }
    if (cdstage_feed) {
        cd->buffer = cdstage_feed(cd->buffer + cd->got);
        return 2;
    }
    ld->limit = cd->buffer + cd->got;
    return 1;
}

int cdstage_read_head(cdbios_state *cd)
{
    cdstage_load *ld;
    cdstage_entry *e;
    unsigned char *h;

    ld = cdstage_loading;
    if (!cd->sectors) {
        h = (unsigned char *)ld->buffer;
        ld->head = h;
        ld->cd = cd;
        ld->entries = (cdstage_entry *)(ld->buffer + 1);
        cd->total = *(short *)(h + 2) << 9; // halfword 1: the stream's length in sectors
        cd->remaining = cd->total - 512;
    }
    if (--ld->head[0]) {                // byte 0: the head's sectors, counted down
        return 1;
    }
    e = ld->entries;
    while (e->kind) {
        e++;
    }
    e++;
    ld->data = (unsigned long *)e;
    ld->limit = (unsigned long *)e;
    cd->callback = (int (*)(void *))cdstage_read;
    ld->next = ld->entries;
    ld->done = ld->next;
    cdstage_start_part(ld->next, cd);
    ld->next++;
    return 2;
}

// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
int cdstage_enter_block(cdstage_load *ld)
{
    cdstage_entry *e;
    unsigned char *now, *end;

    if (ld->phase != 1) {
        ld->phase = 1;
        ld->now = (unsigned char *)ld->data;
    }
    e = ld->done;
    do {
        now = ld->now;
        end = now + e[1].size;
        if (ld->next[-1].kind == 'c' && (unsigned char *)ld->limit < end) {
            return 0;
        }
        cache_enter_file(now + e->size, (e->ext - 'a') << 16 | e->id, 1);
        e++;
        ld->done = e;
    } while (e->ext != 255);
    GV_ResizeMemory(2, (char *)ld->buffer, ld->now + e->size - (unsigned char *)ld->buffer);
    ld->done++;
    return 1;
}

int cdstage_enter_files(cdstage_load *ld)
{
    cdstage_tag *t;
    unsigned char *p, *limit, *data;
    int n, mode;

    if (ld->phase) {
        ld->phase = 0;
        ld->now = (unsigned char *)ld->files;
        ld->part_left = ld->done->size;
    }
    p = ld->now;
    if (ld->done < ld->next - 1) {
        limit = (unsigned char *)-1;
    } else {
        limit = (unsigned char *)ld->limit;
    }
    mode = (ld->done->kind == 'r') * 2; // cache_enter_file: 0 the loader only, 2 entered and kept
    while (p + 8 <= limit) {
        t = (cdstage_tag *)p;
        if (t->size <= 0) {
            printf("ntag %X size %d\n", p, t->size);
            printf("limit = %X\n", limit);
            printf("data %X %c, now %X\n", ld->next, ld->next->kind, ld->limit);
            printf("init %X %c, now %X\n", ld->done, ld->done->kind, ld->now);
            *(int *)1 = 0;
        }
        n = t->size + 8;
        if (p + n > limit) {
            break;
        }
        if (mode) {
            data = (unsigned char *)resident_alloc(t->size);
            mem_copy((char *)p + 8, (char *)data, t->size);
        } else {
            data = p + 8;
        }
        cache_enter_file(data, (t->ext - 'a') << 16 | t->id, mode);
        ld->part_left -= n;
        if (ld->part_left <= 0) {
            ld->phase = 2;
            ld->done++;
            return -1;
        }
        p = (unsigned char *)t + n;
        ld->now = p;
    }
    return 0;
}

// 0 at the list's end and once a cache block is entered: in every stage only 's' parts follow the block.
int cdstage_hand_on(cdstage_load *ld)
{
    int ret;

    if (!ld->done) {
        return 1;
    }
    ret = -1;
    do {
        if (ld->next - 1 < ld->done) {
            goto done;
        }
        switch (ld->done->kind) {
        case 'c':
            if (!cdstage_enter_block(ld)) {
                goto done;
            }
            return 0;
        case 0:
            return 0;
        case 's':
            ld->done++;
            break;
        default:
            ret = cdstage_enter_files(ld);
            break;
        }
    } while (ret < 0);
done:
    return 1;
}

cdstage_load *FS_LoadStageRequest(char *name)
{
    cdstage_load *ld;
    int sector;

    dgd_vblanks = 1;                    // a frame each vertical blank while loading
    printf("load %s\n", name);
    cdstage_start_time = VSync(-1);
    cdstage_resident = 0;
    sector = FS_CdGetStageFileTop(name);
    if (sector < 0) {
        printf("NOT FOUND %s\n", name);
        *(int *)1 = 0;
    }
    ld = mem_alloc_area2(sizeof(cdstage_load));
    if (!ld) {
        printf("no_mem\n");
        *(int *)1 = 0;
    }
    ld->buffer = mem_alloc_largest(2);
    ld->kind = 0;
    ld->phase = 2;
    ld->done = 0;
    cdstage_loading = ld;
    cdstage_wave_n = 0;
    CDBIOS_ReadRequest(ld->buffer, sector, 2048, cdstage_read_head);
    return ld;
}

int FS_LoadStageSync(cdstage_load *ld)
{
    int ret;

    ret = 0;
    if (cdstage_hand_on(ld) || CDBIOS_ReadSync() > 0) {
        ret = 1;
    }
    return ret;
}

void FS_LoadStageComplete(cdstage_load *ld)
{
    printf("load complete time %d\n", VSync(-1) - cdstage_start_time);
    mem_free_area2((char *)ld);
    on_stage_loaded();
    dgd_vblanks = 2;
}
