// The game's daemon: an actor that runs each stage's script, then each frame watches the CD, the play time,
// pause and the soft reset; and the game's state set up and cleared between stages.
#include "sdk.h"
#include "actor.h"
#include "cache.h"
#include "camera.h"
#include "card.h"
#include "control.h"
#include "dg.h"
#include "dgd.h"
#include "display.h"
#include "error.h"
#include "fs.h"
#include "gameloader.h"
#include "gamescript.h"
#include "gcl.h"
#include "gmarea.h"
#include "gmchara.h"
#include "gvd.h"
#include "homing.h"
#include "map.h"
#include "menuman.h"
#include "over.h"
#include "pad.h"
#include "palette.h"
#include "resident.h"
#include "sound.h"
#include "stagesnd.h"
#include "strctrl.h"
#include "target.h"
#include "text.h"
#include "trapcmd.h"
#include "mts_new.h"

int func_8008ECF0(int pad);             // the buttons held on pad n
int func_8008EF50(int pad);
void func_8008EE9C(int pad, int on);
void func_8008EEE8(int pad, int level);
void func_8004BD24(void);
void func_8004BD48(char *p);
extern int gv_frame_time;               // gvd.c's
extern int cdstage_resident;            // cdstage.c's
extern int cdstage_stage_size;
extern int D_800C1760;
extern int str_status;
extern int D_800C1910;
extern int D_800C19D8;
extern int D_800C19CC;
extern char *disc_exe_names[];          // startup.c's
extern short D_800AE192;                // gamed_player_pos's other two halfwords (docs/open-items.md)
extern short D_800AE194;

typedef struct {
    actor head;
    int state;                          // 0 the stage's script is to run, 1 it has
    int timer;                          // frames before the stage ends, after a request
} gamed_work;

int GM_GameStatus = 0;
int gamed_stage_request = 0;            // 0x80 the display held, 0x40 not loaded again, 0x20 run the proc in the high half, 0x10 save first; low 4 the loader's mode
int D_800ADB4C = 0;
int D_800ADB50 = 0;
int D_800ADB54 = 0;
int D_800ADB58 = 0;
short D_800ADB5C = 0;
short D_800ADB5E = -1;
int D_800ADB60 = 0;
int D_800ADB64 = 0;
int D_800ADB68 = 0;
int gamed_no_reset = 0;                 // while set, no soft reset

char *gamed_pause_text;                 // gamescript.c defines it too: both reach it through $gp (docs/open-items.md)
pad_state *GM_CurrentPadData;           // over.c defines it too: both reach it through $gp (docs/open-items.md)
int gamed_reset_count;                  // frames the reset buttons must still be held
short D_800AE158;
int D_800AE15C;
int D_800AE160;
int D_800AE164;
int gamed_play_ticks;                   // the play time, in vertical blanks
short D_800AE16C;
int D_800AE170;
control *gamed_player_control;          // the player's control (snake.c's maker sets it)
int gamed_alert_phase;
short gamed_player_pos;                 // the player's position, as an SVECTOR elsewhere: its first halfword here
int D_800AE198;
int gamed_shake_level;
int D_800AE1A8;
short D_800AE1AC;
int gamed_shake_frames;
short D_800AE1B4;
int gamed_load_state;
int gamed_motor_on;                     // the small motor's request this frame (vibrate.c adds to it)
int gamed_flags;                        // a second word of status bits
int gamed_motor_level;                  // the big motor's level this frame

char gamed_exe_path[32];
gamed_work gamed_actor;
dg_texture gamed_read_icon;             // its id the frame shown
unsigned short gamed_callbacks[6];      // procedures for the system's callbacks

void func_8002BF38(void)
{
    var_link[15] = var_link[14] = -1;
}

