// Meryl's think code (s10a and s10ar; s12a carries it with no caller): hits on her two targets, her voices and
// her motions by mode. Her place, copied out each frame, is read by wolf's think code.
#include "sdk.h"
#include "actor.h"
#include "target.h"
#include "object.h"
#include "geom.h"
#include "blood.h"
#include "sound.h"
#include "strctrl.h"
#include "gcl.h"
#include "util.h"
#include "mel10.h"

extern SVECTOR zero_vector;
void gamed_game_over(void);             // gamed.c's
int GM_ConfigMotionAdjust(gm_object *obj, SVECTOR *adjust);
void *d_bloods_new(SVECTOR *pos, int kind, int size, int frames);
// In each stage's data:
extern SVECTOR melthnk_blood_offset;    // (0, 0, 100)
extern SVECTOR melthnk_blood_turn;      // (-1024, 0, 0) at first, turned further at random by each blood
extern SVECTOR melthnk_pos;             // her place, each frame

// Her voice n, unless a stream is playing.
void melthnk_voice(mel10_work *work, int n)
{
    if (strctrl_status() == -1) {
        VoxStream(work->v[n], 0);
    }
}

void melthnk_clear_adjust(mel10_work *work, int n)
{
    SVECTOR *p;
    int i;

    for (p = work->adjust, i = 0; i < n; i++, p++) {
        *p = zero_vector;
    }
}

// Blood 100 out from part n, turned by a wandering turn, and drops on the floor under it.
void melthnk_blood(mel10_work *work, int part, int kind)
{
    MATRIX m;
    SVECTOR pos;

    geom_set_matrix(&work->obj.head.objs->parts[part].world);
    geom_move(&melthnk_blood_offset);
    melthnk_blood_turn.vx += rand_around(128);
    melthnk_blood_turn.vy += rand_around(128);
    melthnk_blood_turn.vz += rand_around(512);
    geom_turn(&melthnk_blood_turn);
    ReadRotMatrix(&m);
    blood_new(&m, kind);
    pos.vx = m.t[0];
    pos.vy = -30000;
    pos.vz = m.t[2];
    d_bloods_new(&pos, 0, rand_below(256) + 256, 60);
}

void melthnk_set_action(mel10_work *work, int action)
{
    work->action = action;
    GM_ConfigObjectAction(&work->obj.head, action, 0, 4);
}

// Starts the action, or once it has reached its end goes to mode next.
void melthnk_action(mel10_work *work, int action, int next)
{
    if (work->action != action) {
        work->action = action;
        GM_ConfigObjectAction(&work->obj.head, action, 0, 4);
    } else if (work->obj.head.action_state == 1) {
        work->mode = next;
    }
}

// Her 'o' procedure, if any, with her health.
void melthnk_report(mel10_work *work)
{
    script_args args;
    int value;

    value = 0;
    if (work->o >= 0) {
        value = work->health;
        args.argc = 1;
        args.argv = &value;
        GCL_ForceExecProc(work->o, &args);
    }
}

