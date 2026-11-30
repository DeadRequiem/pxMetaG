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
#define setSemiTrans(p, abe) \
    ((abe) ? setcode(p, ((P_TAG *)(p))->code | 2) : setcode(p, ((P_TAG *)(p))->code & ~2))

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
#define termPrim(p) setaddr(p, 0xFFFFFF)
#define addPrim(ot, p) setaddr(p, getaddr(ot)), setaddr(ot, p)

// A CLUT's number from its place in VRAM.
#define getClut(x, y) (((y) << 6) | (((x) >> 4) & 0x3F))

typedef struct {
    unsigned long tag;
    unsigned long code[1];
} DR_TPAGE;

typedef struct {
    unsigned long tag;
    unsigned long code[2];
} DR_STP;

typedef struct {
    unsigned long tag;
    unsigned long code[2];
} DR_AREA;

// A copy from one place in VRAM to another.
typedef struct {
    unsigned long tag;
    unsigned long code[5];
} DR_MOVE;

// A line of one colour (16 bytes).
typedef struct {
    unsigned long tag;
    unsigned char r0, g0, b0, code;
    short x0, y0;
    short x1, y1;
} LINE_F2;

// Three joined shaded lines (40 bytes), ended by the 0x55555555 word.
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
    unsigned long pad;
} LINE_G4;

// A one-pixel point (12 bytes).
typedef struct {
    unsigned long tag;
    unsigned char r0, g0, b0, code;
    short x0, y0;
} TILE_1;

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
    unsigned char r, g, b, cd;
} CVECTOR;

// A drawing-priority packet (12 bytes).
typedef struct {
    unsigned long tag;
    unsigned long code[2];
} DR_PRIO;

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

// Two joined lines of one colour (24 bytes), ended by the 0x55555555 word.
typedef struct {
    unsigned long tag;
    unsigned char r0, g0, b0, code;
    short x0, y0;
    short x1, y1;
    short x2, y2;
    unsigned long pad;
} LINE_F3;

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

// A flat triangle (20 bytes).
typedef struct {
    unsigned long tag;
    unsigned char r0, g0, b0, code;
    short x0, y0;
    short x1, y1;
    short x2, y2;
} POLY_F3;

// A flat four-cornered polygon (24 bytes).
typedef struct {
    unsigned long tag;
    unsigned char r0, g0, b0, code;
    short x0, y0;
    short x1, y1;
    short x2, y2;
    short x3, y3;
} POLY_F4;

#define setPolyFT4(p) setlen(p, 9), setcode(p, 0x2C)
#define setPolyG4(p) setlen(p, 8), setcode(p, 0x38)
#define setLineF4(p) setlen(p, 6), setcode(p, 0x4C), (p)->pad = 0x55555555
#define setLineG4(p) setlen(p, 9), setcode(p, 0x5C), (p)->pad = 0x55555555, (p)->p2 = 0, (p)->p3 = 0
#define setRGB0(p, r, g, b) ((p)->r0 = (r), (p)->g0 = (g), (p)->b0 = (b))
#define setRGB1(p, r, g, b) ((p)->r1 = (r), (p)->g1 = (g), (p)->b1 = (b))
#define setRGB2(p, r, g, b) ((p)->r2 = (r), (p)->g2 = (g), (p)->b2 = (b))
#define setRGB3(p, r, g, b) ((p)->r3 = (r), (p)->g3 = (g), (p)->b3 = (b))