void gamed_clear_state(void)
{
    int i;

    D_800AE170 = -1;
    GM_GameStatus = 0;
    D_800ADB4C = 0;
    gamed_flags = 0;
    gamed_shake_level = 0;
    gamed_shake_frames = 0;
    D_800AE15C = 0;
    D_800AE198 = 0;
    D_800AE160 = 0;
    gamed_alert_phase = 0;
    D_800AE158 = 0;
    D_800AE16C = 0;
    D_800AE1AC = 0;
    D_800AE1A8 = 0;
    D_800AE164 = 0;
    D_800AE1B4 = 1024;
    gamed_pause_text = 0;
    var_link[64] = 0;
    gamed_player_pos = var_link[8];
    D_800AE192 = var_link[9];
    D_800AE194 = var_link[10];
    for (i = 5; i >= 0; i--) {
        gamed_callbacks[i] = 0;
    }
}

// Each frame the game is not paused.
void func_8002BFF8(void)
{
    int n;

    n = gamed_shake_frames;
    if (n > 0) {
        n--;
    }
    if (n == 0) {
        gamed_shake_level = 0;
    }
    gamed_shake_frames = n;
    D_800AE198 = D_800AE160;
    D_800AE160 = 0;
}

void gamed_reset_systems(void)
{
    menuman_reset();
    gv_init_message_pad();
    dgd_reset();
    GCL_ResetSystem();
}

void gamed_reset_stage(void)
{
    dgd_reset_textures();
    gv_reset_memory();
    GM_ResetChara();
}

// The stage of the area in use, or "init".
void gamed_load_stage(void)
{
    char *name;

    name = "init";
    if (var_link[6]) {
        name = GM_GetArea(var_link[6]);
    }
    if (!name) {
        assertion_failed("gamed.c", 371);
    }
    LoadReq(name);
}

void gamed_unpause(void)
{
    actor_pause_mask &= ~2;
    sound_send(0x1FFFF02, 0);
    func_8004BD24();
    GM_GameStatus &= ~0x80;
}

void gamed_pause(void)
{
    char *p;

    p = "";
    actor_pause_mask |= 2;
    sound_send(0x1FFFF01, 0);
    if (gamed_pause_text) {
        p = gamed_pause_text;
    }
    func_8004BD48(p);
}

// Unless something else holds the actors.
void gamed_toggle_pause(void)
{
    if (!(actor_pause_mask & ~2)) {
        if (!(actor_pause_mask & 2)) {
            gamed_pause();
        } else {
            gamed_unpause();
        }
    }
}

void gamed_init_stage(gamed_work *w)
{
    camera_reset();
    control_list_init();
    target_init();
    homing_clear();
    cmd_reset_traps();
    gamed_clear_state();
    stagesnd_clear_request();
}

void GM_InitReadError(void)
{
    gamed_read_icon = *text_get(0xA0BE);
    gamed_read_icon.id = 0;
}

// The read-error icon, six frames, at the top right.
void DrawReadError(void)
{
    DR_TPAGE tp;
    SPRT sprt;
    TILE tile;
    int frame;

    frame = gamed_read_icon.id;
    gamed_read_icon.id = (frame + 1) % 6;
    frame *= 16;
    display_set_drawenv();
    setlen(&tp, 1);
    tp.code[0] = 0xE1000600 | (gamed_read_icon.tpage & 0x9FF);
    DrawPrim(&tp);
    setlen(&tile, 3);
    *(long *)&tile.r0 = 0;
    tile.code = 0x60;
    tile.x0 = 287;
    tile.y0 = 15;
    tile.w = tile.h = 18;
    DrawPrim(&tile);
    *(long *)&sprt.r0 = 0x80808080;
    setlen(&sprt, 4);
    sprt.code = 0x64;
    sprt.x0 = 288;
    sprt.y0 = sprt.h = sprt.w = 16;
    sprt.u0 = gamed_read_icon.u + frame;
    sprt.v0 = gamed_read_icon.v;
    sprt.clut = gamed_read_icon.clut;
    DrawPrim(&sprt);
}

