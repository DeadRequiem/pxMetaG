#ifndef TEXTFONT_H
#define TEXTFONT_H

// A text window: its layout, its pixels in memory and where they go in VRAM.
typedef struct {
    unsigned char cols;                 // characters a line holds
    unsigned char rows;
    unsigned char xgap;                 // pixels between characters
    unsigned char ygap;                 // pixels between lines; font_print starts this far down
    unsigned char tab;                  // characters to a tab stop
    unsigned char palette;              // font_print's
    unsigned char flags;                // 1 one line only, 2 no line-end rules and a character more, 0x10 clear
    unsigned char widest;               // the widest line drawn, in pixels
    RECT *area;
    RECT rect;
    unsigned char *pixels;
    short pitch;                        // bytes a line of pixels
    short width;                        // pixels a line of text
    short height;
    short bottom;                       // the line being drawn's y + 14
    RECT clut_rect;
    unsigned short *clut;               // four palettes of four colours, then the pixels
} font_text;

void font_load(void);
void font_set_kanji(int set, unsigned char *p);
void font_open(font_text *f, RECT *area, int clut_x, int clut_y);
int font_layout(font_text *f, int cols, int rows, int xgap, int ygap, int tab, int flags);
void font_set_color(font_text *f, int n, int color, int back);
int font_buffer_size(font_text *f);
void font_set_buffer(font_text *f, unsigned char *buf);
unsigned short *font_buffer(font_text *f);
int font_kanji(int code);
unsigned long font_ascii_sign(int c);
void font_draw_kanji(unsigned char *buf, int x, int y, int pitch, unsigned char *glyph);
int font_draw_ascii(unsigned char *buf, int x, int y, int pitch, unsigned char c);
int font_code_width(int code);
void font_show_rubi(int on);
void font_span_start(int end, int x, int y);
void font_span_close(int end);
int font_rubi_sign(int code);
int font_rubi_width(int *count, unsigned char *s);
int font_draw_rubi_sign(unsigned char *buf, int x, int y, int pitch, int n);
void font_draw_rubi(unsigned char *buf, int x, int y, int pitch, unsigned char *s);
int font_draw(font_text *f, int x, int y, unsigned char *s, int palette);
void font_clear(font_text *f);
void font_upload(font_text *f);
void font_upload_clut(font_text *f);
int font_print(font_text *f, unsigned char *s);

#endif
