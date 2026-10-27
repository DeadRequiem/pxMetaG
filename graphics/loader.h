#ifndef LOADER_H
#define LOADER_H

#include "sdk.h"
#include "dg.h"

typedef struct {
    unsigned char maker;
    unsigned char version;
    unsigned char encoding;
    unsigned char bpp;
    unsigned short xmin, ymin;
    unsigned short xmax, ymax;
    unsigned short hdpi, vdpi;
    unsigned char palette[48];          // 16 colours, r g b
    unsigned char reserved;
    unsigned char planes;
    unsigned short bpl;                 // bytes per plane line
    unsigned short palette_kind;
    unsigned short hscreen, vscreen;
    unsigned short magic;               // the game's fields from here: 12345
    unsigned short flags;               // 1 8-bit (else 16 colours), 0x30 blending
    unsigned short x, y;                // place in VRAM
    unsigned short clut_x, clut_y;      // palette's place in VRAM
    unsigned short colors;              // palette size
    unsigned char unknown_58[0x80 - 0x58];
} loader_pcx;                           // 128-byte PCX header

typedef struct {
    RECT clut_rect;
    unsigned short clut[256];
    RECT rect;
    unsigned char pixels[1];
} loader_image;                         // unpacked for VRAM: palette, then pixels

int loader_init_kmd(void *data, int id);
int loader_init_n(void *data, int id);
int loader_init_o(void *data, int id);
int loader_init_i(void *data, int id);
int loader_init_s(void *data, int id);
int DG_LoadInitLit(void *data, int id);
int DG_LoadInitPcx(void *data, int id);
int DG_LoadInitKmdar(void *data, int id);

#endif
