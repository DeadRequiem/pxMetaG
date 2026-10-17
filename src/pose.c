// Pose renderer (first on channel 1): each object's part world matrices (rigid, by joint angles, or by offsets)
// and screen matrices for the frame, worked in the scratchpad.
#include "sdk.h"
#include "dg.h"
#include "chanl.h"
#include "display.h"
#include "prim.h"
#include "gte.h"
#include "pose.h"

typedef struct {
    MATRIX view;                        // channel's, y squashed
    MATRIX world;                       // object's; parts[-1], the root's parent
    MATRIX parts[24];                   // world matrices: at most 24 parts
    MATRIX root;                        // part 0's, turned by root_rot
    MATRIX saved;                       // object's, while adjust is applied
} pose_work;                            // scratchpad layout

#define POSE_WORK ((pose_work *)getScratchAddr(0))

// Object flag 0x40: every part at the object's matrix (screen matrices included).
void pose_rigid(dg_obj *obj, int n)
{
    dg_part *part;
    int i;

    gte_SetRotMatrix(&POSE_WORK->view);
    gte_ldclmv(&POSE_WORK->world);
    gte_rtir();
    gte_stclmv(&POSE_WORK->parts[0]);
    gte_ldclmv((char *)&POSE_WORK->world + 2);
    gte_rtir();
    gte_stclmv((char *)&POSE_WORK->parts[0] + 2);
    gte_ldclmv((char *)&POSE_WORK->world + 4);
    gte_rtir();
    gte_stclmv((char *)&POSE_WORK->parts[0] + 4);
    gte_SetTransMatrix(&POSE_WORK->view);
    gte_ldlv0(POSE_WORK->world.t);
    gte_rt();
    gte_stlvl(POSE_WORK->parts[0].t);
    part = obj->parts;
    for (i = n; i > 0; i--) {
        part->world = POSE_WORK->world;
        part->screen = POSE_WORK->parts[0];
        part++;
    }
}

void pose_screen(dg_obj *obj, int n)
{
    dg_part *part;
    MATRIX *m;

    gte_SetRotMatrix(&POSE_WORK->view);
    gte_SetTransMatrix(&POSE_WORK->view);
    m = POSE_WORK->parts;
    part = obj->parts;
    for (; n > 0; n--) {
        gte_ldlv0(m->t);
        gte_rt();
        gte_stlvl(part->screen.t);
        gte_ldclmv(m);
        gte_rtir();
        gte_stclmv(&part->screen);
        gte_ldclmv((char *)m + 2);
        gte_rtir();
        gte_stclmv((char *)&part->screen + 2);
        gte_ldclmv((char *)m + 4);
        gte_rtir();
        gte_stclmv((char *)&part->screen + 4);
        part++;
        m++;
    }
}

// No rots: each part at its movs offset from its parent, turned as the object.
void pose_slide(dg_obj *obj, int n)
{
    SVECTOR *mov;
    dg_part *part;
    MATRIX *m;
    int i;

    mov = obj->movs;
    gte_SetRotMatrix(&POSE_WORK->world);
    m = POSE_WORK->parts;
    part = obj->parts;
    for (i = n; i > 0; i--) {
        gte_SetTransMatrix(&POSE_WORK->parts[part->model->parent]);
        gte_ldv0(mov);
        gte_rt();
        gte_ReadRotMatrix(m);
        gte_stlvl(m->t);
        part->world = *m;
        mov++;
        part++;
        m++;
    }
}

