// Sound effects placed in the world: a pan and volume from the distance and direction to the player, or to
// the eye while the view is not the player's; and the codes to the sound system.
#include "sdk.h"
#include "camera.h"
#include "chanl.h"
#include "util.h"
#include "sound.h"

extern int GM_GameStatus;               // gamed.c's
extern SVECTOR gamed_player_pos;        // gamed.c's: the player's position

void sd_set_cli(int code, int b);

static inline void sound_out(int pan, int vol, int se, int mask)
{
    int code;

    if (!(GM_GameStatus & mask)) {
        pan &= 0xFF;
        vol &= 0xFF;
        if (vol > 63) {
            vol = 63;
        }
        code = se & 0xFF;
        sd_set_cli(pan << 16 | vol << 8 | code, 0);
    }
}

void sound_eye(SVECTOR *pos, int *dir)
{
    pos->vx = chanl_channels[1].eye.t[0];
    pos->vy = chanl_channels[1].eye.t[1];
    pos->vz = chanl_channels[1].eye.t[2];
    *dir = ratan2(chanl_channels[1].eye.m[0][2], chanl_channels[1].eye.m[2][2]);
}

int sound_pan(int angle, int n)
{
    int pan;

    pan = rcos(angle & 0xFFF) * n / 4096;
    if (pan < 0) {
        pan += 255;
    }
    return pan;
}

int sound_from_player(SVECTOR *pos, int less, sound_level *out)
{
    SVECTOR diff;
    int d, vol, angle;

    d = vec_distance(&gamed_player_pos, pos) - less;
    if (d < 0) {
        d = 0;
    }
    if (d < 1000) {
        vol = 63;
    } else if (d < 7300) {
        vol = 63 - (d - 1000) / 100;
    } else {
        d = 7300;
        vol = 0;
    }
    vec_sub(pos, &gamed_player_pos, &diff);
    angle = vec_dir(&diff) + 1024;
    out->pan = sound_pan(angle - camera_final.v.rot.vy, d * 31 / 7300);
    out->vol = vol;
    return (vol > 0) - 1;
}

int sound_from_eye(SVECTOR *pos, int less, sound_level *out)
{
    SVECTOR diff;
    SVECTOR eye;
    int dir;
    int d, vol, angle;

    sound_eye(&eye, &dir);
    d = vec_distance(&eye, pos) - less;
    if (d < 0) {
        d = 0;
    }
    if (d < 9500) {
        vol = 63 - d / 150;
    } else {
        d = 9500;
        vol = 0;
    }
    d *= 4;
    if (d > 9500) {
        d = 9500;
    }
    vec_sub(pos, &eye, &diff);
    angle = vec_dir(&diff) + 1024;
    out->pan = sound_pan(angle - dir, d * 31 / 9500);
    out->vol = vol;
    return (vol > 0) - 1;
}

int sound_wide_from_player(SVECTOR *pos, int less, sound_level *out)
{
    SVECTOR diff;
    int d, vol, angle;

    d = vec_distance(&gamed_player_pos, pos) - less;
    if (d < 0) {
        d = 0;
    }
    if (d < 3000) {
        vol = 63;
    } else if (d < 7700) {
        vol = 63 - (d - 3000) / 200;
    } else {
        d = 7700;
        vol = 39;
    }
    vec_sub(pos, &gamed_player_pos, &diff);
    angle = vec_dir(&diff) + 1024;
    out->pan = sound_pan(angle - camera_final.v.rot.vy, d * 31 / 7700);
    out->vol = vol;
    return (vol > 0) - 1;
}

int sound_wide_from_eye(SVECTOR *pos, int less, sound_level *out)
{
    SVECTOR diff;
    SVECTOR eye;
    int dir;
    int d, vol, angle;

    sound_eye(&eye, &dir);
    d = vec_distance(&eye, pos) - less;
    if (d < 0) {
        d = 0;
    }
    if (d < 2000) {
        vol = 63;
    } else if (d < 9050) {
        vol = 63 - (d - 2000) / 300;
    } else {
        d = 9050;
        vol = 39;
    }
    d *= 4;
    if (d > 9050) {
        d = 9050;
    }
    vec_sub(pos, &eye, &diff);
    angle = vec_dir(&diff) + 1024;
    out->pan = sound_pan(angle - dir, d * 31 / 9050);
    out->vol = vol;
    return (vol > 0) - 1;
}

