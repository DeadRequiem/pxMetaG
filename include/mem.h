// Not memory.h: PsyQ has one of its own.
#ifndef MEM_H
#define MEM_H

typedef struct {
    char *addr;
    int state;                          // 0 free, 1 void (freed on tidy), 2 used / end mark, else &owner's pointer
} mem_unit;

typedef struct {
    int flags;                          // 1 dynamic, 2 has void units, 4 an allocation failed
    char *start;
    char *end;
    int units;                          // unit[units] is the end mark
    mem_unit unit[512];
} mem_area;

extern mem_area mem_areas[3];

void mem_clear_areas(void);
void mem_init_area(int area, int dynamic, char *start, int size);
void mem_tidy_area(int area);
void mem_print_area(int area);
void mem_print_units(int area);
void *mem_alloc(int area, int size);
void *mem_alloc_for(int area, int size, int user);
void GV_FreeMemory(int area, char *addr);
void GV_FreeMemory2(int area, char **addr);
void mem_copy(char *src, char *dst, int size);
void mem_clear(char *p, int size);
void *mem_alloc_area2(int size);
void mem_free_area2(char *addr);
void mem_void_area2(char *addr);
void *mem_alloc_largest(int area);
char *GV_ResizeMemory(int area, char *addr, int size);

#endif
