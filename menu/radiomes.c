// Radio messages: the codec's calls, run from RADIO.DAT's scripts, and the two faces they show (FACE.DAT).
#include "sdk.h"
#include "mem.h"
#include "sound.h"
#include "menuman.h"
#include "menupanel.h"
#include "radio.h"
#include "error.h"
#include "gcl.h"
#include "mts_new.h"
#include "paddrv.h"
#include "strctrl.h"
#include "fs.h"
#include "textfont.h"
#include "gvd.h"
#include "jimctrl.h"

unsigned char *radio_skip_block(radio_cmd *cmd, unsigned char *p);
unsigned char *radio_run_block(radio_cmd *cmd, unsigned char *p);
void radio_load_frame(void);
void radio_load_task(void);
void rmem_set(int freq, char *name);

RECT face_clut_rect = {768, 256, 256, 4};    // the faces' palette lines: one for each face, kept two below
RECT face_image_rect = {896, 336, 64, 96};    // the faces' pictures kept, for each face 32 wide

RECT radio_frame_rect = {1008, 432, 5, 20};
int face_scan = 0;                      // the faces' scan line: its row, 0 to 109

face_change face_changes[2];            // a face change waiting, for each face
radio_cmd *radio_current;               // the call's command, as the menu actor's radio_cmd
unsigned long radio_frame_clut;         // radio_frame_rect's palette, as a SPRT's clut

// Saves the faces' VRAM (their palettes and pictures) into memory, to put back when the codec shuts.
void face_save_vram(radio_cmd *cmd)
{
    unsigned char *buf;
    int size;

    size = face_clut_rect.w * face_clut_rect.h * 2;
    cmd->saved = mem_alloc(0, size + face_image_rect.w * face_image_rect.h * 2);
    if (cmd->saved == 0) {
        printf("NO MEMORY FOR SAVE TEX\n");
        *(int *)1 = 0;
    }
    buf = cmd->saved;
    StoreImage(&face_clut_rect, (unsigned long *)buf);
    StoreImage(&face_image_rect, (unsigned long *)(buf + size));
}

void face_restore_vram(radio_cmd *cmd)
{
    int size;

    size = face_clut_rect.w * face_clut_rect.h * 2;
    LoadImage(&face_clut_rect, (unsigned long *)cmd->saved);
    LoadImage(&face_image_rect, (unsigned long *)(cmd->saved + size));
    DrawSync(0);
    GV_FreeMemory(0, cmd->saved);
}

// A part of face n's picture: x, y, width, height (in pixels) and then its 8-bit pixels.
void face_load_image(unsigned char *image, int n)
{
    RECT rect;

    rect.x = n * 32 + (image[0] / 2 + 960);
    rect.y = image[1] + 336;
    rect.w = image[2] / 2;
    rect.h = image[3];
    LoadImage(&rect, (unsigned long *)(image + 4));
}

// Face n's palette line.
void face_load_clut(unsigned short *clut, int n)
{
    RECT rect;

    rect = face_clut_rect;
    rect.h = 1;
    rect.y += n;
    LoadImage(&rect, (unsigned long *)clut);
}

// Keeps face n's last picture: its palette line copied two lines down and its picture to the image area.
void face_keep(int n)
{
    RECT rect;

    rect = face_clut_rect;
    rect.h = 1;
    rect.y += n;
    MoveImage(&rect, rect.x, rect.y + 2);
    n *= 32;
    rect.x = n + 960;
    rect.y = 336;
    rect.w = 32;
    rect.h = 96;
    MoveImage(&rect, face_image_rect.x + n, face_image_rect.y);
}

// Steps face n's animation from a frame: plays its sounds, repeats its loops, shows the next picture. Returns 0 at
// its end.
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
int face_animate(face_slot *slot, int n, face_anim *anim, int frame)
{
    face_frame *f;

    for (;;) {
        if (frame >= anim->count) {
            return 0;
        }
        f = &anim->frame[frame];
        if (f->clut == 0 && f->image == 0) {
            switch (f->cmd) {
            case 0:
                sound_play_with(0, 63, f->time);
                frame++;
                break;
            case 1:
                if (slot->loops == 0) {
                    slot->loops = f->time;
                }
                if (slot->loops < 255) {
                    if (slot->loops == 1) {
                        return 0;
                    }
                    slot->loops--;
                }
                frame = 0;
                break;
            default:
                frame++;
                break;
            }
        } else {
            if (f->time > 0) {
                face_keep(n);
            }
            face_load_clut((unsigned short *)f->clut, n);
            face_load_image(f->image, n);
            slot->count = f->cmd;
            slot->frame = frame;
            slot->time = f->time;
            slot->length = f->time;
            return 1;
        }
    }
}