// Each frame: the pads' motors, the read-error icon while the CD has trouble, the play time; first the stage's
// script, then the stage's end on a request, pause, and the soft reset (Start, Select and the four shoulders, 90 frames).
void gamed_act(gamed_work *w)
{
    int buttons, state, req, r, s, k, v;

    char keys[24];
    int i;

    buttons = func_8008ECF0(1);
    if (func_8008EF50(1) == 1) {
        var_link[2] &= ~0x400;
    } else {
        var_link[2] |= 0x400;
    }
    if (!(var_link[2] & 0x2400)) {
        if (gamed_motor_on) {
            func_8008EE9C(1, 10);
        } else {
            func_8008EE9C(1, 0);
        }
        v = gamed_motor_level;
        if (v >= 256) {
            v = 255;
        }
        func_8008EEE8(1, v);
    }
    gamed_motor_level = 0;
    gamed_motor_on = 0;
    if (actor_pause_mask & 8) {
        if (!D_800C1760 && CDBIOS_TaskState() != 3) {
            actor_pause_mask &= ~8;
        } else {
            DrawReadError();
        }
    } else if (D_800C1760 || CDBIOS_TaskState() == 3) {
        actor_pause_mask |= 8;
    }
    if (!(actor_pause_mask & 2)) {
        gamed_play_ticks += gv_frame_time;
        s = gamed_play_ticks / 60;
        var_link[91] = s / 3600;
        var_link[92] = s % 3600;
    }
    state = w->state;
    switch (state) {
    case 0:
        if (!gamed_load_state) {
            return;
        }
        gamed_load_state = 1;
        if (gamed_stage_request & 0x80) {
            display_hold = 0;
        }
        if (cdstage_resident) {
            cache_save_kept();
            text_save_resident();
        }
        map_init();
        camera_start();
        DG_StorePalette();
        stagesnd_init();
        if (gamed_stage_request & 0x10) {
            GCL_SaveVar();
        }
        printf("exec scenario\n");
        req = gamed_stage_request;
        gamed_stage_request = 0;
        if (req & 0x20) {
            GCL_ExecProc((unsigned int)req >> 16, 0);
        } else {
            GCL_ExecScript();
        }
        printf("end scenario\n");
        func_8003ACE0();
        stagesnd_alert_none();
        stagesnd_resume();
        w->state = 1;
        return;
    case 1:
        break;
    default:
        return;
    }
    if (w->timer <= 0) {
        if (D_800ADB4C) {
            if (D_800ADB4C > 0) {
                if (D_800ADB4C == 1) {
                    r = strctrl_status();
                    if (r == -1) {
                        if (over_new(1)) {
                            D_800ADB4C = r;
                        } else {
                            actor_kill_levels(4);
                        }
                    } else if (strctrl_status() == 1) {
                        GM_StreamPlayStop();
                    }
                } else {
                    D_800ADB4C--;
                }
            }
        } else {
            if (gamed_stage_request && !(actor_pause_mask & 2)) {
                if (gamed_stage_request & 0x80) {
                    display_hold = 0x7FFF0000;
                }
                actor_kill_levels(4);
                actor_pause_mask &= ~8;
                map_free_objs();
                GM_StreamPlayStop();
                w->timer = 3;
                GM_GameStatus |= 0x104A6000;
                return;
            }
            if (!actor_pause_mask) {
                stagesnd_update();
            }
            if (!(GM_GameStatus & 0xD8004020)) {
                if (!(actor_pause_mask & ~2) && (GM_CurrentPadData->press & 0x800)) {
                    gamed_toggle_pause();
                }
            } else if (actor_pause_mask & 2) {
                gamed_unpause();
            }
            map_update();
        }
        if ((buttons & 0x90F) == 0x90F && !gamed_no_reset) {
            if (--gamed_reset_count < 0) {
                sprintf(gamed_exe_path, "cdrom:\\MGS\\%s;1", disc_exe_names[fs_disc]);
                EnterCriticalSection();
                SetDispMask(0);
                PadStopCom();
                SpuInit();
                CdInit();
                SpuSetIRQ(0);
                func_8008DAD8();
                card_stop();
                ResetGraph(3);
                StopCallback();
                SetConf(16, 4, 0x801FFFF0); // as SYSTEM.CNF: EVENT, TCB, STACK
                ResetCallback();
                StopCallback();
                _96_remove();
                _96_init();
                for (;;) {
                    printf("load %s\n", gamed_exe_path);
                    LoadExec(gamed_exe_path, 0x801FFF00, 0);
                }
            }
        } else {
            gamed_reset_count = 90;
        }
        if (GM_GameStatus < 0 && (GM_CurrentPadData[2].press & 0x840)) { // [2]: the same pad unfiltered
            GM_StreamPlayStop();
        }
        if (func_8008ECF0(2) & 0x20) {
            SpuGetAllKeysStatus(keys);
            k = 0;
            for (i = 0; i < 24; i++) {
                k <<= 1;
                k |= keys[i] & 1;
            }
            printf("str_status %d irq %x %X %X\n", str_status, D_800C1910, D_800C19D8, D_800C19CC);
            printf("key %08X\n", k);
        }
    } else {
        actor_pause_mask &= ~8;
        if (--w->timer > 0) {
            goto end;
        }
        if (strctrl_status() == -1) {
            if (!(actor_pause_mask & 5)) {
                w->state = 0;
                w->timer = 0;
                GM_DieMap();
                gamed_reset_systems();
                gamed_init_stage(w);
                if (!(gamed_stage_request & 0x40)) {
                    gamed_reset_stage();
                    gamed_load_stage();
                }
                return;
            }
            if (gamed_stage_request & 0x80) {
                display_hold = 0;
            }
        }
        w->timer = state;
    }
end:
    if (!actor_pause_mask) {
        func_8002BFF8();
    }
}