int abs(int i);                        // the C library's; the compiler builds it in
void Square0(VECTOR *v0, VECTOR *v1);
long SquareRoot0(long a);
long ratan2(long y, long x);
int rsin(int a);
int rcos(int a);
MATRIX *RotMatrixYXZ(SVECTOR *r, MATRIX *m);
SVECTOR *ApplyMatrixSV(MATRIX *m, SVECTOR *v0, SVECTOR *v1);
VECTOR *ApplyRotMatrix(SVECTOR *v0, VECTOR *v1);
VECTOR *ApplyRotMatrixLV(VECTOR *v0, VECTOR *v1);
void RotTrans(SVECTOR *v0, VECTOR *v1, long *flag);
long RotTransPers(SVECTOR *v0, long *sxy, long *p, long *flag);
long RotTransPers3(SVECTOR *v0, SVECTOR *v1, SVECTOR *v2, long *sxy0, long *sxy1, long *sxy2, long *p, long *flag);
MATRIX *RotMatrixYXZ_gte(SVECTOR *r, MATRIX *m);
MATRIX *MulRotMatrix(MATRIX *m);
MATRIX *RotMatrixZYX_gte(SVECTOR *r, MATRIX *m);
MATRIX *RotMatrixX(long r, MATRIX *m);
MATRIX *RotMatrixY(long r, MATRIX *m);
MATRIX *RotMatrixZ(long r, MATRIX *m);
MATRIX *RotMatrix(SVECTOR *r, MATRIX *m);
void ReadRotMatrix(MATRIX *m);
MATRIX *MulMatrix0(MATRIX *m0, MATRIX *m1, MATRIX *m2);
MATRIX *MulMatrix2(MATRIX *m0, MATRIX *m1);
MATRIX *MulMatrix(MATRIX *m0, MATRIX *m1);
void SetRotMatrix(MATRIX *m);
void SetTransMatrix(MATRIX *m);
int rand(void);
void srand(unsigned int seed);
VECTOR *OuterProduct0(VECTOR *v0, VECTOR *v1, VECTOR *v2);
void OuterProduct12(VECTOR *v0, VECTOR *v1, VECTOR *v2);
void VectorNormal(VECTOR *v0, VECTOR *v1);
long VectorNormalS(VECTOR *v0, SVECTOR *v1);
void VectorNormalSS(SVECTOR *v0, SVECTOR *v1);
VECTOR *ApplyMatrixLV(MATRIX *m, VECTOR *v0, VECTOR *v1);
DISPENV *PutDispEnv(DISPENV *env);
DRAWENV *PutDrawEnv(DRAWENV *env);
unsigned short GetTPage(int tp, int abr, int x, int y);
void DrawPrim(void *p);

// libetc
int VSync(int mode);
int VSyncCallback(void (*func)());

// libcd
typedef void (*CdlCB)(unsigned char intr, unsigned char *result);
// A place on the disc: minute, second and sector, each in binary-coded decimal.
typedef struct {
    unsigned char minute;
    unsigned char second;
    unsigned char sector;
    unsigned char track;
} CdlLOC;
int CdRead2(long mode);
int CdInit(void);
int CdReset(int mode);
void CdFlush(void);
int CdControl(unsigned char com, unsigned char *param, unsigned char *result);
int CdControlB(unsigned char com, unsigned char *param, unsigned char *result);
int CdGetSector(void *madr, int size);
CdlCB CdReadyCallback(CdlCB func);
CdlCB CdSyncCallback(CdlCB func);

// libgpu
int ResetGraph(int mode);
int SetGraphDebug(int level);
void SetDispMask(int mask);
int ClearImage(RECT *rect, unsigned char r, unsigned char g, unsigned char b);
int LoadImage(RECT *rect, unsigned long *p);
void SetDrawArea(DR_AREA *p, RECT *r);
void SetDrawStp(DR_STP *p, int pbw);
MATRIX *ScaleMatrix(MATRIX *m, VECTOR *v);
int StoreImage(RECT *rect, unsigned long *p);
int LoadImage2(RECT *rect, unsigned long *p);
int StoreImage2(RECT *rect, unsigned long *p);
int MoveImage(RECT *rect, int x, int y);
int DrawSync(int mode);
unsigned long DrawSyncCallback(void (*func)());
unsigned long *ClearOTagR(unsigned long *ot, int n);
void DrawOTag(unsigned long *p);
void SetDrawEnv(DR_ENV *dr_env, DRAWENV *env);
void SetDrawTPage(DR_TPAGE *p, int dfe, int dtd, int tpage);
void SetPriority(DR_PRIO *p, int pbc, int pbw);

// libgte
void InitGeom(void);

// libapi: the kernel, events, root counters, files, threads
// The BIOS's thread record (0xC0 bytes; the thread table at *(0x110), the running thread's at **(0x108)).
struct TCB {
    long status;
    long mode;
    unsigned long reg[40];              // 29 the stack pointer, 35 the status register
    long system[6];
};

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
long TestEvent(long event);
int OpenTh(void (*func)(), unsigned long sp, unsigned long gp);
int CloseTh(int thread);
int ChangeTh(int thread);
unsigned long GetGp(void);
unsigned long GetSp(void);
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

// libspu
typedef struct {
    short left, right;
} SpuVolume;

typedef struct {
    SpuVolume volume;
    long reverb;
    long mix;
} SpuExtAttr;

typedef struct {
    unsigned long mask;
    SpuVolume mvol;
    SpuVolume mvolmode;
    SpuVolume mvolx;
    SpuExtAttr cd;
    SpuExtAttr ext;
} SpuCommonAttr;

typedef struct {
    unsigned long mask;
    long mode;
    SpuVolume depth;
    long delay;
    long feedback;
} SpuReverbAttr;