// Shows face code on face n: noise for 0, else its still or its animation from FACE.DAT's entries.
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
void face_set(int n, radio_cmd *cmd, int name, int code, int time)
{
    face_slot *slot;
    face_entry *e;
    face_still *still;
    int count;
    int t;
    face_anim *anim;

    slot = &cmd->face[n];
    if (code == 0) {
        slot->state = 3;
        slot->data = 0;
        slot->name = name;
        return;
    }
    count = cmd->n_entries;
    e = cmd->entries;
    if (count > 0) {
        t = time;
        do {
            if (e->code == code) {
                slot->name = name;
                switch (e->kind) {
                case 0:
                    still = (face_still *)e->data;
                    if (time >= 0) {
                        face_keep(n);
                    }
                    face_load_clut((unsigned short *)still->clut, n);
                    face_load_image(still->face, n);
                    slot->state = 1;
                    slot->time = t;
                    slot->length = t;
                    slot->data = still;
                    slot->loops = 0;
                    slot->count = 0;
                    return;
                case 1:
                    anim = (face_anim *)e->data;
                    slot->frame = 0;
                    slot->loops = 0;
                    face_animate(slot, n, anim, slot->frame);
                    slot->state = 2;
                    slot->data = anim;
                    return;
                default:
                    return;
                }
            }
            e++;
        } while (--count > 0);
    }
    printf("NO_FACE_DATA\n");
    *(int *)1 = 0;
}

// Takes a FACE.DAT block: its entries' offsets made pointers, and the pointers within their stills and frames.
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
void face_load_data(radio_cmd *cmd, int *data)
{
    face_entry *e;
    unsigned char *base;
    int count;
    int *p;
    int i;
    face_anim *anim;
    int *pc;
    int *pi;

    base = (unsigned char *)(e = cmd->entries = (face_entry *)(data + 1));
    count = cmd->n_entries = data[0];
    for (; count > 0; e++, count--) {
        e->data = base + (int)e->data;
        switch (e->kind) {
        case 0:
            p = (int *)e->data;
            for (i = 8; i > 0; i--, p++) {
                if (*p != 0) {
                    *p = (int)e->data + *p;
                }
            }
            break;
        case 1:
            anim = (face_anim *)e->data;
            printf("frame num %d\n", anim->count);
            pc = (int *)&anim->frame[0];
            for (i = 0; i < anim->count; pc += 3, i++) {
                if (pc[0] != 0) {
                    pc[0] = (int)e->data + pc[0];
                }
                if (pc[1] != 0) {
                    pc[1] = (int)e->data + pc[1];
                }
            }
            break;
        }
    }
}

// Reads a 2-byte big-endian number into *n; returns where the data goes on.
unsigned char *radio_read2(int *n, unsigned char *p)
{
    *n = p[1] | p[0] << 8;
    return p + 2;
}

// Puts a face change in wait for face n.
void face_change_set(int n, radio_cmd *cmd, int name, int code, int time, int wake)
{
    face_changes[n].on = 1;
    face_changes[n].cmd = cmd;
    face_changes[n].name = name;
    face_changes[n].code = code;
    face_changes[n].time = time;
    face_changes[n].wake = wake;
}

// Makes face n's waiting change; with no face (code 0) the script task is woken at once, if it waits for it.
void face_change_run(int n)
{
    if (face_changes[n].on) {
        face_set(n, face_changes[n].cmd, face_changes[n].name, face_changes[n].code, face_changes[n].time);
        if (face_changes[n].code == 0 && face_changes[n].wake) {
            mts_wup_tsk(6);
            face_changes[n].wake = 0;
        }
        face_changes[n].on = 0;
    }
}

// Script command: a character's face (0x21CA's is face 1, all others face 0), its code and frames to show it; with
// frames, it waits before the next command.
void radio_cmd_face(radio_cmd *cmd, unsigned char *p)
{
    int chara;
    int code;
    int time;
    int n;

    p = radio_read2(&chara, p);
    p = radio_read2(&code, p);
    cmd->args = radio_read2(&time, p);
    n = chara == 0x21CA;
    printf("set chara code %d\n", chara);
    if (time > 0) {
        face_change_set(n, cmd, chara, code, time, 1);
        mts_slp_tsk();
    } else {
        face_change_set(n, cmd, chara, code, time, 0);
    }
    cmd->kind = 1;
    mts_slp_tsk();
}