// Each part turned at its joint and hung from its parent; part 1 hangs from root (root_rot if set). With
// adjust, each part is then turned again (Z, X, Y) and the object's matrix put back.
void pose_joints(dg_obj *obj, int n)
{
    MATRIX *root, *saved, *m, *parent, *from;
    SVECTOR *rot, *adjust;
    dg_part *part;
    dg_model *model;
    int i;

    m = POSE_WORK->parts;
    saved = &POSE_WORK->saved;
    root = &POSE_WORK->root;
    rot = obj->rots;
    adjust = obj->adjust;
    part = obj->parts;
    model = obj->parts[0].model;
    if (obj->root_rot) {
        RotMatrixZYX_gte(obj->root_rot, root);
    } else {
        RotMatrixZYX_gte(rot, root);
    }
    root->t[0] = model->pos[0];
    root->t[1] = model->pos[1];
    root->t[2] = model->pos[2];
    if (!adjust) {
        gte_SetRotMatrix(&POSE_WORK->world);
        gte_ldclmv(root);
        gte_rtir();
        gte_stclmv(root);
        gte_ldclmv((char *)root + 2);
        gte_rtir();
        gte_stclmv((char *)root + 2);
        gte_ldclmv((char *)root + 4);
        gte_rtir();
        gte_stclmv((char *)root + 4);
        gte_SetTransMatrix(&POSE_WORK->world);
        gte_ldlv0(root->t);
        gte_rt();
        gte_stlvl(root->t);
    } else {
        *saved = POSE_WORK->world;
        POSE_WORK->world = prim_identity;
    }
    for (i = n; i > 0; i--) {
        model = part->model;
        parent = &POSE_WORK->parts[model->parent];
        RotMatrixZYX_gte(rot, m);
        m->t[0] = model->pos[0];
        m->t[1] = model->pos[1];
        m->t[2] = model->pos[2];
        if (i == n - 1) {
            from = root;
        } else {
            from = parent;
        }
        gte_SetRotMatrix(from);
        gte_ldclmv(m);
        gte_rtir();
        gte_stclmv(m);
        gte_ldclmv((char *)m + 2);
        gte_rtir();
        gte_stclmv((char *)m + 2);
        gte_ldclmv((char *)m + 4);
        gte_rtir();
        gte_stclmv((char *)m + 4);
        gte_SetTransMatrix(from);
        gte_ldlv0(m->t);
        gte_rt();
        gte_stlvl(m->t);
        if (!adjust) {
            part->world = *m;
        } else {
            if (adjust->vz) {
                RotMatrixZ(adjust->vz, m);
            }
            if (adjust->vx) {
                RotMatrixX(adjust->vx, m);
            }
            if (adjust->vy) {
                RotMatrixY(adjust->vy, m);
            }
            adjust++;
        }
        part++;
        m++;
        rot++;
    }
    if (adjust) {
        m = POSE_WORK->parts;
        part = obj->parts;
        gte_SetRotMatrix(saved);
        gte_SetTransMatrix(saved);
        for (i = n; i > 0; i--) {
            gte_ldlv0(m->t);
            gte_rt();
            gte_stlvl(m->t);
            gte_ldclmv(m);
            gte_rtir();
            gte_stclmv(m);
            gte_ldclmv((char *)m + 2);
            gte_rtir();
            gte_stclmv((char *)m + 2);
            gte_ldclmv((char *)m + 4);
            gte_rtir();
            gte_stclmv((char *)m + 4);
            part->world = *m;
            part++;
            m++;
        }
    }
}

void pose_obj(dg_obj *obj)
{
    int n;

    n = obj->n_parts;
    if (obj->follow) {
        obj->world = *obj->follow;
    }
    POSE_WORK->world = obj->world;
    if (obj->flags & 0x40) {
        pose_rigid(obj, n);
    } else {
        if (obj->rots) {
            pose_joints(obj, n);
        } else if (obj->movs) {
            pose_slide(obj, n);
        }
        pose_screen(obj, n);
    }
}

void pose_render(dg_chanl *chanl, int buffer)
{
    dg_obj **q;
    int n;

    q = (dg_obj **)chanl->queue;
    POSE_WORK->view = chanl->view;
    display_squash(&POSE_WORK->view);
    for (n = chanl->objs; n > 0; n--) {
        pose_obj(*q++);
    }
}
