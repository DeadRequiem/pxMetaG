// Sony's library types and functions the game's files use, declared from what the game's code does with them.
// The SDK itself is not part of the project; these declarations are ours.
#ifndef SDK_H
#define SDK_H

typedef struct {
    short vx, vy, vz, pad;
} SVECTOR;

typedef struct {
    long vx, vy, vz, pad;
} VECTOR;

typedef struct {
    short m[3][3];
    long t[3];
} MATRIX;

typedef struct {
    short x, y, w, h;
} RECT;

typedef struct {
    RECT disp;
    RECT screen;
    unsigned char isinter, isrgb24, pad0, pad1;
} DISPENV;

typedef struct {
    unsigned long tag;
    unsigned long code[15];
} DR_ENV;

typedef struct {
    RECT clip;
    short ofs[2];
    RECT tw;
    unsigned short tpage;
    unsigned char dtd, dfe, isbg, r0, g0, b0;
    DR_ENV dr_env;
} DRAWENV;

// A primitive's first word (the address of the next one, and its length), and the word after it (a colour and
// the primitive's code).
typedef struct {
    unsigned addr : 24;
    unsigned len : 8;
    unsigned char r0, g0, b0, code;
} P_TAG;

#define setlen(p, n) (((P_TAG *)(p))->len = (unsigned char)(n))
#define setcode(p, c) (((P_TAG *)(p))->code = (unsigned char)(c))
#define setPolyGT4(p) setlen(p, 12), setcode(p, 0x3C)

// The scratchpad's words.
#define getScratchAddr(offset) ((unsigned long *)(0x1F800000 + (offset) * 4))

// The CPU stack moved to the scratchpad's top around a call, and back.
#define scratch_stack_to(top) __asm__ volatile ( \
    "move $8, %0\n\t" \
    "sw $29, 0($8)\n\t" \
    "addiu $8, $8, -4\n\t" \
    "move $29, $8" \
    : : "r" (top) : "$8", "memory")
#define scratch_stack_back() __asm__ volatile ( \
    "addiu $29, $29, 4\n\t" \
    "lw $29, 0($29)" \
    : : : "memory")

#define setaddr(p, a) (((P_TAG *)(p))->addr = (unsigned long)(a))
#define getaddr(p) ((unsigned long)(((P_TAG *)(p))->addr))
#define termPrim(p) setaddr(p, 0xFFFFFFFF)
#define addPrim(ot, p) setaddr(p, getaddr(ot)), setaddr(ot, p)

typedef struct {
    unsigned long tag;
    unsigned long code[1];
} DR_TPAGE;

typedef struct {
    unsigned long tag;
    unsigned char r0, g0, b0, code;
    short x0, y0;
    short w, h;
} TILE;

// A textured rectangle (20 bytes).
typedef struct {
    unsigned long tag;
    unsigned char r0, g0, b0, code;
    short x0, y0;
    unsigned char u0, v0;
    unsigned short clut;
    short w, h;
} SPRT;

typedef struct {
    short vx, vy;
} DVECTOR;

// A textured, shaded four-cornered polygon (52 bytes).
typedef struct {
    unsigned long tag;
    unsigned char r0, g0, b0, code;
    short x0, y0;
    unsigned char u0, v0;
    unsigned short clut;
    unsigned char r1, g1, b1, p1;
    short x1, y1;
    unsigned char u1, v1;
    unsigned short tpage;
    unsigned char r2, g2, b2, p2;
    short x2, y2;
    unsigned char u2, v2;
    unsigned short pad2;
    unsigned char r3, g3, b3, p3;
    short x3, y3;
    unsigned char u3, v3;
    unsigned short pad3;
} POLY_GT4;

// A textured four-cornered polygon of one colour (40 bytes).
typedef struct {
    unsigned long tag;
    unsigned char r0, g0, b0, code;
    short x0, y0;
    unsigned char u0, v0;
    unsigned short clut;
    short x1, y1;
    unsigned char u1, v1;
    unsigned short tpage;
    short x2, y2;
    unsigned char u2, v2;
    unsigned short pad1;
    short x3, y3;
    unsigned char u3, v3;
    unsigned short pad2;
} POLY_FT4;

// Three joined lines of one colour (28 bytes), ended by the 0x55555555 word.
typedef struct {
    unsigned long tag;
    unsigned char r0, g0, b0, code;
    short x0, y0;
    short x1, y1;
    short x2, y2;
    short x3, y3;
    unsigned long pad;
} LINE_F4;

// A shaded line (20 bytes).
typedef struct {
    unsigned long tag;
    unsigned char r0, g0, b0, code;
    short x0, y0;
    unsigned char r1, g1, b1, p1;
    short x1, y1;
} LINE_G2;

// A shaded four-cornered polygon (36 bytes).
typedef struct {
    unsigned long tag;
    unsigned char r0, g0, b0, code;
    short x0, y0;
    unsigned char r1, g1, b1, p1;
    short x1, y1;
    unsigned char r2, g2, b2, p2;
    short x2, y2;
    unsigned char r3, g3, b3, p3;
    short x3, y3;
} POLY_G4;