// Script command: an animated face; frames above 256 are 256 less and do not wait.
void radio_cmd_anime(radio_cmd *cmd, unsigned char *p)
{
    int chara;
    int code;
    int time;
    int wait;

    p = radio_read2(&chara, p);
    p = radio_read2(&code, p);
    radio_read2(&time, p);
    wait = 1;
    if (time > 256) {
        wait = 0;
        time -= 256;
    }
    face_change_set(chara == 0x21CA, cmd, chara, code, time, wait);
    if (wait) {
        mts_slp_tsk();
    }
    printf("ANIME CHARA %d CODE %d\n", chara, code);
}

// Script command: a voice (its stream's code), played while the block after it runs, unless the call is skipped.
void radio_cmd_voice(radio_cmd *cmd, unsigned char *p)
{
    int code;

    code = p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3];
    printf("voxcode %X\n", code);
    p += 4;
    if (!(cmd->flags & 0x100)) {
        SwEnterCriticalSection();
        strctrl_play(code, 0);
        SwExitCriticalSection();
        cmd->voice = 1;
        radio_run_block(cmd, p);
        cmd->voice = 0;
        while (strctrl_status() != -1) {
            mts_wait_vbl(2);
        }
    } else {
        radio_run_block(cmd, p);
    }
}

// Script command: 0 a sound code (4 bytes), 1 a number of frames of paddrv_vibrate and paddrv_vib_level.
void radio_cmd_sound(radio_cmd *cmd, unsigned char *p)
{
    int n;
    int count;

    switch (p[0]) {
    case 0:
        sound_send(p[1] << 24 | p[2] << 16 | p[3] << 8 | p[4], 0);
        break;
    case 1:
        n = p[1];
        count = (short)(p[3] | p[2] << 8);
        for (; count > 0; count--) {
            paddrv_vibrate(1, 2);
            paddrv_vib_level(1, n);
            mts_wait_vbl(1);
        }
        break;
    }
}

// A script expression's value (it must be a number, type 48); returns where the data goes on.
unsigned char *radio_eval(int *value, unsigned char *p)
{
    int type;

    p = GCL_GetNextValue(p, &type, value);
    if (type != 48) {
        assertion_failed("radiomes.c", 508);
    }
    return p;
}

// Script command: if, with elseif (0xFF 0x12) and else (0xFF 0x11).
void radio_cmd_if(radio_cmd *cmd, unsigned char *p)
{
    int value;
    int c;

loop:
    p = radio_eval(&value, p);
test:
    if (value != 0) {
        radio_run_block(cmd, p);
        return;
    }
    p = radio_skip_block(cmd, p);
    if (*p == 0xFF) {
        c = p[1];
        p += 2;
        if (c == 0x12) {
            goto loop;
        }
        if (c == 0x11) {
            value = 1;
            goto test;
        }
        assertion_failed("radiomes.c", 535);
    } else if (*p != 0) {
        printf("illegal code %x\n", *p);
        assertion_failed("radiomes.c", 540);
    }
}

// Script command: switch on a value; ! and a 2-byte case, " the default.
void radio_cmd_switch(radio_cmd *cmd, unsigned char *p)
{
    int value;
    int c;
    int k;

    p = radio_eval(&value, p);
    for (;;) {
        c = *p++;
        if (c == 0x21) {
            p = radio_read2(&k, p);
            if (value == k) {
                radio_run_block(cmd, p);
                return;
            }
            p = radio_skip_block(cmd, p);
        } else if (c == 0x22) {
            radio_run_block(cmd, p);
            return;
        } else if (c == 0) {
            return;
        } else {
            printf("illegal code %x\n", c);
            assertion_failed("radiomes.c", 570);
        }
    }
}

// Script command: a random choice among blocks, each with its weight (1 and a 2-byte weight).
void radio_cmd_random(radio_cmd *cmd, unsigned char *p)
{
    int value;
    int c;
    int k;

    p = radio_read2(&value, p);
    value = rand() % value;
    for (;;) {
        c = *p++;
        if (c == 0x31) {
            p = radio_read2(&k, p);
            value -= k;
            if (value <= 0) {
                radio_run_block(cmd, p);
                return;
            }
            p = radio_skip_block(cmd, p);
        } else if (c == 0) {
            return;
        } else {
            printf("illegal code %x\n", c);
            assertion_failed("radiomes.c", 598);
        }
    }
}

// Script command: an expression evaluated for what it does.
unsigned char *radio_cmd_eval(radio_cmd *cmd, unsigned char *p)
{
    int value;

    return radio_eval(&value, p);
}

