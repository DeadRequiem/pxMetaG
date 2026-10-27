// The stage's colour tables changed and put back (0x8007B88C-0x8007BC2C; the file and its names are ours): 15 pairs
// of rows of 256 at VRAM (768, 196) keep the originals, and the copies at (768, 226) are the ones drawn with
// (likely). A colour change (the goggles': clutfx_start) and the white flash of explosions (clutfx_flash_on) each
// rewrite the copies; ending one gives the other's colours again, or the originals.

#include "sdk.h"
#include "clutfx.h"

int clutfx_flags = 0;                   // 1 the flash, 2 a colour change
// Where the copies are, and the originals; their y moves on.
RECT clutfx_to = {768, 226, 256, 2};
RECT clutfx_from = {768, 196, 256, 2};

extern void (*clutfx_area)(void);       // the colour change: rewrites the copies
extern unsigned short (*clutfx_pixel)(unsigned short c); // the colour change for one colour
extern unsigned short clut_buffer[512];  // goggle.c's and goggleir.c's buffer too

// The first pair of the originals into clut_buffer. Nothing calls it.
void clutfx_save(void)
{
    StoreImage(&clutfx_from, (unsigned long *)clut_buffer);
}

// The copies made from the originals again.
void clutfx_restore(void)
{
    RECT to, from;
    int i;

    to = clutfx_to;
    from = clutfx_from;
    for (i = 15; i > 0; i--) {
        DrawSync(0);
        StoreImage2(&from, (unsigned long *)clut_buffer);
        DrawSync(0);
        LoadImage2(&to, (unsigned long *)clut_buffer);
        from.y += 2;
        to.y += 2;
    }
}

// For a new stage (dgd_reset).
void clutfx_reset(void)
{
    clutfx_flags = 0;
}

// Every colour of the copies but black (0 or 0x8000) made colour, its top bit kept.
void clutfx_fill(unsigned short colour)
{
    RECT to;
    unsigned short *p;
    unsigned short c, t;
    int i, n;

    to = clutfx_to;
    for (i = 15; i > 0; i--) {
        DrawSync(0);
        StoreImage2(&to, (unsigned long *)clut_buffer);
        DrawSync(0);
        p = clut_buffer;
        for (n = 512; n > 0; n--) {
            c = *p;
            t = c & 0x8000;
            if (c & 0x7FFF) {
                c = colour | t;
            } else {
                c = t;
            }
            *p = c;
            p++;
        }
        LoadImage2(&to, (unsigned long *)clut_buffer);
        to.y += 2;
    }
}

// The flash: white, or white as the colour change makes it.
void clutfx_flash_on(void)
{
    unsigned short colour;

    clutfx_flags |= 1;
    colour = 0x7FFF;
    if (clutfx_flags & 2) {
        colour = clutfx_pixel(0x7FFF);
    }
    clutfx_fill(colour);
}

// The flash ended: the colour change's colours again, or the originals.
void clutfx_flash_off(void)
{
    clutfx_flags &= ~1;
    if (clutfx_flags & 2) {
        clutfx_area();
    } else {
        clutfx_restore();
    }
}

// A colour change: done at once unless the flash is on (its end does it then).
void clutfx_start(void (*area)(void), unsigned short (*pixel)(unsigned short c))
{
    clutfx_area = area;
    clutfx_pixel = pixel;
    clutfx_flags |= 2;
    if (!(clutfx_flags & 1)) {
        area();
    }
}

// The colour change ended: the originals again unless the flash is on.
void clutfx_stop(void)
{
    clutfx_flags &= ~2;
    if (!(clutfx_flags & 1)) {
        clutfx_restore();
    }
}

// The colour change n times over the one colour at p: p is not moved on. Nothing calls it.
void clutfx_apply(unsigned short *p, int n)
{
    if (clutfx_flags & 2) {
        for (; n > 0; n--) {
            *p = clutfx_pixel(*p);
        }
    }
}