#define setPolyFT4(p) setlen(p, 9), setcode(p, 0x2C)
#define setLineF4(p) setlen(p, 6), setcode(p, 0x4C), (p)->pad = 0x55555555
#define setRGB0(p, r, g, b) ((p)->r0 = (r), (p)->g0 = (g), (p)->b0 = (b))

int abs(int i);                        // the C library's; the compiler builds it in
void Square0(VECTOR *v0, VECTOR *v1);
long SquareRoot0(long a);
long ratan2(long y, long x);
int rsin(int a);
int rcos(int a);
MATRIX *RotMatrixYXZ(SVECTOR *r, MATRIX *m);
MATRIX *RotMatrixYXZ_gte(SVECTOR *r, MATRIX *m);
MATRIX *MulRotMatrix(MATRIX *m);
MATRIX *RotMatrixZYX_gte(SVECTOR *r, MATRIX *m);
MATRIX *RotMatrixX(long r, MATRIX *m);
MATRIX *RotMatrixY(long r, MATRIX *m);
MATRIX *RotMatrixZ(long r, MATRIX *m);
MATRIX *RotMatrix(SVECTOR *r, MATRIX *m);
void ReadRotMatrix(MATRIX *m);
void SetRotMatrix(MATRIX *m);
int rand(void);
void srand(unsigned int seed);
void OuterProduct12(VECTOR *v0, VECTOR *v1, VECTOR *v2);
void VectorNormal(VECTOR *v0, VECTOR *v1);
void VectorNormalSS(SVECTOR *v0, SVECTOR *v1);
VECTOR *ApplyMatrixLV(MATRIX *m, VECTOR *v0, VECTOR *v1);
DISPENV *PutDispEnv(DISPENV *env);
DRAWENV *PutDrawEnv(DRAWENV *env);
unsigned short GetTPage(int tp, int abr, int x, int y);
void DrawPrim(void *p);

// libetc
int VSync(int mode);

// libcd
typedef void (*CdlCB)(unsigned char intr, unsigned char *result);
int CdInit(void);
int CdReset(int mode);
void CdFlush(void);
int CdControl(unsigned char com, unsigned char *param, unsigned char *result);
int CdGetSector(void *madr, int size);
CdlCB CdReadyCallback(CdlCB func);
CdlCB CdSyncCallback(CdlCB func);

// libgpu
int ResetGraph(int mode);
int SetGraphDebug(int level);
void SetDispMask(int mask);
int ClearImage(RECT *rect, unsigned char r, unsigned char g, unsigned char b);
int LoadImage(RECT *rect, unsigned long *p);
int MoveImage(RECT *rect, int x, int y);
int DrawSync(int mode);
unsigned long DrawSyncCallback(void (*func)());
unsigned long *ClearOTagR(unsigned long *ot, int n);
void DrawOTag(unsigned long *p);
void SetDrawEnv(DR_ENV *dr_env, DRAWENV *env);

// libgte
void InitGeom(void);

// libapi: the kernel, events, root counters, files
struct DIRENTRY {
    char name[20];
    long attr;
    long size;
    struct DIRENTRY *next;
    long head;
    char system[4];
};
int EnterCriticalSection(void);
void ExitCriticalSection(void);
void SwEnterCriticalSection(void);
void SwExitCriticalSection(void);
long OpenEvent(unsigned long desc, long spec, long mode, long (*func)());
long EnableEvent(long event);
long CloseEvent(long event);
long SetConf(unsigned long events, unsigned long tcbs, unsigned long stack);
long LoadExec(char *file, unsigned long stack, unsigned long size);
long GetRCnt(unsigned long spec);
void ResetCallback(void);
void StopCallback(void);
void SetMem(long megabytes);
void _96_init(void);
void _96_remove(void);
long open(char *name, unsigned long mode);
long close(long fd);
long read(long fd, void *buf, long n);
long write(long fd, void *buf, long n);
long lseek(long fd, long offset, long whence);
long erase(char *name);
long format(char *fs);
struct DIRENTRY *firstfile(char *name, struct DIRENTRY *dir);
struct DIRENTRY *nextfile(struct DIRENTRY *dir);

// libcard
void InitCARD(long pad_enable);
long StartCARD(void);
long StopCARD(void);
void _bu_init(void);
long _card_info(long chan);
long _card_load(long chan);
long _card_clear(long chan);
long _card_read(long chan, long block, unsigned char *buf);

// libspu, libpad
void SpuInit(void);
long SpuSetIRQ(long on_off);
void SpuGetAllKeysStatus(char *status);
void PadStopCom(void);

// libsn: runs the C++ constructors before main
void __main(void);

// libc (the compiler copies memcpy's bytes itself when the count is known)
void *memcpy(void *dst, const void *src, unsigned int n);
void *memset(void *dst, int c, unsigned int n);
char *strcpy(char *dst, const char *src);
int strcmp(const char *a, const char *b);
int strncmp(const char *a, const char *b, unsigned int n);
int strlen(const char *s);
int printf(char *fmt, ...);             // the game links its own, which prints nothing
int fprintf(int stream, char *fmt, ...); // the same
int sprintf(char *buf, char *fmt, ...);

#endif
