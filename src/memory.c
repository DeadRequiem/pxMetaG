// Memory areas: 3 areas of up to 512 units in address order. A dynamic area is compacted on tidy after a failed
// allocation; each block moves and its owner's pointer is rewritten, so owners must not keep other copies of it.
#include "sdk.h"
#include "error.h"
#include "mem.h"

typedef struct {
    int w[4];
} mem_block;

mem_area mem_areas[3];

mem_unit *mem_find_unit(mem_area *a, char *addr)
{
    mem_unit *u, *m;
    int n;

    if (addr < a->start || addr >= a->end) {
        return 0;
    }
    n = a->units;
    u = a->unit;
    while (n > 1) {
        m = &u[n / 2];
        if (addr == m->addr) {
            return m;
        }
        if (m->addr < addr) {
            n--;
            u = m + 1;
        }
        n /= 2;
    }
    if (n <= 0 || u->addr != addr) {
        return 0;
    }
    return u;
}

mem_unit *mem_find_free(mem_area *a, int size)
{
    mem_unit *u;
    char *addr, *next;
    int n;

    n = a->units;
    addr = a->unit[0].addr;
    u = a->unit;
    for (; n > 0; n--) {
        next = u[1].addr;
        if (next - addr >= size && u->state == 0) {
            return u;
        }
        addr = next;
        u++;
    }
    return 0;
}

void mem_insert_unit(mem_area *a, mem_unit *u)
{
    mem_unit *p;
    int n;

    p = &a->unit[a->units];
    n = a->units - (u - a->unit);
    for (; n >= 0; n--) {
        p[1] = p[0];
        p--;
    }
    a->units++;
}

void mem_remove_units(mem_area *a, mem_unit *u, int n)
{
    mem_unit *src;
    int i;

    src = u + n;
    for (i = a->units - (u - a->unit) - n; i >= 0; i--) {
        *u = *src;
        u++;
        src++;
    }
    a->units -= n;
}

void mem_free_voided(mem_area *a)
{
    mem_unit *dst, *src;
    int n, joined;

    dst = a->unit;
    src = a->unit;
    joined = 0;
    for (n = a->units; n > 0; n--, src++) {
        if (src->state != 0) {
            if (src->state != 1) {
                *dst++ = *src;
                joined = 0;
                continue;
            }
        }
        if (!joined) {
            dst->addr = src->addr;
            dst->state = 0;
            dst++;
            joined = 1;
        }
    }
    dst->addr = a->end;
    dst->state = 2;
    a->units = dst - a->unit;
}

void mem_compact(mem_area *a)
{
    mem_unit *dst, *src;
    char *addr, *from;
    int n, state, size;

    dst = a->unit;
    n = a->units;
    addr = a->start;
    src = dst;
    for (; n > 0; n--) {
        state = src->state;
        if (state != 0) {
            if (state != 1) {
                from = src->addr;
                size = src[1].addr - from;
                if (from != addr) {
                    dst->addr = addr;
                    dst->state = state;
                    *(char **)state = addr;     // tell the owner where its block went
                    mem_copy(from, addr, size);
                }
                addr += size;
                dst++;
            }
        }
        src++;
    }
    if (addr != a->end) {
        dst->addr = addr;
        dst->state = 0;
        dst++;
    }
    dst->addr = a->end;
    dst->state = 2;
    a->units = dst - a->unit;
}

void mem_clear_areas(void)
{
    int i;

    for (i = 0; i < 3; i++) {
        mem_init_area(i, 0, 0, 0);
    }
}

void mem_init_area(int area, int dynamic, char *start, int size)
{
    mem_area *a;

    if (!(area >= 0 && area < 3)) {
        assertion_failed("memory.c", 355);
    }
    size &= ~15;
    a = &mem_areas[area];
    a->flags = dynamic != 0;
    a->start = start;
    a->end = start + size;
    a->units = 1;
    a->unit[0].addr = start;
    a->unit[0].state = 0;
    a->unit[1].addr = start + size;
    a->unit[1].state = 2;
}

