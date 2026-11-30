// The controllers' driver, on libpad's direct mode: at each vertical blank (mts_vsync_cb) both ports' states and
// buffers are read into paddrv_pads, a DualShock's actuators are set up, and the vibration is driven. Buttons are
// kept as the pads give them (0 a button held); the readers turn them over.
#include "sdk.h"
#include "mts_new.h"
#include "paddrv.h"

extern unsigned char paddrv_align[2][6];       // each port's actuator alignment (PadSetActAlign)
extern unsigned char paddrv_buf[2][36];        // each port's receive buffer (PadInitDirect): [0] 0 when read, [1] type
extern unsigned char paddrv_act[2][8];         // each port's actuator data (PadSetAct)
extern int paddrv_state[2];                    // 1 found, 2 a pad without actuator alignment, 3 a DualShock set up

int paddrv_started = 0;
int paddrv_vib_time[2] = { 0, 0 };      // frames of vibration left, each port; negative for good
int paddrv_vib_on = 1;

// A DualShock's actuators placed by what each reports (PadInfoAct): one of function 1 and subfunction 1 with a byte of
// data takes data byte 1 (its level, paddrv_vib_level), one of subfunction 2 with none takes byte 0 (on or off).
void paddrv_set_align(int port)
{
    int i;
    int n;
    int a;
    int b;
    int c;
    int chan;

    chan = port << 4;
    n = PadInfoAct(chan, -1, 0);
    for (i = 0; i < 6; i++) {
        paddrv_align[port][i] = 0xFF;
    }
    for (i = n - 1; i >= 0; i--) {
        a = PadInfoAct(chan, i, 1);
        b = PadInfoAct(chan, i, 2);
        c = PadInfoAct(chan, i, 3);
        if (a == 1) {
            if (b == 1 && c == 1) {
                paddrv_align[port][1] = i;
            } else if (b == 2 && c == 0) {
                paddrv_align[port][0] = i;
            }
        }
    }
    PadSetActAlign(chan, paddrv_align[port]);
}

// Each port: the pad's kind (1 digital, 2 analog stick, 3 analog controller) from its type, its buttons and sticks; a
// DualShock newly found is set up first. While its vibration time runs the actuators are on.
void paddrv_vsync(void)
{
    int port;
    int st;
    int kind;

    for (port = 0; port < 2; port++) {
        st = PadGetState(port << 4);
        kind = 0;
        switch (st) {
        case 6:
            if (paddrv_state[port] == 1) {
                paddrv_act[port][0] = 0;
                paddrv_act[port][1] = 0;
                paddrv_set_align(port);
                paddrv_state[port] = 3;
                paddrv_pads[port].kind = 0;
                continue;
            }
            break;
        case 2:
            paddrv_state[port] = 2;
            break;
        case 1:
            paddrv_state[port] = 1;
        default:
            paddrv_pads[port].kind = kind;
            continue;
        }
        if (!paddrv_buf[port][0]) {
            switch (paddrv_buf[port][1] >> 4) {
            case 7:
                kind++;
            case 5:
                paddrv_pads[port].analog = *(int *)&paddrv_buf[port][4];
                kind++;
            case 4:
                kind++;
                paddrv_pads[port].buttons = paddrv_buf[port][2] << 8 | paddrv_buf[port][3];
                break;
            }
        }
        paddrv_pads[port].kind = kind;
        if (paddrv_vib_time[port]) {
            if (paddrv_state[port] == 2) {
                paddrv_act[port][0] = 64;
                paddrv_act[port][1] = 1;
            } else {
                paddrv_act[port][0] = 1;
            }
            if (paddrv_vib_time[port] > 0) {
                paddrv_vib_time[port]--;
            }
        } else if (paddrv_state[port] == 2) {
            paddrv_act[port][0] = 0;
            paddrv_act[port][1] = 0;
        } else {
            paddrv_act[port][0] = 0;
        }
    }
}

// Once; main_task's.
void paddrv_init(void)
{
    if (!paddrv_started) {
        PadInitDirect(paddrv_buf[0], paddrv_buf[1]);
        PadSetAct(0, paddrv_act[0], 8);
        PadSetAct(16, paddrv_act[1], 8);
        PadStartCom();
        paddrv_state[0] = paddrv_state[1] = 1;
        mts_set_vsync_cb(paddrv_vsync);
        paddrv_started = 1;
    }
}

