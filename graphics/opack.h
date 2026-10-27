#ifndef OPACK_H
#define OPACK_H

#include "dg.h"

int DG_MakeObjPacket(dg_part *part, int buffer, int flags);
void opack_set_colors(dg_part *part, int buffer);
void opack_set_textures(dg_part *part, int buffer);
void opack_free(dg_part *part, int buffer);
int opack_make_obj(dg_obj *obj, int buffer);
void opack_free_obj(dg_obj *obj, int buffer);

#endif
