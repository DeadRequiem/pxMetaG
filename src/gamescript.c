// The stage script's 24 commands (their codes are name_code's of their names), and the traps' table that
// the trap commands fill.
#include "sdk.h"
#include "cache.h"
#include "camera.h"
#include "chanl.h"
#include "control.h"
#include "error.h"
#include "gamed.h"
#include "gamescript.h"
#include "gcl.h"
#include "geom.h"
#include "gmarea.h"
#include "gmchara.h"
#include "item.h"
#include "light.h"
#include "map.h"
#include "menuman.h"
#include "message.h"
#include "pad.h"
#include "resident.h"
#include "stagesnd.h"
#include "strctrl.h"
#include "text.h"
#include "trapcmd.h"
#include "util.h"
#include "delay.h"

void func_800470B0(void);
void func_8005093C(void);
void func_8004BF78(int a, int b);
void func_8004BFA8(int a, int b);
void func_80044C60(int a, int b, int c);
void func_80044D90(int a);
void func_80044D60(void);
void func_80050960(int a, char *s);
void func_8004BE88(void);
void func_8004BD74(char *s, int b);
void func_8003B158(int a);
int func_8007BEA4(int flags, char *f);
int func_8007BE1C(int flags, int n);
void func_8004BDC4(void);

extern int GM_GameStatus;               // gamed.c's
extern int D_800AE164;
extern int D_800AE1A8;
extern int gamed_play_ticks;
extern int display_hold;
extern int GM_Photocode;
extern SVECTOR D_800AE1C8;
extern int D_800A1BBC;
extern short D_800A1BC8;
extern short D_800A1BCA;
extern short Nik_Blast;

int cmd_light(unsigned char *args);
int cmd_camera(unsigned char *args);
int cmd_map(unsigned char *args);
int cmd_mapdef(unsigned char *args);
int cmd_trap(unsigned char *args);
int cmd_ntrap(unsigned char *args);
int cmd_delay(unsigned char *args);
int cmd_mesg(unsigned char *args);
int cmd_chara(unsigned char *args, int x);
int cmd_start(unsigned char *args);
int cmd_load(unsigned char *args);
int cmd_radio(unsigned char *args);
int cmd_restart(unsigned char *args);
int cmd_varsave(unsigned char *args);
int cmd_system(unsigned char *args);
int cmd_demo(unsigned char *args);
int cmd_pad(unsigned char *args);
int cmd_sound(unsigned char *args);
int cmd_menu(unsigned char *args);
int cmd_rand(unsigned char *args);
int cmd_func(unsigned char *args);
int cmd_demodebug(unsigned char *args);
int cmd_print(unsigned char *args);
int cmd_jimaku(unsigned char *args);

script_command cmd_list[24] = {
    {0x22FF, cmd_mesg},                 // mesg
    {0xD4CB, cmd_trap},                 // trap
    {0x9906, (int (*)(unsigned char *))cmd_chara}, // chara
    {0xC091, cmd_map},                  // map
    {0x7D50, cmd_mapdef},               // mapdef
    {0xEEE9, cmd_camera},               // camera
    {0x306A, cmd_light},                // light
    {0x9A1F, cmd_start},                // start
    {0xC8BB, cmd_load},                 // load
    {0x24E1, cmd_radio},                // radio
    {0xE43C, cmd_restart},              // restart
    {0xA242, cmd_demo},                 // demo
    {0xDBAB, cmd_ntrap},                // ntrap
    {0x430D, cmd_delay},                // delay
    {0xCC85, cmd_pad},                  // pad
    {0x5C9E, cmd_varsave},              // varsave
    {0x4AD9, cmd_system},               // system
    {0x698D, cmd_sound},                // sound
    {0x226D, cmd_menu},                 // menu
    {0x925E, cmd_rand},                 // rand
    {0xE257, cmd_func},                 // func
    {0xA2BF, cmd_demodebug},            // demodebug
    {0xB96E, cmd_print},                // print
    {0xEC9D, cmd_jimaku},               // jimaku
};

script_table cmd_table = { 0, 24, cmd_list };

char cmd_system_options[6] = "gcawi";   // the system command's options, one per callback
int cmd_demo_proc = -1;                 // demodebug's p, run when the demo ends