void paddrv_stop(void)
{
    if (paddrv_started) {
        StopPAD();
        ChangeClearPAD(0);
        mts_set_vsync_cb(0);
        paddrv_started = 0;
    }
}

// Port n's pad (0: the first with a pad, the second when the first is a digital pad held still and the second is in
// use): port, kind, buttons held and sticks. 0, port -1, when there is none.
int paddrv_info_get(int n, paddrv_info *info)
{
    if (n == 0) {
        n = 1;
        if (paddrv_pads[0].kind <= 0) {
            n = 2;
        } else if (paddrv_pads[0].kind == 1) {
            if (paddrv_pads[0].buttons == 0xFFFF) {
                if (paddrv_pads[1].kind && paddrv_pads[1].buttons != 0xFFFF) {
                    n = 2;
                }
            }
        }
    }
    if (paddrv_pads[n - 1].kind > 0) {
        info->port = n;
        info->buttons = ~paddrv_pads[n - 1].buttons;
        if ((info->kind = paddrv_pads[n - 1].kind) >= 2) {
            info->analog = (paddrv_pads + n - 1)->analog;
        }
        return 1;
    }
    info->port = -1;
    return 0;
}

// The buttons held on port n (0 as paddrv_info_get).
int paddrv_buttons(int n)
{
    if (n == 0) {
        if (paddrv_pads[0].kind) {
            if (paddrv_pads[0].buttons == 0xFFFF && paddrv_pads[1].kind && paddrv_pads[1].buttons != 0xFFFF) {
                return (unsigned short)~paddrv_pads[1].buttons;
            }
            return (unsigned short)~paddrv_pads[0].buttons;
        }
        if (paddrv_pads[1].kind) {
            return (unsigned short)~paddrv_pads[1].buttons;
        }
        return 0;
    }
    if (paddrv_pads[n - 1].kind) {
        return (unsigned short)~paddrv_pads[n - 1].buttons;
    }
    return 0;
}

// Port 1's buttons held, and port 2's above them. n is not used (pad_read gives 0).
int paddrv_buttons_both(int n)
{
    int r;

    r = 0;
    if (paddrv_pads[0].kind) {
        r = (unsigned short)~paddrv_pads[0].buttons;
    }
    if (paddrv_pads[1].kind) {
        r |= ~paddrv_pads[1].buttons << 16;
    }
    return r;
}

// Port n's receive buffer (0: the first that reads).
unsigned char *paddrv_buffer(int n)
{
    if (n == 0) {
        n = paddrv_buf[0][0] == 0 ? 1 : 2;
    }
    return paddrv_buf[n - 1];
}

// Vibration on (1), off (0) or unchanged (negative), the actuators cleared; the old setting.
int paddrv_vib_enable(int on)
{
    int old;

    old = paddrv_vib_on;
    if (on >= 0) {
        paddrv_vib_on = on;
    }
    memset(paddrv_act, 0, 16);
    return old;
}

// Vibration for that many frames (negative for good).
void paddrv_vibrate(int n, int time)
{
    if (paddrv_vib_on) {
        if (n == 0) {
            n = paddrv_buf[0][0] == 0 ? 1 : 2;
        }
        paddrv_vib_time[n - 1] = time;
    }
}

// A DualShock's large motor's level.
void paddrv_vib_level(int n, int level)
{
    if (paddrv_vib_on) {
        if (n == 0) {
            n = paddrv_buf[0][0] == 0 ? 1 : 2;
        }
        if (paddrv_state[n - 1] == 3) {
            paddrv_act[n - 1][1] = level;
        }
    }
}

// 1 a DualShock set up; for a pad without alignment 2 in analog mode, 0 otherwise; -1 none.
int paddrv_vib_kind(int n)
{
    if (n == 0) {
        n = paddrv_buf[0][0] == 0 ? 1 : 2;
    }
    if (paddrv_state[n - 1] == 2) {
        return (paddrv_pads[n - 1].kind == 3) << 1;
    }
    if (paddrv_state[n - 1] == 3) {
        return 1;
    }
    return -1;
}