void mem_tidy_area(int area)
{
    mem_area *a;
    int flags;

    if (!(area >= 0 && area < 3)) {
        assertion_failed("memory.c", 379);
    }
    a = &mem_areas[area];
    flags = a->flags;
    if (flags & 6) {
        if (flags & 4) {
            if (flags & 1) {
                mem_compact(a);
                a->flags &= ~6;
            }
        }
        if (flags & 2) {
            mem_free_voided(a);
            a->flags &= ~2;
        }
    }
    a->flags &= ~6;
}

void mem_print_area(int area)
{
    mem_area *a;
    mem_unit *u;
    int n, size, free, total, voided, max_free, state;
    char *addr;

    if (!(area >= 0 && area < 3)) {
        assertion_failed("memory.c", 409);
    }
    a = &mem_areas[area];
    printf("system %d ( ", area);
    if (a->flags & 1) {
        printf("dynamic ");
    }
    if (a->flags & 2) {
        printf("voided ");
    }
    if (a->flags & 4) {
        printf("failed ");
    }
    printf(")\n");
    printf("  addr = %08x - %08x, units = %d\n", a->start, a->end, a->units);
    if (!(a->units >= 0 && a->units < 512)) {
        assertion_failed("memory.c", 418);
    }
    free = 0;
    voided = 0;
    max_free = 0;
    u = a->unit;
    total = a->end - a->start;
    for (n = a->units; n > 0; n--) {
        state = u->state;
        addr = u->addr;
        size = u[1].addr - addr;
        if (state == 0) {
            free += size;
            if (max_free < size) {
                max_free = size;
            }
        } else if (state == 1) {
            voided += size;
        }
        u++;
    }
    printf("  free = %d / %d, voided = %d, max_free = %d\n", free, total, voided, max_free);
}

void mem_print_units(int area)
{
    mem_area *a;
    mem_unit *u;
    char *addr;
    int n, size, state;

    if (!(area >= 0 && area < 3)) {
        assertion_failed("memory.c", 451);
    }
    a = &mem_areas[area];
    printf("system %d ( ", area);
    if (!(a->flags & 1)) {
        printf("static ");
    } else {
        printf("dynamic ");
    }
    if (a->flags & 2) {
        printf("voided ");
    }
    if (a->flags & 4) {
        printf("failed ");
    }
    printf(")\n");
    u = a->unit;
    for (n = a->units; n > 0; n--) {
        state = u->state;
        addr = u->addr;
        size = u[1].addr - addr;
        if (state == 0) {
            printf("---- %8d bytes ( from %08x free )\n", size, addr);
        } else if (state == 1) {
            printf("==== %8d bytes ( from %08x void )\n", size, addr);
        } else if (state == 2) {
            printf("++++ %8d bytes ( from %08x used )\n", size, addr);
        } else {
            printf("**** %8d bytes ( from %08x user %08x )\n", size, addr, state);
        }
        u++;
    }
    printf("\n");
}

void *mem_alloc(int area, int size)
{
    return mem_alloc_for(area, size, 2);
}

// user: 2 for a fixed area; for a dynamic one, the address of the owner's pointer (set here, rewritten by
// mem_compact). 0 when out of memory.
void *mem_alloc_for(int area, int size, int user)
{
    mem_area *a;
    mem_unit *u;
    char *addr;

    if (!(area >= 0 && area < 3)) {
        assertion_failed("memory.c", 507);
    }
    a = &mem_areas[area];
    if (!(size > 0)) {
        assertion_failed("memory.c", 509);
    }
    if (user == 2) {
        if (a->flags & 1) {
            assertion_failed("memory.c", 512);
        }
    } else {
        if (!(a->flags & 1)) {
            assertion_failed("memory.c", 514);
        }
    }
    if (a->units < 511) {
        size = (size + 15) & ~15;
        u = mem_find_free(a, size);
        if (!u) {
            a->flags |= 4;
        } else {
            addr = u->addr;
            if (size < u[1].addr - addr) {
                mem_insert_unit(a, u);
                u[1].addr = addr + size;
                u[1].state = 0;
            }
            u->state = user;
            if (user != 2) {
                *(char **)user = addr;
            }
            return addr;
        }
    } else {
        print_error("$", area);         // unit table full
    }
    print_error("!", area);             // allocation failed
    return 0;
}

