// anime.c: sprites that a byte script animates, made from presets.
#ifndef ANIME_H
#define ANIME_H

// 20 bytes.
typedef struct {
    SVECTOR pos;
    SVECTOR step;                       // added to pos each frame
    short script;                       // which of the preset's scripts it runs
    short frame;                        // its first cell
} anime_part;

// 28 bytes.
typedef struct {
    unsigned short tex;                 // texture code
    short cols;                         // cells across the texture
    short rows;                         // and down
    short frames;                       // cells in use, for command 1's next and random
    short n;                            // parts
    short ot_offset;
    short abr;                          // blending 0-3; 4 or more none
    short w;
    short h;
    unsigned char shade;                // each colour part's value
    anime_part *parts;                  // the maker's, set before each use
    unsigned char *scripts;             // byte 2 how many (< 5), then each one's offset from here, big-endian
} anime_def;

void *anime_new(MATRIX *follow, int map, anime_def *def);
void *anime_new_at(MATRIX *world, int map, anime_def *def);

void anime_muzzle_flash(MATRIX *m);
void anime_muzzle_smoke(MATRIX *m, int force);
void anime_socom_flash(MATRIX *m, MATRIX *m2, int kind);
void anime_magazine_drop(MATRIX *m);
void anime_launch_smoke(MATRIX *m);
void anime_claymore_flash(SVECTOR *pos, SVECTOR *rot);
void anime_smoke_burst(SVECTOR *pos);
void anime_small_flash(MATRIX *m);
void anime_smoke_puff(MATRIX *m);
void anime_long_flash(MATRIX *m);
void anime_small_explosion(SVECTOR *pos);
void anime_flash_column(MATRIX *m);
void anime_cigarette_smoke(SVECTOR *pos);
void anime_flash_unlit(SVECTOR *pos);

#endif
