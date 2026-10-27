// Graphics object types: models (one per part of a model file), textures, objects and their parts, primitives.
#ifndef DG_H
#define DG_H

#include "sdk.h"

typedef struct {
    int flags;                          // 2 semi-transparent, 4 unlit (pshade.c), 0x400 two-sided (proj.c)
    int n_polys;
    long box[6];                        // min x, y, z, then max x, y, z
    long pos[3];                        // joint position in the parent
    int parent;                         // parent part, -1 for the object root
    int next_part;                      // part holding more of this one's polygons, -1 none
    int n_vertices;
    SVECTOR *vertices;                  // pad of a vertex shared with the parent = its index in the parent's packets
    unsigned char *faces;               // 4 vertex indices per polygon
    int n_normals;
    SVECTOR *normals;
    unsigned long *normal_idx;          // 4 normal indices per polygon (bytes)
    unsigned char *uvs;                 // 4 (u, v) per polygon, 0-255 across the polygon's texture
    unsigned short *textures;           // texture code per polygon
    char unknown_54[4];
} dg_model;

// Loaded model file ('k'): header, then n_parts models. Its box is read through the object's model pointer.
typedef struct {
    int count;                          // parts posed and drawn (an object's n_parts); the rest are next_part overflow
    int n_parts;                        // < 256; an object gets room for all of them
    long box[6];
    dg_model parts[1];
} dg_kmd;

typedef struct {
    unsigned short id;                  // texture code, 0 = free slot
    unsigned char resident;             // 1 if restored from the resident copy
    unsigned char extra;                // set with the texture; meaning unknown
    unsigned short tpage;
    unsigned short clut;
    unsigned char u, v;                 // place in the texture page
    unsigned char w, h;                 // size - 1
} dg_texture;

dg_texture *text_get(int code);

typedef struct dg_part {
    MATRIX world;
    MATRIX screen;                      // channel view x world, what the GTE projects with
    dg_model *model;
    unsigned long *colors;              // 4 colour words per polygon, or 0
    struct dg_part *next;               // more polygons of this part, packed after its own
    short on_screen;                    // 0 off, 1 partly, 2 wholly on screen
    short keep;                         // frames left before an off-screen part's packets are freed
    short ot_offset;                    // subtracted from each packet's depth for its ordering-table slot
    short polys;
    POLY_GT4 *packs[2];                 // per buffer, owned memory (moved by mem_compact)
} dg_part;

// What the channel queues hold.
typedef struct {
    MATRIX world;
    MATRIX *follow;                     // if set, world is copied from it each frame
    dg_model *model;                    // whole object's bounding box (really a dg_kmd)
    int flags;                          // 0x10 test parts, 0x20 test the box, 0x80 hidden, 0x200 clut-marked (bound.c)
    unsigned short groups;              // drawn only while one of these is in dg_shown_groups; 0 = always
    short n_parts;
    short chanl;                        // -1..1: channel chanl + 1
    short on_screen;                    // as a part's
    MATRIX *light;                      // light + colour matrices (two), used with flag 8
    SVECTOR *rots;                      // each part's joint angles, or 0
    SVECTOR *adjust;                    // extra turn after the joints' (Z, X, Y), or 0
    SVECTOR *root_rot;                  // root part's angles, instead of rots[0]
    SVECTOR *movs;                      // without rots: each part's offset from its parent, or 0
    dg_part parts[1];
} dg_obj;

// Packets for both buffers follow this header.
typedef struct dg_prim {
    MATRIX world;
    MATRIX *follow;                     // if set, world is copied from it each frame
    int flags;                          // kind in bits 0-4 (prim_kinds); 0x100 or 0x800 not drawn; the rest how to
                                        // draw
    unsigned short groups;              // as an object's
    short n;                            // packets per buffer
    short chanl;                        // -1..1: channel chanl + 1
    short ot_offset;
    short size;                         // packet bytes
    short points;                       // screen points per packet
    short xy;                           // offset of the first
    short step;                         // bytes from one to the next
    SVECTOR *verts;                     // the points, packet after packet
    void *extra;                        // a rectangle or an offset, by kind
    char *packs[2];
    short n_verts;                      // points for a drawing function, in threes
    short unknown_4a;
    void *unknown_4c;                   // a pointer (snake_e1.c's spark angles) or 0
    void (*draw)(struct dg_prim *prim, char *pack, int n); // own drawing, with flag 0x2000
} dg_prim;

#endif
