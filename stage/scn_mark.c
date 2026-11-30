// Marks over the player's head (part 6): each frame the messages to the actor's name are looked through for seven
// mark names ("B_MARK" to "HEART_MARK"), and the last found shown over the head by mark.c.
#include "sdk.h"
#include "actor.h"
#include "dg.h"
#include "object.h"
#include "message.h"
#include "util.h"
#include "mark.h"

typedef struct {
    actor head;
    int map;
    int name;
    char unknown_28[0x38 - 0x28];
    int unknown_38;
    int unknown_3C;
} scn_mark_work;

extern int GM_CurrentMap;
extern int map_shown;
extern gm_object *player_object;
// In each stage's data:
extern unsigned char scn_mark_b[];      // "B_MARK"
extern unsigned char scn_mark_q[];      // "Q_MARK"
extern unsigned char scn_mark_by[];     // "BY_MARK"
extern unsigned char scn_mark_qy[];     // "QY_MARK"
extern unsigned char scn_mark_bw[];     // "BW_MARK"
extern unsigned char scn_mark_qw[];     // "QW_MARK"
extern unsigned char scn_mark_heart[];  // "HEART_MARK"
extern char scn_mark_file[];            // "scn_mark.c"

// Which of the n codes the messages to name brought last, or -1.
int scn_mark_message_which(unsigned short name, int n, unsigned short *codes)
{
    message *msg;
    int count;
    int found;
    int code;
    int i;

    count = message_receive(name, &msg);
    found = -1;
    for (; count > 0; count--, msg++) {
        code = msg->data[0];
        for (i = 0; i < n; i++) {
            if (code == codes[i]) {
                found = i;
            }
        }
    }
    return found;
}

void scn_mark_act(scn_mark_work *work)
{
    unsigned short codes[7];
    int n;

    GM_CurrentMap = map_shown;
    codes[0] = name_code(scn_mark_b);
    codes[1] = name_code(scn_mark_q);
    codes[2] = name_code(scn_mark_by);
    codes[3] = name_code(scn_mark_qy);
    codes[4] = name_code(scn_mark_bw);
    codes[5] = name_code(scn_mark_qw);
    codes[6] = name_code(scn_mark_heart);
    n = scn_mark_message_which(work->name, 7, codes);
    if (n != -1) {
        mark_show(&player_object->objs->parts[6].world, n % 7);
    }
}

int scn_mark_init(scn_mark_work *work, int map, int name)
{
    work->map = map;
    work->name = name;
    work->unknown_38 = 0;
    return 0;
}

void scn_mark_die(scn_mark_work *work)
{
}

void *scn_mark_new(int name, int map)
{
    scn_mark_work *work;

    work = actor_new(4, sizeof(scn_mark_work));
    if (work) {
        actor_set_routines(&work->head, (actor_routine)scn_mark_act, (actor_routine)scn_mark_die, scn_mark_file);
        if (scn_mark_init(work, map, name) < 0) {
            GV_DestroyActor(&work->head);
            return 0;
        }
    }
    return work;
}