char *gamed_pause_text;                 // gamed.c defines it too: both reach it through $gp (docs/open-items.md)
char cmd_saved_area[8];                 // the area's name, kept by load -r 0
int cmd_maps;                           // the maps of what follows (map -a)
int cmd_trap_count;
trap_entry cmd_traps[128];

int cmd_light(unsigned char *args)
{
    SVECTOR v;
    unsigned char *p;

    if ((p = GCL_GetOption('d'))) {
        parse_vector(p, (short *)&v);
        light_set_dir(v.vx, v.vy, v.vz);
    }
    if ((p = GCL_GetOption('c'))) {
        parse_vector(p, (short *)&v);
        light_set_color(v.vx, v.vy, v.vz);
    }
    if ((p = GCL_GetOption('a'))) {
        parse_vector(p, (short *)&v);
        light_set_ambient(v.vx, v.vy, v.vz);
    }
    return 0;
}

int cmd_camera(unsigned char *args)
{
    SVECTOR a, b;
    int e, p, n;
    char e2;
    camera_entry *c;

    e = GCL_GetOption('e') != 0;
    e2 = e;
    if (GCL_GetOption('b')) {
        parse_vector(parse_next(), (short *)&a);
        parse_vector(parse_next(), (short *)&b);
        camera_set_bounds(&a, &b, e);
    }
    if (GCL_GetOption('t')) {
        camera_set_default_len(parse_next_int());
    }
    if (GCL_GetOption('l')) {
        parse_vector(parse_next(), (short *)&a);
        parse_vector(parse_next(), (short *)&b);
        camera_set_bounds2(&a, &b, e2);
    }
    if (GCL_GetOption('r')) {
        parse_vector(parse_next(), (short *)&a);
        camera_set_default_rot(&a);
    }
    p = GCL_GetOption('p') != 0;
    if (GCL_GetOption('s')) {
        n = parse_next_int();
        if (n < 8) {
            printf("set camera %d\n", n);
            c = &camera_entries[n];
            c->type = parse_next_int();
            c->speed = parse_next_int();
            c->mode = parse_next_int();
            c->flags = p;
            parse_vector(parse_next(), (short *)&c->pos);
            parse_vector(parse_next(), (short *)&c->rot);
            if (parse_next()) {
                c->rot.pad = parse_next_int();
            } else {
                c->rot.pad = 0;
            }
            camera_set_entry_flags(n, c->rot.pad);
        }
    }
    if (GCL_GetOption('a')) {
        camera_cam.alert_from = parse_next_int();
    }
    if (GCL_GetOption('c')) {
        if (!parse_next_int()) {
            GM_GameStatus &= ~0x40;
        } else {
            GM_GameStatus |= 0x40;
        }
    }
    return 0;
}

int cmd_map(unsigned char *args)
{
    SVECTOR v;
    map_record *m;

    if (GCL_GetOption('d')) {
        if (!map_load_list()) {
            assertion_failed("script.c", 263);
        }
    }
    if (GCL_GetOption('s')) {
        map_set_list(1);
        if (GM_GameStatus >= 0) {
            display_hold = 4;
        }
    }
    if (GCL_GetOption('c')) {
        map_set_list(0);
        if (GM_GameStatus >= 0) {
            if (GCL_GetOption('u')) {
                display_hold = 4;
            } else {
                display_hold = 0;
            }
        }
    }
    if (GCL_GetOption('a')) {
        cmd_maps = 0;
        while (parse_next()) {
            m = map_find(parse_next_int());
            if (!m) {
                return -1;
            }
            cmd_maps |= m->bits;
        }
        if (!cmd_maps) {
            assertion_failed("script.c", 301);
        }
    }
    if (GCL_GetOption('p')) {
        while (parse_next()) {
            map_add(parse_next_int());
        }
    }
    if (GCL_GetOption('m')) {
        while (parse_next()) {
            map_del(parse_next_int());
        }
    }
    if (GCL_GetOption('b')) {
        parse_vector(parse_next(), (short *)&v);
        chanl_set_bg(v.vx, v.vy, v.vz);
    }
    return 0;
}

int cmd_mapdef(unsigned char *args)
{
    return map_def() ? 0 : -1;
}