// Script command: a frequency and a name for the radio memory (rmem_set), as the script's radio m option gives.
void radiomes_set_memory(radio_cmd *cmd, unsigned char *p)
{
    int n;
    char *s;

    s = (char *)radio_read2(&n, p);
    printf("set %d %s\n", n, s);
    rmem_set(n, s);
}

// Script command 5: hands over to the save screen (kind 3), with a number and the script's strings.
void radio_cmd_save(radio_cmd *cmd, unsigned char *p)
{
    int n;

    n = parse_int(p);
    cmd->kind = 3;
    cmd->args = parse_next();
    cmd->cur = n;
    mts_slp_tsk();
    cmd->flags &= ~0x100;
}

// Script command 7: a choice (kind 4) from the strings after it.
void radio_cmd_choose(radio_cmd *cmd, unsigned char *p)
{
    cmd->kind = 4;
    cmd->args = p;
    cmd->cur = 0;
    mts_slp_tsk();
}

// Script command 8: sets the script's variables.
void radio_cmd_vars(radio_cmd *cmd, unsigned char *p)
{
    while (*p != 0) {
        p = GCL_VarSaveBuffer(p);
    }
}

// Skips a block (0x80 and its 2-byte size); returns where the data goes on.
unsigned char *radio_skip_block(radio_cmd *cmd, unsigned char *p)
{
    unsigned char *q;
    int size;

    if (*p != 0x80) {
        assertion_failed("radiomes.c", 661);
    }
    q = p + 1;
    radio_read2(&size, q);
    return q + size;
}

// Runs a block: 0x80, its 2-byte size, then commands (0xFF, the code, a 2-byte length and the command's data)
// until a 0. Returns where the data after the block goes on.
unsigned char *radio_run_block(radio_cmd *cmd, unsigned char *p)
{
    unsigned char *q;
    int size;
    int code;
    int len;

    if (*p != 0x80) {
        assertion_failed("radiomes.c", 678);
    }
    q = p + 3;
    size = p[2] | p[1] << 8;
    while (*q != 0) {
        if (*q == 0xFF) {
            code = q[1];
            q = radio_read2(&len, q + 2);
            switch (code) {
            case 1:
                radio_cmd_face(cmd, q);
                break;
            case 2:
                radio_cmd_voice(cmd, q);
                break;
            case 3:
                radio_cmd_anime(cmd, q);
                break;
            case 4:
                radiomes_set_memory(cmd, q);
                break;
            case 5:
                radio_cmd_save(cmd, q);
                break;
            case 6:
                radio_cmd_sound(cmd, q);
                break;
            case 7:
                radio_cmd_choose(cmd, q);
                break;
            case 8:
                radio_cmd_vars(cmd, q);
                break;
            case 16:
                radio_cmd_if(cmd, q);
                break;
            case 32:
                radio_cmd_switch(cmd, q);
                break;
            case 48:
                radio_cmd_random(cmd, q);
                break;
            case 64:
                radio_cmd_eval(cmd, q);
                break;
            default:
                printf("block exec error\n");
                *(int *)1 = 0;
            }
            q += len - 2;
        } else {
            printf("illegal code %x\n", *q);
            assertion_failed("radiomes.c", 748);
        }
    }
    return p + (size + 1);
}

// Task 6: loads the call's faces from FACE.DAT (the call's header gives their place and size), sets the call's
// kanji (set 1, after its block) and runs its block.
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
void radio_load_task(void)
{
    unsigned char *p;
    unsigned char *buf;
    unsigned long pos;
    int size;
    int flags;

    mts_vbl_open();
    p = radio_current->call + 2;
    pos = p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3];
    p += 4;
    flags = (short)(p[1] | p[0] << 8);
    p += 2;
    while (FS_StreamTaskState()) {
        mts_wait_vbl(2);
    }
    size = (pos >> 24) << 11;
    pos &= 0xFFFFFF;
    radio_current->faces = mem_alloc(0, size);
    if (radio_current->faces == 0) {
        printf("NO MEMORY FOR FACE %d\n", size);
        *(int *)1 = 0;
    }
    buf = radio_current->faces;
    FS_LoadFileRequest(2, pos, size, buf);
    while (FS_LoadFileSync() > 0) {
        mts_wait_vbl(1);
    }
    face_load_data(radio_current, (int *)buf);
    printf("face data num %d\n", radio_current->n_entries);
    flags &= ~1;
    radio_current->voice = 0;
    radio_current->flags = flags;
    font_set_kanji(1, p + (p[2] | p[1] << 8) + 1);
    radio_current->kind = 0;
    radio_run_block(radio_current, p);
    radio_current->kind = 2;
    mts_ext_tsk();
}