void GM_SetSystemCallbackProc(int id, int proc)
{
    gamed_callbacks[id] = proc;
}

// Callback 4 also sends the player's event to the traps.
void GM_CallSystemCallbackProc(int id, int arg)
{
    script_args args;
    int value;
    control *c;
    int proc;

    if (id == 4) {
        c = gamed_player_control;
        if (c) {
            trap_check_flags(c->map->hzd, &c->event, 0x301);
        }
    }
    proc = gamed_callbacks[id];
    if (proc) {
        args.argc = 1;
        args.argv = &value;
        value = arg;
        GCL_ForceExecProc(proc, &args);
    }
}

// Restarts the stage without loading it again: its script (-1), or the procedure proc.
void gamed_request_restart(int proc)
{
    if (proc == -1) {
        gamed_stage_request = 0xC0;
    } else {
        gamed_stage_request = (proc << 16) | 0xE0;
    }
}

// From the last save: the same area restarts, another is loaded (mode 1).
void GM_ContinueStart(void)
{
    int n, area;

    GM_CallSystemCallbackProc(1, 0);
    n = var_link[87];
    area = var_link[6];
    GCL_RestoreVar();
    if (var_link[6] != area) {
        gamed_stage_request = 1;
    } else {
        gamed_request_restart(-1);
    }
    var_link[87] = n + 1;
    if (var_link[55] > 0 && var_link[55] < 10) {
        var_link[55] = 10;
    }
}

// Once: a 4-frame countdown in D_800ADB4C, system callback 0, status bits 0x86000.
void func_8002CCF0(void)
{
    if (!D_800ADB4C) {
        D_800ADB4C = 4;
        GM_CallSystemCallbackProc(0, 0);
        GM_GameStatus |= 0x86000;
    }
}

// The 'b' loader. cdstage_stage_size is never set, so it copies nothing: the stage's code arrives at stage_base itself.
int gamed_load_binary(void *data, int id)
{
    if ((char *)stage_base + cdstage_stage_size > resident_top) {
        printf("TOO LARGE STAGE BINARY!!\n");
        *(int *)1 = 0;
    }
    memcpy(stage_base, data, cdstage_stage_size);
    return 1;
}

void gamed_start(void)
{
    gamed_play_ticks = 0;
    D_800ADB4C = 0;
    gamed_stage_request = 0;
    gamed_load_state = 0;
    menuman_add();
    GM_InitArea();
    GM_InitChara();
    cmd_init();
    cache_set_loader('b', gamed_load_binary);
    func_8002BF38();
    actor_add(1, &gamed_actor.head, 0);
    actor_set_routines(&gamed_actor.head, (actor_routine)gamed_act, 0, "gamed.c");
    gamed_reset_systems();
    gamed_init_stage(&gamed_actor);
    gamed_reset_stage();
    GM_CurrentPadData = pads;
    var_link[4] = fs_disc + 1;
    resident_keep();
    gamed_actor.state = 0;
    gamed_actor.timer = 0;
    gamed_load_stage();
}