typedef struct {
    unsigned long voice;
    unsigned long mask;
    SpuVolume volume;
    SpuVolume volmode;
    SpuVolume volumex;
    unsigned short pitch;
    unsigned short note;
    unsigned short sample_note;
    short envx;
    unsigned long addr;
    unsigned long loop_addr;
    long a_mode;
    long s_mode;
    long r_mode;
    unsigned short ar;
    unsigned short dr;
    unsigned short sr;
    unsigned short rr;
    unsigned short sl;
    unsigned short adsr1;
    unsigned short adsr2;
} SpuVoiceAttr;

void SpuInitMalloc(long num, char *top);
void SpuSetCommonAttr(SpuCommonAttr *attr);
unsigned long SpuSetPitchLFOVoice(long on_off, unsigned long bits);
unsigned long SpuSetNoiseVoice(long on_off, unsigned long bits);
long SpuSetReverb(long on_off);
void SpuSetTransferMode(long mode);
long SpuMalloc(long size);
long SpuReserveReverbWorkArea(long on_off);
void SpuClearReverbWorkArea(long mode);
long SpuSetReverbModeParam(SpuReverbAttr *attr);
void SpuSetReverbDepth(SpuReverbAttr *attr);
unsigned long SpuSetReverbVoice(long on_off, unsigned long bits);
unsigned long SpuSetTransferStartAddr(unsigned long addr);
unsigned long SpuWrite(unsigned char *addr, unsigned long size);
long SpuIsTransferCompleted(long flag);
unsigned long SpuSetIRQAddr(unsigned long addr);
void *SpuSetIRQCallback(void (*func)());
void SpuSetVoiceAttr(SpuVoiceAttr *attr);
void SpuGetVoiceAttr(SpuVoiceAttr *attr);
void SpuSetKey(long on_off, unsigned long voice_bit);
long SpuGetKeyStatus(unsigned long voice_bit);
void SpuQuit(void);
void SpuInit(void);
long SpuSetIRQ(long on_off);
void SpuGetAllKeysStatus(char *status);

// libpad
void PadStopCom(void);
int PadInfoAct(int port, int act, int term);
int PadSetActAlign(int port, unsigned char *data);
int PadGetState(int port);
void PadInitDirect(unsigned char *pad1, unsigned char *pad2);
void PadSetAct(int port, unsigned char *data, int len);
int PadStartCom(void);
void StopPAD(void);
void ChangeClearPAD(int mode);

// libsn: runs the C++ constructors before main
void __main(void);

// libc (the compiler copies memcpy's bytes itself when the count is known)
void *memcpy(void *dst, const void *src, unsigned int n);
void *memset(void *dst, int c, unsigned int n);
char *strcpy(char *dst, const char *src);
int strcmp(const char *a, const char *b);
int strncmp(const char *a, const char *b, unsigned int n);
int strlen(const char *s);
#ifndef MTS_NEW_C                       // mts_new.c defines both, with no arguments
int printf(char *fmt, ...);             // the game links its own, which prints nothing
int fprintf(int stream, char *fmt, ...); // the same
#endif
int PClseek(int fd, int offset, int mode);
int sprintf(char *buf, char *fmt, ...);

// Sony's code that only the stage binaries carry, each its own copy.
// libgte
MATRIX *CompMatrix(MATRIX *m0, MATRIX *m1, MATRIX *m2);     // m0 times m1, translation too, into m2
MATRIX *MulRotMatrix0(MATRIX *m0, MATRIX *m1);              // the GTE's rotation matrix times m0, into m1
MATRIX *RotMatrix_gte(SVECTOR *r, MATRIX *m);
void SetLightMatrix(MATRIX *m);
void SetColorMatrix(MATRIX *m);
void NormalColorCol(SVECTOR *v0, CVECTOR *v1, CVECTOR *v2);
// libgpu
void SetDrawMove(DR_MOVE *p, RECT *rect, int x, int y);
void SetPolyFT4(POLY_FT4 *p);
void SetPolyGT4(POLY_GT4 *p);
void SetSprt(SPRT *p);
void SetTile(TILE *p);
// libcd: the streaming functions
void StSetRing(unsigned long *ring_addr, unsigned long ring_size);
void StUnSetRing(void);
void StSetStream(unsigned long mode, unsigned long start_frame, unsigned long end_frame, void (*func1)(),
                 void (*func2)());
unsigned long StFreeRing(unsigned long *base);
unsigned long StGetNext(unsigned long **addr, unsigned long **header);
// libpress
void DecDCTReset(int mode);
int DecDCTvlc2(unsigned long *bs, unsigned long *buf, unsigned short *table);
void DecDCTvlcBuild(unsigned short *table);
void DecDCTin(unsigned long *buf, int mode);
void DecDCTout(unsigned long *buf, int size);
int DecDCToutCallback(void (*func)());
// libc2
char *strncpy(char *dst, const char *src, unsigned int n);

#endif