// Starts the loading task with a stack of its own.
void radio_start_load(void)
{
    unsigned char *stack;

    radio_current->stack = mem_alloc(0, 2048);
    if (radio_current->stack == 0) {
        printf("NO MEMORY FOR STACK\n");
        *(int *)1 = 0;
    }
    stack = radio_current->stack + 2048;
    radio_current->kind = 5;
    mts_set_stack(6, stack, 2048);
    mts_sta_tsk(6, radio_load_task, stack);
}

void radio_cmd_clear(radio_cmd *cmd)
{
    mem_clear((char *)cmd, sizeof(radio_cmd));
    cmd->face[0].state = 0;
    cmd->face[1].state = 0;
}

void radio_cmd_new(menu_work *work)
{
    radio_cmd *cmd;

    cmd = mem_alloc(0, sizeof(radio_cmd));
    if (cmd == 0) {
        printf("no memory\n");
        *(int *)1 = 0;
    }
    work->radio_cmd = cmd;
    radio_current = cmd;
    radio_cmd_clear(cmd);
    cmd->faces_on = 0;
}

void radio_cmd_free(menu_work *work)
{
    GV_FreeMemory(0, (char *)work->radio_cmd);
    work->radio_cmd = 0;
}

// Opens a call: loads its sectors of RADIO.DAT (pos: sectors - 1 in the top byte, the call's offset below), keeps
// the faces' VRAM, and makes the codec's 256-colour palette.
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
void radio_open_call(menu_work *work, int freq, unsigned long pos)
{
    radio_cmd *cmd;
    face_slot *slot;
    RECT rect;
    unsigned char *buf;
    unsigned short *clut;
    int offset;
    int sector;
    int size;
    int i;
    int j;
    int c;

    offset = pos & 0xFFFFFF;
    size = ((pos >> 24) + 1) << 11;
    sector = offset / 2048;
    offset -= sector * 2048;
    buf = mem_alloc(0, size);
    if (buf == 0) {
        printf("no memory\n");
        *(int *)1 = 0;
    }
    cmd = work->radio_cmd;
    radio_load_frame();
    face_save_vram(cmd);
    cmd->buf = buf;
    cmd->call = buf + offset;
    cmd->args = 0;
    cmd->f4 = freq;
    cmd->kind = 0;
    cmd->faces_on = 0;
    for (i = 0; i < 2; i++) {
        slot = &cmd->face[i];
        slot->state = 0;
        slot->open = 0;
    }
    FS_LoadFileRequest(1, sector, size, buf);
    cmd->clut = mem_alloc(0, 512);
    if (cmd->clut == 0) {
        printf("no memory\n");
        *(int *)1 = 0;
    }
    clut = (unsigned short *)cmd->clut;
    for (j = 0; j < 256; j++) {
        c = j % 6 * 4 + 2;
        *clut++ = c << 10 | ((c * 3 << 4 & 0x3E0) | 0x8000) | c;
    }
}

// Shows the faces: opening them step by step with sound 84 (animate) or at once.
void radio_faces_open(menu_work *work, int animate)
{
    radio_cmd *cmd;
    face_slot *slot;
    int i;

    cmd = work->radio_cmd;
    cmd->faces_on = 1;
    for (i = 0; i < 2; i++) {
        slot = &cmd->face[i];
        if (animate) {
            slot->step = 1;
        } else {
            slot->step = 10;
        }
    }
}

// Turns the faces off (state 4), with sound 87 or without.
void radio_faces_off(menu_work *work, int sound)
{
    radio_cmd *cmd;
    face_slot *slot;
    int i;

    cmd = work->radio_cmd;
    for (i = 0; i < 2; i++) {
        slot = &cmd->face[i];
        if (slot->state != 0) {
            slot->state = 4;
            if (sound) {
                slot->step = -1;
                sound_play_with(0, 63, 87);
            } else {
                slot->open = 0;
            }
        }
    }
}

// The bytes left to load, 0 when done.
int radio_load_left(void)
{
    int n;

    n = FS_LoadFileSync();
    if (n > 0) {
        return n;
    }
    return 0;
}

void radio_load(void)
{
    radio_start_load();
}

// Wakes the call's script task (task 6) if there is one, the call running again (kind 0).
void radio_resume(void)
{
    if (mts_task_state(6)) {
        mts_wup_tsk(6);
        radio_current->kind = 0;
    }
}

// Closes the call: the faces' VRAM put back, its memory freed.
void radio_close_call(void)
{
    face_restore_vram(radio_current);
    GV_FreeMemory(0, radio_current->clut);
    GV_FreeMemory(0, radio_current->stack);
    GV_FreeMemory(0, radio_current->faces);
    GV_FreeMemory(0, radio_current->buf);
    radio_current->buf = 0;
}