void GV_FreeMemory(int area, char *addr)
{
    mem_area *a;
    mem_unit *u, *p;
    int n;

    if (!(area >= 0 && area < 3)) {
        assertion_failed("memory.c", 574);
    }
    a = &mem_areas[area];
    if (a->flags & 1) {
        assertion_failed("memory.c", 576);
    }
    u = mem_find_unit(a, addr);
    if (!u || u->state == 0) {
        print_error("GV_FreeMemory: Freed invalid memory in %d\n", area);
        return;
    }
    u->state = 0;
    p = u;
    n = 0;
    if (u != a->unit && u[-1].state == 0) {
        n = 1;
    } else {
        p++;
    }
    if (u[1].state == 0) {
        n++;
    }
    if (n) {
        mem_remove_units(a, p, n);
    }
}

// Deferred: the block is only marked void and freed by the next mem_tidy_area.
void GV_FreeMemory2(int area, char **addr)
{
    mem_area *a;
    mem_unit *u;

    if (!(area >= 0 && area < 3)) {
        assertion_failed("memory.c", 609);
    }
    a = &mem_areas[area];
    u = mem_find_unit(a, *addr);
    if (!u) {
        print_error("GV_FreeMemory2: Freed invalid memory in %d\n", area);
        return;
    }
    u->state = 1;
    a->flags |= 2;
}

void mem_copy(char *src, char *dst, int size)
{
    mem_block *s, *d;
    int n;

    n = (int)src & 3;
    if (((int)dst & 3) != n) {
        for (n = size; n > 0; n--) {
            *dst++ = *src++;
        }
        return;
    }
    size -= n;
    for (; n > 0; n--) {
        *dst++ = *src++;
    }
    s = (mem_block *)src;
    d = (mem_block *)dst;
    for (n = (unsigned)size >> 4; n > 0; n--) {
        *d++ = *s++;
    }
    src = (char *)s;
    dst = (char *)d;
    for (n = size & 15; n > 0; n--) {
        *dst++ = *src++;
    }
}

void mem_clear(char *p, int size)
{
    int *w;
    int n;

    n = (int)p & 3;
    size -= n;
    for (; n > 0; n--) {
        *p++ = 0;
    }
    w = (int *)p;
    for (n = (unsigned)size >> 4; n > 0; n--) {
        w[0] = 0;
        w[1] = 0;
        w[2] = 0;
        w[3] = 0;
        w += 4;
    }
    p = (char *)w;
    for (n = size & 15; n > 0; n--) {
        *p++ = 0;
    }
}

void *mem_alloc_area2(int size)
{
    return mem_alloc(2, size);
}

void mem_free_area2(char *addr)
{
    GV_FreeMemory(2, addr);
}

void mem_void_area2(char *addr)
{
    GV_FreeMemory2(2, &addr);
}

void *mem_alloc_largest(int area)
{
    mem_area *a;
    mem_unit *u;
    int n, size, max;

    max = 0;
    a = &mem_areas[area];
    u = a->unit;
    for (n = a->units; n > 0; n--) {
        if (u->state == 0) {
            size = u[1].addr - u->addr;
            if (max < size) {
                max = size;
            }
        }
        u++;
    }
    if (!(max > 0)) {
        assertion_failed("memory.c", 737);
    }
    return mem_alloc(area, max);
}

// Shrink only; not checked (growing would overlap the next unit). Returns the freed tail's start, else 0.
char *GV_ResizeMemory(int area, char *addr, int size)
{
    mem_area *a;
    mem_unit *u;

    a = &mem_areas[area];
    u = mem_find_unit(a, addr);
    if (!u || u->state != 2) {
        print_error("GV_ResizeMemory: invalid memory in %d\n", area);
        return 0;
    }
    if (u[1].addr - u->addr == size) {
        return 0;
    }
    mem_insert_unit(a, u);
    u[1].addr = u->addr + size;
    u[1].state = 0;
    return u[1].addr;
}
