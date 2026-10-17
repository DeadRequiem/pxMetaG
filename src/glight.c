// Stage code: one function of glight.c, which 46 stage binaries carry (the shared file glight_2). Its name is
// not known; it goes by its unit. It has its own MATRIX, as stage code is built without the game's headers.

typedef struct {
    short m[3][3];
    long t[3];
} MATRIX;

// The layout of dg.h's dg_prim: world matrix, follow, flags.
typedef struct {
    MATRIX world;
    int unknown_20;
    unsigned int flags;
} light_target;

typedef struct {
    int head[8];            // the actor
    light_target *target;
    MATRIX *source;
    int off;                // if not 0, flag 0x100 of the target is cleared, otherwise set
} glight_work;

// The source matrix copied to the target, and its flag 0x100 set or cleared.
void u8c2b0bc33f(glight_work *work)
{
    work->target->world = *work->source;
    if (work->off) {
        work->target->flags &= ~0x100;
    } else {
        work->target->flags |= 0x100;
    }
}