// From the player while the view is the player's: GM_GameStatus without 0x10 (a trap's camera) or 0x40 (a stage
// camera's), and camera mode 0.
int sound_measure_less(sound_level *out, SVECTOR *pos, int less)
{
    if (!(GM_GameStatus & 0x50) && camera_cam.mode == 0) {
        if (sound_from_player(pos, less, out) < 0) {
            return -1;
        }
    } else if (sound_from_eye(pos, less, out) < 0) {
        return -1;
    }
    return 0;
}

int sound_measure(sound_level *out, SVECTOR *pos)
{
    if (!(GM_GameStatus & 0x50) && camera_cam.mode == 0) {
        if (sound_from_player(pos, 0, out) < 0) {
            return -1;
        }
    } else if (sound_from_eye(pos, 0, out) < 0) {
        return -1;
    }
    return 0;
}

int sound_measure_wide(sound_level *out, SVECTOR *pos)
{
    if (!(GM_GameStatus & 0x50) && camera_cam.mode == 0) {
        if (sound_wide_from_player(pos, 0, out) < 0) {
            return -1;
        }
    } else if (sound_wide_from_eye(pos, 0, out) < 0) {
        return -1;
    }
    return 0;
}

int sound_measure_eye_only(sound_level *out, SVECTOR *pos)
{
    if (!(GM_GameStatus & 0x50) && camera_cam.mode == 0) {
        return -1;
    }
    if (sound_from_eye(pos, 0, out) < 0) {
        return -1;
    }
    return 0;
}

int sound_measure_eye(sound_level *out, SVECTOR *pos)
{
    if (sound_from_eye(pos, 0, out) < 0) {
        return -1;
    }
    return 0;
}

void sound_play_at(SVECTOR *pos, int se)
{
    sound_level lv;

    if (pos) {
        if (se == 41) {
            if (sound_measure_wide(&lv, pos) < 0) {
                return;
            }
        } else if (se >= 160 && se < 168) {
            if (sound_measure_eye_only(&lv, pos) < 0) {
                return;
            }
        } else if (se == 29) {
            if (sound_measure_eye(&lv, pos) < 0) {
                return;
            }
        } else if (sound_measure(&lv, pos) < 0) {
            return;
        }
    } else {
        lv.vol = 63;
        lv.pan = 0;
    }
    sound_out(lv.pan, lv.vol, se, 0x84000000);
}

void sound_play_with(int pan, int vol, int se)
{
    sound_out(pan, vol, se, 0x84000000);
}

void sound_play_kind(SVECTOR *pos, int se, int kind)
{
    sound_level lv;

    if (pos) {
        switch (kind) {
        case 1:
            if (sound_measure_wide(&lv, pos) < 0) {
                return;
            }
            break;
        case 2:
            if (sound_measure_eye_only(&lv, pos) < 0) {
                return;
            }
            break;
        case 3:
            if (sound_measure_eye(&lv, pos) < 0) {
                return;
            }
            break;
        case 0:
            if (sound_measure(&lv, pos) < 0) {
                return;
            }
            break;
        }
    } else {
        lv.vol = 63;
        lv.pan = 0;
    }
    sound_out(lv.pan, lv.vol, se, 0x84000000);
}

void sound_play_with2(int pan, int vol, int se)
{
    sound_out(pan, vol, se, 0x80000000);
}

void sound_play_at_vol(SVECTOR *pos, int se, int vol)
{
    sound_level lv;

    sound_measure(&lv, pos);
    sound_out(lv.pan, vol, se, 0x84000000);
}

void sound_play_less(SVECTOR *pos, int se, int less)
{
    sound_level lv;

    if (sound_measure_less(&lv, pos, less) < 0) {
        return;
    }
    sound_out(lv.pan, lv.vol, se, 0x84000000);
}

void sound_send(int code, int b)
{
    sd_set_cli(code, b);
}