void radio_cmd_reset(void)
{
    radio_cmd_clear(radio_current);
}

// Loads menu picture 43 (palette 42) into VRAM at radio_frame_rect, its palette below it; keeps the palette's id.
void radio_load_frame(void)
{
    menu_image image;
    RECT rect;

    menu_image_from_res(&image, 43, 42);
    LoadImage(&radio_frame_rect, (unsigned long *)image.pixels);
    rect = radio_frame_rect;
    rect.w = 16;
    rect.h = 1;
    rect.y += radio_frame_rect.h;
    LoadImage(&rect, (unsigned long *)image.palette);
    radio_frame_clut = rect.y << 6 | (rect.x >> 4 & 0x3F);
}

// Draws a frame around x, y, w by h from radio_load_frame's picture: four corners 9 by 9 (from the picture's
// u 192 to 211, v 176 to 195) and four edges stretched between them.
void radio_draw_frame(menu_prims *prims, int x, int y, int w, int h)
{
    POLY_FT4 *p[8];
    POLY_FT4 *q;
    POLY_FT4 *r;
    int i;
    int s;
    int x1;
    int y1;
    int u;
    int v;
    int cx;
    int cy;
    int left;
    int top;

    x += 3;
    y += 3;
    w -= 7;
    h -= 7;
    if (w < 0) {
        return;
    }
    left = x;
    top = y;
    x1 = left + w;
    y1 = top + h;
    s = 9;
    for (i = 0; i < 8; i++) {
        q = (POLY_FT4 *)prims->next;
        prims->next += sizeof(POLY_FT4);
        setlen(q, 9);
        *(unsigned long *)&q->r0 = 0x80808080;
        setcode(q, 0x2E);
        q->clut = radio_frame_clut;
        q->tpage = 63;
        if (i < 4) {
            u = i % 2 * 10 - 64;
            v = i / 2 * 10 - 80;
            q->u0 = u;
            q->v0 = v;
            q->u1 = u + 9;
            q->v1 = v;
            q->u2 = u;
            q->v2 = v + 9;
            q->u3 = u + 9;
            q->v3 = v + 9;
        }
        addPrim(prims->ot, q);
        p[i] = q;
    }
    p[0]->x0 = p[2]->x0 = left - s;
    p[1]->x0 = p[3]->x0 = x1;
    p[0]->y0 = p[1]->y0 = top - s;
    p[2]->y0 = p[3]->y0 = y1;
    for (i = 0; i < 4; i++) {
        r = p[i];
        cy = r->y0;
        cx = r->x0;
        r->y1 = cy;
        r->x1 = cx + s;
        r->x2 = cx;
        r->y2 = cy + s;
        r->x3 = cx + s;
        r->y3 = cy + s;
    }
    p[4]->u0 = 201;
    p[4]->v0 = 176;
    p[4]->u1 = 202;
    p[4]->v1 = 176;
    p[4]->u2 = 201;
    p[4]->v2 = 185;
    p[4]->u3 = 202;
    p[4]->v3 = 185;
    p[4]->x0 = left;
    p[4]->y0 = top - s;
    p[4]->x1 = left + w;
    p[4]->y1 = top - s;
    p[4]->x2 = left;
    p[4]->y2 = top - s + 9;
    p[4]->x3 = left + w;
    p[4]->y3 = top - s + 9;
    p[5]->u0 = 201;
    p[5]->v0 = 186;
    p[5]->u1 = 202;
    p[5]->v1 = 186;
    p[5]->u2 = 201;
    p[5]->v2 = 195;
    p[5]->u3 = 202;
    p[5]->v3 = 195;
    p[5]->x0 = left;
    p[5]->y0 = y1;
    p[5]->x1 = left + w;
    p[5]->y1 = y1;
    p[5]->x2 = left;
    p[5]->y2 = y1 + 9;
    p[5]->x3 = left + w;
    p[5]->y3 = y1 + 9;
    p[6]->u0 = 192;
    p[6]->v0 = 185;
    p[6]->u1 = 201;
    p[6]->v1 = 185;
    p[6]->u2 = 192;
    p[6]->v2 = 186;
    p[6]->u3 = 201;
    p[6]->v3 = 186;
    p[6]->x0 = left - s;
    p[6]->y0 = top;
    p[6]->x1 = left - s + 9;
    p[6]->y1 = top;
    p[6]->x2 = left - s;
    p[6]->y2 = top + h;
    p[6]->x3 = left - s + 9;
    p[6]->y3 = top + h;
    p[7]->u0 = 202;
    p[7]->v0 = 185;
    p[7]->u1 = 211;
    p[7]->v1 = 185;
    p[7]->u2 = 202;
    p[7]->v2 = 186;
    p[7]->u3 = 211;
    p[7]->v3 = 186;
    p[7]->x0 = x1;
    p[7]->y0 = top;
    p[7]->x1 = x1 + 9;
    p[7]->y1 = top;
    p[7]->x2 = x1;
    p[7]->y2 = top + h;
    p[7]->x3 = x1 + 9;
    p[7]->y3 = top + h;
}