// 0x14C9 in a field means any (0).
int cmd_trap(unsigned char *args)
{
    trap_entry *t;
    int n, type, value;

    if (cmd_trap_count >= 128) {
        printf("binds over\n");
        *(int *)1 = 0;
    }
    t = &cmd_traps[cmd_trap_count];
    n = parse_next_int();
    if (n == 0x14C9) {
        n = 0;
    }
    t->what = n;
    n = parse_next_int();
    if (n == 0x14C9) {
        n = 0;
    }
    t->name = n;
    n = parse_next_int();
    if (n == 0x14C9) {
        n = 0;
    }
    t->code = n;
    t->test = 0;
    t->flags = 0;
    GCL_GetNextValue(parse_next(), &type, &value);
    if (type != 64) {
        assertion_failed("script.c", 372);
    }
    t->proc = value;
    cmd_trap_count++;
    if (!cmd_maps) {
        assertion_failed("script.c", 386);
    }
    t->maps = cmd_maps;
    trap_set(0, cmd_traps, cmd_trap_count);
    return 0;
}

// 0x14C9 in a field means any (0).
int cmd_ntrap(unsigned char *args)
{
    trap_entry *t;
    int n, test, type, value;

    if (cmd_trap_count >= 128) {
        printf("binds over\n");
        *(int *)1 = 0;
    }
    t = &cmd_traps[cmd_trap_count];
    n = parse_next_int();
    if (n == 0x14C9) {
        n = 0;
    }
    t->what = n;
    n = parse_next_int();
    test = 0;
    if (n == 0x14C9) {
        n = 0;
    }
    t->name = n;
    t->flags = 0;
    if (GCL_GetOption('m')) {
        n = parse_next_int();
        if (n == 0x14C9) {
            n = 0;
        }
        t->code = n;
    } else {
        t->code = 0;
    }
    if (GCL_GetOption('d')) {
        test |= 1;
        t->dir = parse_next_int();
        if (parse_next()) {
            t->range = parse_next_int();
        } else {
            t->range = 512;
        }
    }
    if (GCL_GetOption('b')) {
        test |= 4;
        t->button = parse_next_int();
    }
    if (GCL_GetOption('s')) {
        test |= 2;
        t->status = parse_next_int();
    }
    if (GCL_GetOption('r')) {
        test |= 0x40;
    }
    if (GCL_GetOption('i')) {
        t->flags |= 1;
    }
    if (GCL_GetOption('c')) {
        t->flags |= 2;
    }
    if (GCL_GetOption('t')) {
        if (test & 0x40) {
            printf("ntrap:can't set every\n");
            *(int *)1 = 0;
        }
        t->delay = parse_next_int();
    }
    if (GCL_GetOption('p')) {
        test |= 0x80;
        t->proc = parse_next_int();
    }
    if (GCL_GetOption('e')) {
        if (test & 0x80) {
            printf("ntrap:can't set proc and block\n");
            *(int *)1 = 0;
        }
        GCL_GetNextValue(parse_next(), &type, &value);
        if (type != 64) {
            assertion_failed("script.c", 485);
        }
        t->proc = value;
    }
    t->test = test;
    cmd_trap_count++;
    if (!cmd_maps) {
        assertion_failed("script.c", 502);
    }
    t->maps = cmd_maps;
    printf("BIND %08X\n", cmd_maps);
    if (cmd_trap_count >= 128) {
        assertion_failed("script.c", 506);
    }
    trap_set(0, cmd_traps, cmd_trap_count);
    return 0;
}

int cmd_delay(unsigned char *args)
{
    int time, proc, type, value;

    time = 0;
    proc = 0;
    if (GCL_GetOption('t')) {
        time = parse_next_int();
    }
    if (GCL_GetOption('p')) {
        proc = parse_next_int();
    }
    if (GCL_GetOption('e')) {
        GCL_GetNextValue(parse_next(), &type, &value);
        if (type != 64) {
            assertion_failed("script.c", 533);
        }
        proc = value;
    }
    if (GCL_GetOption('g')) {
        time = -time;
    }
    if (!time || !proc) {
        return -1;
    }
    delay_new(proc, 0, time);
    return 0;
}

