// The stage's sound: its two pieces of music (normal and alert), changed by the alert phase each frame,
// the script's sound command, and the floors' and walls' surface sounds.

#include "sdk.h"
#include "gamed.h"
#include "gcl.h"
#include "sound.h"
#include "stagesnd.h"
#include "strctrl.h"


extern int GM_GameStatus;               // gamed.c's
extern int gamed_alert_phase;           // gamed.c's
extern int gamed_alert_timer;           // gamed.c's
extern int over_vox;                    // over.c's: the game over's voice

// The second argument of the system callback 2 for each alert phase.
unsigned char stagesnd_alert_args[] = { 0, 0, 1, 2 };

int stagesnd_flags;                     // 1 the script chose the music; 2 set by the c option (see stagesnd_command)
int stagesnd_music[2];                  // the stage's music codes, normal and alert
short stagesnd_request;                 // the alert phase asked for this frame, -1 none

// The sound effects of the surfaces: three for each of four kinds of surface.
unsigned char stagesnd_surface[4][3];

// Plays a piece of music (0 stops it).
void stagesnd_play(int code)
{
    if (!code) {
        sound_send(0x1FFFFFF, 0);
    } else {
        sound_send(code | 0x1000000, 0);
    }
}

// The script's music (0 hands it back to the alert phase).
void stagesnd_set_music(int code)
{
    if (!code) {
        stagesnd_flags &= ~1;
    } else {
        stagesnd_play(code);
        stagesnd_flags |= 1;
    }
}

// One sound of each kind of surface from the script's values (the first kind's last, if given).
void stagesnd_read_surface(int which)
{
    int i;

    for (i = 1; i < 4; i++) {
        stagesnd_surface[i][which] = parse_next_int();
    }
    if (parse_next()) {
        stagesnd_surface[0][which] = parse_next_int();
    }
}

// A surface's sound effect: its kind from the code's bits 8 and 9.
int stagesnd_surface_se(int code, int which)
{
    return stagesnd_surface[(code >> 8) & 3][which];
}

// The stage's music again, normal or alert by the phase, unless the script chose it.
void stagesnd_resume(void)
{
    int i;

    if (!stagesnd_flags) {
        i = gamed_alert_phase != 0;
        stagesnd_play(stagesnd_music[i]);
    }
}

// A voice, with the f option's flags if given.
static __inline__ void stagesnd_voice(int n)
{
    int f;

    f = 0;
    if (GCL_GetOption('f')) {
        f = parse_next_int() | 0x80000000;
    }
    VoxStream(n, f);
}

// The script's sound command: b the two pieces of music, s music, c and x sound codes, e, v a voice (f its
// flags), g, k r l the surfaces' sounds, n the stage's music again.
// c sends code | 0x1FFFF00 but tests code itself: given only the low byte, flag 2 is never cleared.
void stagesnd_command(void)
{
    int code, a, b, x;

    if (GCL_GetOption('b')) {
        stagesnd_music[0] = parse_next_int();
        stagesnd_music[1] = parse_next_int();
        stagesnd_flags &= ~1;
    }
    if (GCL_GetOption('s')) {
        stagesnd_play(parse_next_int());
        stagesnd_flags |= 1;
    }
    if (GCL_GetOption('c')) {
        code = parse_next_int();
        sound_send(code | 0x1FFFF00, 0);
        if (code == 0x1FFFF01 || (unsigned)(code - 0x1FFFF03) < 3) {
            stagesnd_flags &= ~2;
        } else {
            stagesnd_flags |= 2;
        }
    }
    if (GCL_GetOption('x')) {
        x = parse_next_int();
        if ((unsigned)(x - 0x1FFFF0A) < 4) {
            stagesnd_flags |= 1;
        }
        sound_send(x, 0);
    }
    if (GCL_GetOption('e')) {
        a = parse_next_int();
        b = parse_next_int();
        sound_play_with(a, b, parse_next_int());
    }
    if (GCL_GetOption('v')) {
        stagesnd_voice(parse_next_int());
    }
    if (GCL_GetOption('g')) {
        over_vox = parse_next_int();
    }
    if (GCL_GetOption('k')) {
        stagesnd_read_surface(0);
    }
    if (GCL_GetOption('r')) {
        stagesnd_read_surface(1);
    }
    if (GCL_GetOption('l')) {
        stagesnd_read_surface(2);
    }
    if (GCL_GetOption('n')) {
        stagesnd_resume();
    }
}

// For a new stage: no music, the surfaces' first sounds.
void stagesnd_init(void)
{
    int i;

    stagesnd_surface[0][0] = 55;
    stagesnd_flags = 0;
    stagesnd_music[0] = 0;
    stagesnd_music[1] = 0;
    stagesnd_surface[0][1] = 39;
    for (i = 0; i < 4; i++) {
        stagesnd_surface[i][2] = 40;
    }
}

// Each frame: the music follows the alert phase asked for (0 normal, 2 and 3 the alert's), unless the script
// chose it.
void stagesnd_update(void)
{
    int req, phase;

    if (GM_GameStatus & 0x4000000) {
        return;
    }
    req = stagesnd_request;
    if (req >= 0) {
        phase = gamed_alert_phase;
        if (req != phase) {
            if (!stagesnd_flags) {
                switch (req) {
                case 3:
                    if (!phase) {
                        sound_play_with(0, 63, 42);
                        sound_send(0x1FFFF0B, 0);
                        stagesnd_play(stagesnd_music[1]);
                    } else if (phase == 2) {
                        sound_send(0x1FFFF03, 0);
                    }
                    break;
                case 2:
                    sound_send(0x1FFFF10, 0);
                    break;
                case 0:
                    stagesnd_play(stagesnd_music[0]);
                    break;
                }
            }
            gamed_alert_phase = stagesnd_request;
        }
    }
    if (gamed_alert_phase == 2 && !stagesnd_flags && gamed_alert_timer == 60) {
        sound_send(0x1FFFF08, 0);
    }
    stagesnd_request = -1;
}

// Asks for an alert phase, if higher than this frame's.
void stagesnd_alert(int phase)
{
    if (stagesnd_request < phase) {
        stagesnd_request = phase;
        GM_CallSystemCallbackProc(2, stagesnd_alert_args[phase]);
    }
}

void stagesnd_clear_request(void)
{
    stagesnd_request = -1;
}

void stagesnd_alert_none(void)
{
    GM_CallSystemCallbackProc(2, 0);
}