// A still face's mouth and blinks from its speaker (jimctrl_get): the speaker's level opens the mouth, its cue starts
// a blink.
void face_sync(face_slot *slot, int n)
{
    int v;
    int cue;

    v = jimctrl_get(slot->name);
    cue = v >> 8;
    if (slot->count == 0 && cue != 0) {
        slot->count = 1;
    }
    slot->loops = v & 0xFF;
}

// Loads a still's pictures into face n: the face, then its mouth by the level and its eyes by the blink (each of the
// three shut a little more for two frames).
void face_load_still(face_slot *slot, int n)
{
    unsigned char *eyes;
    unsigned char *mouth;

    eyes = 0;
    mouth = 0;
    if (slot->state == 1) {
        if (slot->count > 0) {
            eyes = ((face_still *)slot->data)->eyes[(slot->count + 1) / 2 - 1];
            if (++slot->count >= 7) {
                slot->count = 0;
            }
        }
        if (slot->loops > 0) {
            mouth = ((face_still *)slot->data)->mouth[slot->loops - 1];
        }
        face_load_image(((face_still *)slot->data)->face, n);
        if (mouth) {
            face_load_image(mouth, n);
        }
        if (eyes) {
            face_load_image(eyes, n);
        }
    }
}

// Face n as noise: the codec's grey palette, and as its picture a random place in the program (one of 32, 8 KB
// apart).
void face_noise(radio_cmd *cmd, int n)
{
    RECT rect;
    int offset;
    int base;

    face_load_clut((unsigned short *)cmd->clut, n);
    rect.x = n * 32 + 960;
    rect.y = 336;
    rect.w = 26;
    rect.h = 89;
    offset = rand() % 32 * 0x2000;
    base = gv_buffer * 0x1000 + 0x80010000;
    LoadImage(&rect, (unsigned long *)(offset + base));
}

// The line on face n's outer side, which moves out as the face opens.
void face_draw_bracket(menu_prims *prims, face_slot *slot, int n)
{
    LINE_F4 *q;
    unsigned char *p;
    int k;

    if (slot->open < 5) {
        k = slot->open * 14;
    } else {
        k = 54;
    }
    p = prims->next;
    prims->next = p + sizeof(LINE_F4);
    q = (LINE_F4 *)p;
    *(unsigned long *)&q->r0 = 0x1A1F13;
    if (n == 0) {
        q->x3 = q->x0 = 83 - k;
        q->y1 = q->y0 = 30;
        q->x2 = q->x1 = 78 - k;
        q->y3 = q->y2 = 118;
    } else {
        q->x3 = q->x0 = k + 236;
        q->y1 = q->y0 = 30;
        q->x2 = q->x1 = k + 241;
        q->y3 = q->y2 = 118;
    }
    setLineF4(q);
    addPrim(prims->ot, q);
}