int cmd_mesg(unsigned char *args)
{
    message msg;
    unsigned short *p;
    unsigned char *q;
    int n;

    msg.address = parse_next_int();
    p = msg.data;
    for (n = 0; (q = parse_next()); n++) {
        *p++ = parse_int(q);
    }
    msg.n = n;
    if (message_send(&msg) < 0) {
        return -1;
    }
    return 0;
}

// x is not passed: GCL_Command calls with one argument, and $a1 then holds 21, left by script_find_command
// (the entries after chara in cmd_list). The makers here ignore it; a port passes 21 (docs/open-items.md).
int cmd_chara(unsigned char *args, int x)
{
    chara_make make;

    make = GM_GetChara(parse_next());
    if (!make) {
        return -1;
    }
    if (!make(parse_int(parse_next()), cmd_maps, args, x)) {
        assertion_failed("script.c", 587);
    }
    return 0;
}

int cmd_start(unsigned char *args)
{
    if (GCL_GetOption('s')) {
        GM_InitReadError();
    }
    if (GCL_GetOption('m')) {
        menuman_start();
        printf("MENU INIT END\n");
    }
    if (GCL_GetOption('f')) {
        func_800470B0();
    }
    if (GCL_GetOption('v')) {
        GCL_InitVar();
        func_8005093C();
        gamed_play_ticks = 0;
    }
    if (GCL_GetOption('d')) {
        GCL_ChangeSenerioCode(parse_next_int());
    }
    if (GCL_GetOption('c')) {
        GCL_InitClearVar();
        func_8005093C();
        gamed_play_ticks = 0;
    }
    return 0;
}

int cmd_load(unsigned char *args)
{
    char *name;
    SVECTOR v;
    int n;

    name = parse_string(parse_next());
    if (!*name) {
        gamed_stage_request = 1;
        return 0;
    }
    if (GCL_GetOption('r')) {
        if (!parse_next_int()) {
            strcpy(cmd_saved_area, GM_GetArea((int)name));
            resident_reset();
            cache_clear();
            text_clear_resident();
            GM_SetArea(name_code((unsigned char *)name), name);
        } else {
            GM_SetArea(var_link[6], cmd_saved_area);
        }
        gamed_stage_request = 1;
        return 0;
    }
    var_link[74] = var_link[6];
    GM_SetArea(var_link[6] = name_code((unsigned char *)name), name);
    if (GCL_GetOption('m')) {
        var_link[7] = parse_next_int();
    }
    if (GCL_GetOption('p')) {
        parse_vector(parse_next(), (short *)&v);
        var_link[8] = v.vx;
        var_link[9] = v.vy;
        var_link[10] = v.vz;
    }
    if (GCL_GetOption('s')) {
        n = parse_next_int();
        gamed_stage_request = n;
        if (n) {
            gamed_stage_request = n | 0x80;
        }
    } else {
        gamed_stage_request = 1;
    }
    if (!GCL_GetOption('n')) {
        gamed_stage_request |= 0x10;
    }
    return 0;
}

int cmd_radio(unsigned char *args)
{
    int a, b, t;

    if (GCL_GetOption('b')) {
        while (parse_next()) {
            a = parse_next_int();
            func_8004BF78(a, parse_next_int());
        }
    }
    if (GCL_GetOption('o')) {
        b = parse_next_int();
        if (b == 0x0DD2) {
            b = 0;
        } else if (b == 0xD5CC) {
            b = 1;
        } else {
            printf("Wrong Code for radio over\n");
        }
        while (parse_next()) {
            a = parse_next_int();
            t = parse_next_int();
            if (b) {
                t = -1;
            }
            func_8004BFA8(a, t);
        }
    }
    if (GCL_GetOption('c')) {
        b = parse_next_int();
        a = parse_next_int();
        func_80044C60(b, a, parse_next_int());
    }
    if (GCL_GetOption('p')) {
        func_80044D90(parse_next_int());
    }
    if (GCL_GetOption('r')) {
        func_80044D60();
    }
    if (GCL_GetOption('m')) {
        a = parse_next_int();
        func_80050960(a, parse_string(parse_next()));
    }
    if (GCL_GetOption('d')) {
        GM_GameStatus |= 0x2000;
    }
    if (GCL_GetOption('e')) {
        GM_GameStatus &= ~0x2000;
    }
    if (GCL_GetOption('a')) {
        func_8004BE88();
    }
    return 0;
}