// Her mode's motion or voices; a hit takes a quarter of its damage from her health (on her second target an eighth),
// then a hurt sound and mode 3 or 4 ('a' after its voice for the second), or with none left mode 5, 'b' and the end.
void melthnk_think(mel10_work *work)
{
    target *t;

    t = work->body;
    melthnk_pos = work->ctrl.pos;
    switch (work->mode) {
    case 0:
        melthnk_action(work, 0, 0);
        break;
    case 2:
        melthnk_action(work, 1, 0);
        break;
    case 3:
        melthnk_action(work, 2, 1);
        break;
    case 4:
        melthnk_action(work, 3, 1);
        break;
    case 1:
        if (work->hit2 == 0) {
            switch (work->voice_a) {
            case 0:
                melthnk_voice(work, 0);
                break;
            case 1:
                melthnk_voice(work, 1);
                break;
            case 2:
                melthnk_voice(work, 2);
                break;
            case 3:
                melthnk_voice(work, 3);
                break;
            }
            if (++work->voice_a >= 4) {
                work->voice_a = 0;
            }
        } else {
            switch (work->voice_b) {
            case 0:
                melthnk_voice(work, 4);
                break;
            case 1:
                melthnk_voice(work, 5);
                break;
            case 2:
                melthnk_voice(work, 6);
                break;
            }
            if (++work->voice_b >= 3) {
                work->voice_b = 0;
            }
        }
        work->mode = 0;
        break;
    case 5:
        melthnk_action(work, 4, 6);
        work->f6A0 = 90;
        return;
    case 6:
        if (--work->f6A0 > 0) {
            melthnk_action(work, 5, 6);
            return;
        }
        work->state = 1;
        work->mode = 7;
        return;
    case 7:
        melthnk_action(work, 5, 7);
        break;
    }
    if (work->voice == 0) {
        if ((t->damaged & 4) && t->hit_kind != 2) {
            work->health -= work->body->taken / 4;
            melthnk_report(work);
            work->hit2 = 0;
            melthnk_clear_adjust(work, 16);
            work->f6A8 = 0;
            work->f6A4 = 0;
            melthnk_blood(work, rand_below(8), 2);
            if (work->health > 0) {
                work->voice = 1;
                sound_play_with(0, 63, 133);
                switch (rand_below(4)) {
                case 0:
                case 1:
                    work->mode = 3;
                    break;
                case 2:
                case 3:
                    work->mode = 4;
                    break;
                }
            } else {
                work->mode = 5;
                if (work->voice_a != -1) {
                    sound_play_with(0, 63, 134);
                    work->voice_a = -1;
                }
                if (work->b != -1) {
                    GCL_ForceExecProc(work->b, 0);
                }
                gamed_game_over();
            }
        } else if ((work->body2->damaged & 4) || t->hit_kind == 2) {
            work->hit2 = 1;
            if (t->hit_kind == 2) {
                work->health -= work->body->taken / 4;
            } else {
                work->health -= work->body2->taken / 8;
            }
            melthnk_report(work);
            melthnk_blood(work, rand_below(8), 2);
            if (work->health <= 0) {
                work->mode = 5;
                if (work->voice_a != -1) {
                    sound_play_with(0, 63, 134);
                    work->voice_a = -1;
                }
                if (work->b != -1) {
                    GCL_ForceExecProc(work->b, 0);
                }
                gamed_game_over();
            } else {
                work->voice = 1;
                sound_play_with(0, 63, 133);
                switch (rand_below(4)) {
                case 0:
                case 1:
                    work->mode = 3;
                    break;
                case 2:
                case 3:
                    work->mode = 4;
                    break;
                }
            }
        }
    }
    work->body->damaged &= ~4;
    work->body->taken = 0;
    work->body->life = 1024;
    work->body->hit_kind = 0;
    work->body2->damaged &= ~4;
    work->body2->taken = 0;
    work->body2->life = 1024;
    work->body2->hit_kind = 0;
    if (work->voice == 1 && strctrl_status() == 2) {
        work->voice = 2;
    } else if (work->voice == 2 && strctrl_status() == -1) {
        work->voice = 0;
        work->body->damaged &= ~4;
        work->body2->damaged &= ~4;
        if (work->hit2 == 1 && work->a != -1) {
            GCL_ForceExecProc(work->a, 0);
        }
    }
}

void melthnk_init(mel10_work *work)
{
    work->f6A4 = 0;
    work->f6A0 = 0;
    work->f6A8 = 0;
    work->drain = 0;
    work->voice = 0;
    work->mode = 0;
    work->action = 6;
    GM_ConfigMotionAdjust(&work->obj.head, work->adjust);
    melthnk_clear_adjust(work, 16);
    melthnk_set_action(work, 0);
    work->state = 0;
}