// Draws face n: its frame, the scan line, and its picture, fading in over the picture kept while time runs. While
// it opens, the picture grows from the middle.
void face_draw(menu_prims *prims, face_slot *slot, int n)
{
    POLY_FT4 *kept;
    POLY_FT4 *p;
    DR_TPAGE *tp;
    LINE_F2 *line;
    int x;
    int y;
    int w;
    int h;
    int b;
    unsigned long shade;
    unsigned long c;

    x = 237;
    if (n == 0) {
        x = 31;
    }
    y = 30;
    h = 89;
    w = 52;
    if (slot->step != 0) {
        if (n == 0 && slot->open == 0 && slot->step == 1) {
            sound_play_with(0, 63, 84);
        }
        slot->open += slot->step;
        if (slot->open <= 0) {
            slot->open = 0;
            slot->step = 0;
        }
        if (slot->open < 5) {
            return;
        }
        h = (slot->open - 4) * 15;
        if (h >= 90) {
            h = 89;
            slot->step = 0;
        } else {
            y += (89 - h) / 2;
        }
    }
    radio_draw_frame(prims, x, y, w, h);
    tp = (DR_TPAGE *)prims->next;
    prims->next += sizeof(DR_TPAGE);
    setlen(tp, 1);
    tp->code[0] = 0xE100021F;
    addPrim(prims->ot, tp);
    if (face_scan >= 0 && face_scan < h) {
        line = (LINE_F2 *)prims->next;
        prims->next += sizeof(LINE_F2);
        line->x0 = x;
        line->y0 = y + face_scan;
        line->x1 = x + w;
        line->y1 = y + face_scan;
        shade = 0x202020;
        if (gv_buffer) {
            shade = 0x080808;
        }
        setlen(line, 3);
        *(unsigned long *)&line->r0 = shade;
        setcode(line, 0x42);
        addPrim(prims->ot, line);
    }
    c = 0x808080;
    if (slot->time > 0) {
        kept = (POLY_FT4 *)prims->next;
        prims->next += sizeof(POLY_FT4);
        b = slot->time * 128 / slot->length;
        setlen(kept, 9);
        kept->u0 = n << 6;
        kept->v0 = 80;
        kept->u1 = (n << 6) + 52;
        kept->v1 = 80;
        kept->u2 = n << 6;
        kept->v2 = 169;
        kept->u3 = (n << 6) + 52;
        kept->v3 = 169;
        kept->x0 = x;
        kept->y0 = y;
        kept->x1 = x + w;
        kept->y1 = y;
        kept->x2 = x;
        kept->y2 = y + h;
        kept->x3 = x + w;
        kept->y3 = y + h;
        kept->clut = getClut(768, n + 258);
        kept->tpage = 190;
        *(unsigned long *)&kept->r0 = b | (b << 16 | b << 8);
        setcode(kept, 0x2E);
        addPrim(prims->ot, kept);
        b = 128 - b;
        c = b << 16 | b << 8 | b;
    }
    p = (POLY_FT4 *)prims->next;
    prims->next += sizeof(POLY_FT4);
    setlen(p, 9);
    p->u0 = n << 6;
    p->v0 = 80;
    p->u1 = (n << 6) + 52;
    p->v1 = 80;
    p->u2 = n << 6;
    p->v2 = 169;
    p->u3 = (n << 6) + 52;
    p->v3 = 169;
    p->x0 = x;
    p->y0 = y;
    p->x1 = x + w;
    p->y1 = y;
    p->x2 = x;
    p->y2 = y + h;
    p->x3 = x + w;
    p->y3 = y + h;
    p->clut = getClut(768, n + 256);
    p->tpage = 191;
    *(unsigned long *)&p->r0 = c;
    setcode(p, 0x2E);
    addPrim(prims->ot, p);
}

// Each frame, both faces: their waiting changes made, then (while shown) a still's fade, mouth and blinks, an
// animation's frames or the noise stepped, and the face drawn; last its bracket.
void radio_faces_update(menu_work *work, radio_cmd *cmd)
{
    menu_prims *prims;
    face_slot *slot;
    int i;

    if (cmd == 0) {
        return;
    }
    if (cmd->buf == 0) {
        cmd->face[0].state = 0;
        cmd->face[1].state = 0;
    }
    prims = work->prims;
    if (++face_scan >= 110) {
        face_scan = 0;
    }
    for (i = 0; i < 2; i++) {
        face_change_run(i);
        slot = &cmd->face[i];
        if (cmd->faces_on) {
            switch (slot->state) {
            case 0:
                goto next;
            case 1:
                if (slot->time > 0) {
                    slot->time--;
                } else {
                    if (face_changes[i].wake) {
                        mts_wup_tsk(6);
                        face_changes[i].wake = 0;
                    }
                    face_sync(slot, i);
                    face_load_still(slot, i);
                }
                break;
            case 2:
                if (slot->time > 0) {
                    slot->time--;
                } else if (slot->count <= 0) {
                    if (face_animate(slot, i, slot->data, slot->frame + 1) == 0) {
                        slot->count = 0x7000;
                        if (face_changes[i].wake) {
                            mts_wup_tsk(6);
                            face_changes[i].wake = 0;
                        }
                    }
                } else {
                    slot->count--;
                }
                break;
            case 3:
                face_noise(cmd, i);
                break;
            case 4:
                break;
            }
            face_draw(prims, slot, i);
        }
    next:
        face_draw_bracket(prims, slot, i);
    }
}

// 1 when both faces are shut (each put to state 0); 0 while one is still closing.
int radio_faces_closed(void)
{
    radio_cmd *cmd;
    int i;

    cmd = radio_current;
    for (i = 0; i < 2; i++) {
        if (cmd->face[i].open != 0) {
            return 0;
        }
        cmd->face[i].state = 0;
    }
    return 1;
}