int cmd_restart(unsigned char *args)
{
    int proc;

    if (GCL_GetOption('p')) {
        proc = parse_next_int();
    } else {
        proc = -1;
    }
    gamed_request_restart(proc);
    if (GCL_GetOption('s')) {
        gamed_stage_request |= 0x10;
    }
    if (GCL_GetOption('a')) {
        GM_SetArea(var_link[6], GM_GetArea(0));
    }
    return 0;
}

int cmd_varsave(unsigned char *args)
{
    unsigned char *p;

    p = parse_next();
    if (GCL_GetOption('a')) {
        GCL_SaveVar();
        return 0;
    }
    while (*p) {
        if ((*p & 0xF0) != 0x10) {
            printf("VARSAVE: NOT VAR !!\n");
            *(int *)1 = 0;
        }
        p = GCL_VarSaveBuffer(p);
    }
    return 0;
}

// The sixth pass tests option 0, the string's end, which no option has.
int cmd_system(unsigned char *args)
{
    int i, proc;
    char *c;

    for (i = 0, c = cmd_system_options; i < 6; i++, c++) {
        if (GCL_GetOption(*c)) {
            proc = parse_next_int();
            if (!proc) {
                printf("SYSTEM:%c:change proc name\n", *c);
                *(int *)1 = 0;
            }
            GM_SetSystemCallbackProc(i, proc);
        }
    }
    if (GCL_GetOption('s')) {
        gamed_pause_text = parse_string(parse_next());
    }
    return 0;
}

int cmd_demo(unsigned char *args)
{
    int n, p;
    char *f;

    if (!GCL_GetOption('s')) {
        printf("DEMO:NO CODE\n");
        *(int *)1 = 0;
    }
    n = parse_next_int();
    if (GCL_GetOption('p')) {
        p = parse_next_int() | 0x80000000;
    } else {
        p = 0;
    }
    GM_CurrentMap = cmd_maps;
    if (n >= 0) {
        display_hold = 0x7FFF0000;
        GM_GameStatus |= 0x80000000;
        strctrl_demo(n, p);
        return 0;
    }
    if (p < 0) {
        p &= 0xFFFF;
    } else {
        p = -1;
    }
    if (GCL_GetOption('f')) {
        f = parse_string(parse_next());
    } else {
        f = "DEMO ( no data on CD )";
    }
    func_8004BD74(f, p);
    return 0;
}

int cmd_pad(unsigned char *args)
{
    if (GCL_GetOption('m')) {
        pad_mask = parse_next_int();
        GM_GameStatus |= 0x8000000;
    }
    if (GCL_GetOption('r')) {
        GM_GameStatus |= 0x10000000;
    } else if (GCL_GetOption('s')) {
        GM_GameStatus &= ~0x18000080;
    }
    pad_read();
    return 0;
}

int cmd_sound(unsigned char *args)
{
    stagesnd_command();
    return 0;
}

// The bits whose numbers follow; 0 if one is past 32 (32 itself is 1 << 32: 1 on MIPS, undefined in C).
int cmd_parse_bits(void)
{
    int bits, n;

    bits = 0;
    while (parse_next()) {
        n = parse_next_int();
        if (n > 32) {
            return 0;
        }
        bits |= 1 << n;
    }
    return bits;
}

int cmd_menu(unsigned char *args)
{
    if (GCL_GetOption('j')) {
        if (parse_next_int() & 1) {
            GM_GameStatus |= 0x800000;
        } else {
            GM_GameStatus &= ~0x800000;
        }
    }
    if (GCL_GetOption('n')) {
        if (parse_next_int() & 1) {
            item_take_all();
        } else {
            item_give_back();
        }
    }
    if (GCL_GetOption('m')) {
        if (!(parse_next_int() & 1)) {
            GM_GameStatus |= 0x80000;
        } else {
            GM_GameStatus &= ~0x80000;
        }
    }
    if (GCL_GetOption('l')) {
        switch (parse_next_int()) {
        case 0:
            GM_GameStatus |= 0x20000;
            break;
        case 1:
        case 3:
            GM_GameStatus &= ~0x20000;
            break;
        case 2:
            GM_GameStatus |= 0x10000;
            break;
        }
    }
    if (GCL_GetOption('r')) {
        switch (parse_next_int()) {
        case 0:
            GM_GameStatus |= 0x400000;
            break;
        case 1:
            GM_GameStatus &= ~0x400000;
            break;
        case 2:
            GM_GameStatus |= 0x200000;
            break;
        case 3:
            GM_GameStatus |= 0x100000;
            break;
        }
    }
    if (GCL_GetOption('p')) {
        if (parse_next_int() & 1) {
            GM_GameStatus |= 0x4000;
        } else {
            GM_GameStatus &= ~0x4000;
        }
    }
    if (GCL_GetOption('s')) {
        func_8003B158(parse_next_int());
    }
    if (GCL_GetOption('w')) {
        D_800AE164 = cmd_parse_bits();
    }
    if (GCL_GetOption('i')) {
        D_800AE1A8 = cmd_parse_bits();
    }
    return 0;
}

