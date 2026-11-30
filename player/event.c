// The player's script events: the messages snake_take_messages kept, run once a frame. Acts, moves and stances
// asked by the script start the states that play them (snake_act holds what was asked); others set flags, move the
// player or remove it. A message not done yet is kept for the next frame.
#include "sdk.h"
#include "actor.h"
#include "control.h"
#include "object.h"
#include "motion.h"
#include "message.h"
#include "error.h"
#include "snake.h"

extern SVECTOR zero_vector;             // its file is not known (docs/open-items.md)
extern int tabako_smoke;

void snake_crawlspace_off(snake_work *work);
int GM_ConfigMotionControl(gm_object *obj, motion_ctrl *m, int name, motion_joint *a_joints, motion_joint *b_joints,
                           control *ctrl, SVECTOR *rots);

void snake_do_events(snake_work *work)
{
    message *m;
    message *keep;
    int heights[2];
    int kept;
    int i;
    int n;
    int bits;
    snake_act *act;
    snake_act *p;
    int flag;

    if (work->n_messages == 0) {
        return;
    }
    if (snake_flags_test(work, 0x20000)) {
        return;
    }
    m = work->messages;
    kept = 0;
    keep = work->messages;
    for (i = work->n_messages; i > 0; i--, m++) {
        switch (m->data[0]) {
        case 0xBE0A:
            flag = 1;
            goto act;
        case 0x937A:
            flag = 0;
        act:
            if (snake_flags_test(work, 0x8000000)) {
                break;
            }
            n = m->n;
            m->n = 0;
            if (n < 2) {
                assertion_failed("event.c", 246);
            }
            bits = 0;
            work->act.action = m->data[1];
            work->act.a2 = -1;
            work->act.a4 = -1;
            work->act.a6 = -1;
            work->act.flags = 0;
            act = &work->act;
            if (n >= 3) {
                work->act.a2 = m->data[2];
            }
            if (n >= 4) {
                work->act.a4 = m->data[3];
            }
            if (n >= 5) {
                work->act.a6 = m->data[4];
            }
            if (n >= 6) {
                bits = work->act.flags = m->data[5];
            }
            if (snake_is_dead() && !flag) {
                snake_status_clear(4);
                m->n = 0;
                printf("force act cancel\n");
                break;
            }
            act->fE = 0;
            if (flag) {
                act->fE = 1;
            }
            if (!(bits & 0x80)) {
                if (work->motion == 0) {
                    break;
                }
                GM_ConfigMotionControl(&work->body.head, &work->m, work->motion, work->a_joints, work->b_joints,
                                       &work->ctrl, work->rots);
            }
            if (bits & 4) {
                if (n < 7) {
                    break;
                }
                act->height = work->ctrl.pos.vy - m->data[6];
            } else {
                act->height = work->ctrl.floor;
            }
            if (bits & 1) {
                snake_status_clear(2);
                snake_crawlspace_off(work);
            }
            if (bits & 0x10) {
                work->ctrl.skip |= 2;
            }
            act->fC = 1;
            snake_set_state(work, snake_state_script_act);
            snake_status_set(4);
            snake_flags_set(work, 0x8000000);
            break;
        case 28923:
            if (snake_flags_test(work, 0x8000000)) {
                break;
            }
            work->act.a4 = -1;
            work->act.pos.vx = m->data[1];
            work->act.pos.vy = m->data[2];
            work->act.pos.vz = m->data[3];
            work->act.pos.pad = m->data[4];
            work->act.flags = 0;
            p = &work->act;
            if (m->n >= 6) {
                work->act.flags = m->data[5];
            }
            if (snake_is_dead() && !(work->act.flags & 0x400)) {
                snake_status_clear(4);
                m->n = 0;
                printf("run move cancel\n");
                break;
            }
            if (m->n >= 7) {
                p->a4 = m->data[6];
            }
            if (p->flags & 4) {
                work->ctrl.skip |= 2;
            }
            p->fC = 0;
            snake_set_state(work, snake_state_script_walk);
            snake_flags_set(work, 0x8000000);
            m->n = 0;
            break;
        case 12856:
            if (snake_flags_test(work, 0x8000000)) {
                break;
            }
            if (snake_status_test(2)) {
                snake_status_clear(4);
                m->n = 0;
                break;
            }
            work->act.height = 0;
            work->act.a4 = -1;
            work->act.state = work->state;
            work->act.a6 = m->data[1];
            work->act.flags = 0;
            p = &work->act;
            if (m->n >= 3) {
                work->act.a4 = m->data[2];
            }
            if (m->n >= 4) {
                work->act.flags = m->data[3];
            }
            if (snake_is_dead() && !(work->act.flags & 0x400)) {
                snake_status_clear(4);
                m->n = 0;
                printf("force stance cancel\n");
                break;
            }
            if (p->flags & 4) {
                work->ctrl.skip |= 2;
            }
            snake_set_state(work, snake_state_script_stance);
            snake_flags_set(work, 0x8000000);
            m->n = 0;
            p->fC = 0;
            break;
        case 24203:
            snake_flags_set(work, 0x40000);
            m->n = 0;
            break;
        case 0x9A1F:
            snake_flags_clear(work, 0x40000);
            m->n = 0;
            break;
        case 12835:
            GV_DestroyActor(&work->head);
            m->n = 0;
            break;
        case 9600:
            snake_status_clear(0x20000000);
            m->n = 0;
            break;
        case 0xAF6A:
            snake_status_set(0x20000000);
            m->n = 0;
            break;
        case 0x8012:
            tabako_smoke = m->data[1];
            m->n = 0;
            break;
        case 25270:
            work->ctrl.pos.vx = m->data[1];
            work->ctrl.pos.vy = m->data[2];
            work->ctrl.pos.vz = m->data[3];
            work->ctrl.step = zero_vector;
            snake_floor_heights(work->ctrl.map->hzd, &work->ctrl.pos, heights);
            work->ctrl.floor = heights[0];
            work->ctrl.ceiling = heights[1];
            m->n = 0;
            break;
        case 16018:
            if (m->data[1] == 3662) {
                snake_flags_set(work, 0x4000000);
            } else {
                snake_flags_clear(work, 0x4000000);
            }
            m->n = 0;
            break;
        case 0xFFFF:
            // The original's tests need one more case above 0xBE0A, done as the default is; its value is not
            // in the executable.
            m->n = 0;
            break;
        default:
            m->n = 0;
            break;
        }
        if (m->n) {
            *keep++ = *m;
            kept++;
        }
    }
    work->n_messages = kept;
}
