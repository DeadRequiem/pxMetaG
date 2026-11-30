// A queue of up to six voices played one after another by VoxStream, for the stage's own code: each frame the next
// begins once none plays; one that plays past 5400 frames is stopped; flags say what ended and what began.
#include "sdk.h"
#include "strctrl.h"
#include "voxqueue.h"

// In each stage's data:
extern unsigned char voxqueue_count;    // voices in the list
extern int voxqueue_status;             // strctrl_status() last frame
extern int voxqueue_code;               // the voice playing, -1 none
extern int voxqueue_ended;              // the voice that ended last, -1 once taken
extern unsigned char voxqueue_end_now;  // 1 on the frame a voice ends
extern unsigned char voxqueue_start_now;    // 1 on the frame a voice begins
extern int voxqueue_play_frames;        // frames the voice has been playing (status 2), -1 none
extern int voxqueue_frames;             // frames since it began, -1 none
extern int voxqueue_later_code;         // added when later_time runs out
extern int voxqueue_later_time;
extern int voxqueue_list[6];            // [0] the voice playing or next
extern char voxqueue_timeout_text[];    // "timeout %d\n"

void voxqueue_reset(void)
{
    voxqueue_count = 0;
    voxqueue_status = -1;
    voxqueue_code = -1;
    voxqueue_ended = -1;
    voxqueue_end_now = 0;
    voxqueue_start_now = 0;
    voxqueue_play_frames = -1;
    voxqueue_frames = -1;
    voxqueue_later_time = 0;
    voxqueue_later_code = 0;
    if (strctrl_status() != -1) {
        GM_StreamPlayStop();
    }
}

// 0, or -1 with the list full.
int voxqueue_add(int code)
{
    if (voxqueue_count == 6) {
        return -1;
    }
    voxqueue_list[voxqueue_count] = code;
    voxqueue_count++;
    return 0;
}

void voxqueue_add_later(int code, int time)
{
    voxqueue_later_code = code;
    voxqueue_later_time = time;
}

void voxqueue_act(void)
{
    int last;
    int status;
    int stop;
    int i;

    if (voxqueue_later_time != 0) {
        voxqueue_later_time--;
        if (voxqueue_later_time <= 0) {
            voxqueue_add(voxqueue_later_code);
            voxqueue_later_time = 0;
        }
    }
    last = voxqueue_status;
    status = strctrl_status();
    voxqueue_status = status;
    voxqueue_end_now = 0;
    voxqueue_start_now = 0;
    if (voxqueue_play_frames >= 0 && voxqueue_count != 0 && last != -1) {
        if (last == 2) {
            voxqueue_play_frames++;
        }
        voxqueue_frames++;
        if (voxqueue_frames > 5400) {
            stop = 1;
            printf(voxqueue_timeout_text, voxqueue_code);
            GM_StreamPlayStop();
        } else {
            stop = 0;
        }
        if (status == -1 || stop == 1) {
            voxqueue_code = -1;
            voxqueue_end_now = 1;
            voxqueue_ended = voxqueue_list[0];
            for (i = 0; i < 5; i++) {
                voxqueue_list[i] = voxqueue_list[i + 1];
            }
            voxqueue_frames = -1;
            voxqueue_play_frames = -1;
            voxqueue_count--;
        }
    }
    if (status == -1 && voxqueue_count != 0) {
        voxqueue_frames = 0;
        voxqueue_play_frames = 0;
        voxqueue_start_now = 1;
        voxqueue_code = voxqueue_list[0];
        VoxStream(voxqueue_list[0], 0);
    }
}

int voxqueue_get_code(void)
{
    return voxqueue_code;
}

int voxqueue_ended_now(void)
{
    return voxqueue_end_now;
}

int voxqueue_started_now(void)
{
    return voxqueue_start_now;
}

int voxqueue_playing(void)
{
    return voxqueue_play_frames > 0;
}

// 1 on the first frame code is heard.
int voxqueue_just_heard(int code)
{
    if (voxqueue_code == code && voxqueue_play_frames == 1) {
        return 1;
    }
    return 0;
}

// 1 on the frame code ended, once.
int voxqueue_take_end(int code)
{
    if (voxqueue_end_now == 1 && voxqueue_ended == code) {
        voxqueue_ended = -1;
        return 1;
    }
    return 0;
}

int voxqueue_get_status(void)
{
    return voxqueue_status;
}