int cmd_rand(unsigned char *args)
{
    int n;

    n = parse_next_int();
    var_link[5] = rand() % n;           // the SDK's rand: a port keeps its sequence (docs/open-items.md)
    return 0;
}

// The answers go to var_link[5] (and [8] to [10]).
int cmd_func(unsigned char *args)
{
    SVECTOR v;
    control *c;
    map_record *m;
    int code;

    if (GCL_GetOption('v')) {
        parse_vector(parse_next(), (short *)&v);
        var_link[5] = geom_is_visible(&v);
    }
    if (GCL_GetOption('s')) {
        c = gamed_player_control;
        var_link[8] = c->pos.vx;
        var_link[9] = c->pos.vy;
        var_link[10] = c->pos.vz;
        var_link[5] = c->rot.vy;
    }
    if (GCL_GetOption('a')) {
        var_link[5] = GM_AreaHistory(parse_next_int());
    }
    if (GCL_GetOption('p')) {
        code = parse_next_int();
        parse_vector(parse_next(), (short *)&D_800AE1C8);
        if (parse_next_int() == 0xD5CC) {
            code = 0;
        }
        GM_Photocode = code;
    }
    if (GCL_GetOption('m')) {
        m = map_find(parse_next_int());
        if (m && m->added) {
            var_link[5] = 1;
        } else {
            var_link[5] = 0;
        }
    }
    if (GCL_GetOption('c')) {
        var_link[5] = strctrl_status();
    }
    if (GCL_GetOption('n')) {
        var_link[5] = D_800A1BBC;
        var_link[8] = D_800A1BC8;
        var_link[9] = D_800A1BCA;
        var_link[10] = Nik_Blast;
    }
    return 0;
}

int cmd_demodebug(unsigned char *args)
{
    int flags, n, maps, r;
    char *f;

    n = 0;
    f = 0;
    flags = GCL_GetOption('e') != 0;
    if (GCL_GetOption('a')) {
        flags |= 4;
    }
    if (GCL_GetOption('v')) {
        flags |= 2;
    }
    if (GCL_GetOption('s')) {
        n = parse_int(parse_next());
    }
    if (GCL_GetOption('f')) {
        f = parse_string(parse_next());
    }
    if (GCL_GetOption('p')) {
        cmd_demo_proc = parse_next_int();
    } else {
        cmd_demo_proc = -1;
    }
    maps = GM_CurrentMap;
    GM_CurrentMap = cmd_maps;
    if (f) {
        r = func_8007BEA4(flags, f);
    } else {
        r = func_8007BE1C(flags, n);
    }
    GM_CurrentMap = maps;
    if (!r) {
        printf("Error demo thread\n");
    }
    return 0;
}

int cmd_print(unsigned char *args)
{
    int type, value;

    printf("print: ");
    while (args) {
        args = GCL_GetNextValue(args, &type, &value);
        if (!type) {
            break;
        }
        if (type == 7) {
            printf("%s ", value);
        } else {
            printf("%d ", value);
        }
    }
    printf("\n");
    return 0;
}

int cmd_jimaku(unsigned char *args)
{
    func_8004BDC4();
    return 0;
}

int cmd_reset_traps(void)
{
    cmd_maps = 0;
    cmd_trap_count = 0;
    trap_set(0, cmd_traps, 0);
    return 0;
}

void cmd_init(void)
{
    cmd_reset_traps();
    GCL_AddCommMulti(&cmd_table);
}
