// File cache: 128-entry hash table (open addressing from id % 128) of loaded files by id, + per-extension loaders.
#include "sdk.h"
#include "cache.h"
#include "error.h"
#include "resident.h"
#include "util.h"

typedef struct {
    int id;                             // id in the low 24 bits; 0x1000000 = keep across stages
    void *data;
} cache_entry;

cache_entry *cache_room;                // set by cache_find on a miss: free slot to insert at, 0 if full
cache_entry *cache_kept;                // kept entries, copied into resident memory by cache_save_kept
int cache_kept_count;

cache_loader cache_loaders[26];         // by extension letter 'a'-'z'
cache_entry cache_table[128];

cache_entry *cache_find(int id)
{
    cache_entry *room = 0;
    int start = id % 128;
    cache_entry *e = &cache_table[start];
    int left = 128 - start;
    int n;
    int v;

    for (n = 128; n > 0; n--) {
        v = e->id & 0xFFFFFF;
        if (v == 0) {
            if (!room) {
                room = e;
            }
            break;
        }
        if (v == id) {
            return e;
        }
        e++;
        if (--left == 0) {
            e = cache_table;
        }
    }
    cache_room = room;
    return 0;
}

int cache_id(int code, int c)
{
    c -= 'a';
    if (c >= 26) {
        c += 32;                        // can never pass the check below: only 'a'-'z' work
    }
    if (!(c >= 0 && c < 26)) {
        assertion_failed("cache.c", 227);
    }
    return code + (c << 16);
}

int cache_name_id(char *name, int c)
{
    return cache_id(name_code((unsigned char *)name), c);
}

// "name.ext" -> cache_name_id("name", 'e').
int cache_file_id(char *name)
{
    char buf[32];
    char *p = buf;
    char c;

    for (;;) {
        c = *name++;
        if (c == '.') {
            *p = 0;
            break;
        }
        *p++ = c;
        if (!c) {
            break;
        }
    }
    return cache_name_id(buf, *name);
}

void *GV_GetCache(int id)
{
    cache_entry *e = cache_find(id);

    if (e) {
        return e->data;
    }
    return 0;
}

int cache_add(int id, void *data)
{
    cache_entry *e;

    if (!cache_find(id)) {
        e = cache_room;
        if (e) {
            e->id = id;
            e->data = data;
            return 0;
        }
    }
    return -1;
}

void cache_set_loader(int c, cache_loader loader)
{
    int k = c - 'a';

    if (!(k >= 0 && k < 26)) {
        assertion_failed("cache.c", 288);
    }
    cache_loaders[k] = loader;
}

void cache_clear_loaders(void)
{
    cache_loader *p;
    int n;

    p = cache_loaders;
    for (n = 26; n > 0; n--) {
        *p = 0;
        p++;
    }
}

void cache_clear(void)
{
    cache_entry *e;
    int n;

    e = cache_table;
    for (n = 128; n > 0; n--) {
        e->id = 0;
        e++;
    }
    cache_kept = 0;
    cache_kept_count = 0;
}

// Before a stage change (gamed, when the stage keeps its resident files); gv_reset_memory puts them back.
void cache_save_kept(void)
{
    cache_entry *e, *dst;
    int n, count;

    if (cache_kept) {
        assertion_failed("cache.c", 330);
    }
    e = cache_table;
    count = 0;
    for (n = 128; n > 0; n--) {
        if (e->id & 0x1000000) {
            count++;
        }
        e++;
    }
    if (count) {
        dst = (cache_entry *)resident_alloc(count * sizeof(cache_entry));
        cache_kept = dst;
        cache_kept_count = count;
        e = cache_table;
        for (n = 128; n > 0; n--) {
            if (e->id & 0x1000000) {
                *dst++ = *e;
            }
            e++;
        }
    }
}

void cache_restore_kept(void)
{
    cache_entry *e;
    int n;

    e = cache_table;
    for (n = 128; n > 0; n--) {
        e->id = 0;
        e++;
    }
    e = cache_kept;
    if (e) {
        for (n = cache_kept_count; n > 0; n--) {
            cache_add(e->id, e->data);
            e++;
        }
    }
}

// mode 0: run the extension's loader only; 1: also enter the data; other: enter it marked keep.
// A loader returning <= 0 stops it there and that value is returned.
int cache_enter_file(void *data, int id, int mode)
{
    cache_loader routine;
    cache_entry *e;
    int r;
    int key;

    key = id;
    if (mode == 0) {
        routine = cache_loaders[key / 0x10000];
        if (routine) {
            r = routine(data, key);
            if (r <= 0) {
                return r;
            }
        }
    } else {
        if (cache_find(key) || !(e = cache_room)) {
            printf("id conflict\n");
            return -1;
        }
        routine = cache_loaders[key / 0x10000];
        if (routine) {
            r = routine(data, key);
            if (r <= 0) {
                return r;
            }
        }
        if (mode != 1) {
            e->id = key | 0x1000000;
        } else {
            e->id = key;
        }
        e->data = data;
    }
    return 1;
}
