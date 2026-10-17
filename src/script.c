// Script interpreter: command tables, procedures, and blocks run statement by statement.
// Values are read by parse.c; basic.c and other parts of the game add the commands.
#include "sdk.h"
#include "gcl.h"
#include "gamed.h"

void func_800471D4(int kind, void *p);  // sets slot kind of the pointer table at 0x800A0EB4

#define BE16(p) ((unsigned short)((p)[0] << 8 | (p)[1]))

script_table *script_commands = 0;      // last added first
script_args script_no_args = { 0, 0 };  // given to the main block

script_file script_loaded;

int GCL_AddCommMulti(script_table *t)
{
    t->next = script_commands;
    script_commands = t;
    return 0;
}

script_command *script_find_command(int code)
{
    script_table *t;
    script_command *c;
    int n;

    for (t = script_commands; t; t = t->next) {
        c = t->commands;
        for (n = t->count; n > 0; n--, c++) {
            if (c->code == code) {
                return c;
            }
        }
    }
    printf("command not found\n");
    *(int *)1 = 0;
    return 0;
}

// Command: its code, a byte giving the offset (from that byte) of its options, then its arguments.
int GCL_Command(unsigned char *p)
{
    script_command *c;
    int ret;

    c = script_find_command(BE16(p));
    p += 2;
    parse_push_options(p + *p);
    p++;
    GCL_SetArgTop(p);
    ret = c->func(p);
    parse_pop_options();
    return ret;
}

// Returns the end of the table, where procedure offsets count from.
unsigned char *script_fix_procs(unsigned char *p)
{
    for (; *(int *)p; p += 4) {
        *(unsigned short *)p = p[0] << 8 | p[1];
        *(unsigned short *)(p + 2) = p[2] << 8 | p[3];
    }
    return p + 4;
}

unsigned char *script_find_proc(int code)
{
    unsigned short *p;

    for (p = script_loaded.procs; *(int *)p; p += 2) {
        if (p[0] == code) {
            return script_loaded.data + p[1];
        }
    }
    printf("PROC %X NOT FOUND\n", code);
    *(int *)1 = 0;
    return 0;
}

int GCL_ForceExecProc(int code, script_args *args)
{
    return GCL_ExecBlock(script_find_proc(code) + 3, args);
}

// Cancelled while a stage change is pending or bit 0x2000 of the status word is set.
int GCL_ExecProc(int code, script_args *args)
{
    if (gamed_stage_request || (gamed_flags & 0x2000)) {
        printf("proc %d cancel\n", code);
        return 0;
    }
    return GCL_ExecBlock(script_find_proc(code) + 3, args);
}

int GCL_Proc(unsigned char *p)
{
    int values[8];
    script_args args;
    int code, n, type, value;
    int *v;

    code = BE16(p);
    p += 2;
    n = 0;
    v = values;
    for (;;) {
        p = GCL_GetNextValue(p, &type, &value);
        if (!type) {
            break;
        }
        if (n >= 8) {
            printf("TOO MANY ARGS PROC\n");
            *(int *)1 = 0;
        }
        n++;
        *v++ = value;
    }
    args.argc = n;
    args.argv = values;
    GCL_ExecProc(code, &args);
    return 0;
}

// File: the main block's offset (from the procedure table), the procedure table, then the blocks.
int GCL_LoadScript(unsigned char *data)
{
    unsigned char *p;
    int off;

    off = data[0] << 24 | data[1] << 16 | data[2] << 8 | data[3];
    script_loaded.procs = (unsigned short *)(data + 4);
    script_loaded.data = script_fix_procs(data + 4);
    p = (unsigned char *)script_loaded.procs + off;
    script_loaded.main = p + 4;
    // The word before the main block gives where slot 2's data starts (main + word + 4).
    func_800471D4(2, script_loaded.main + (p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]) + 4);
    return 0;
}

// Statements: 0x30 expression, 0x60 command, 0x70 procedure call, 0 end.
// return (a command giving 1) ends only this block, and leaves its arguments pushed (docs/open-items.md).
int GCL_ExecBlock(unsigned char *p, script_args *args)
{
    int *saved;
    int value;

    saved = parse_push_args(args);
    while (p) {
        switch (*p) {
        case 0x30:
            GCL_Expr(p + 2, &value);
            p++;
            p += *p;
            break;
        case 0x60:
            if (GCL_Command(p + 3) == 1) {
                return 1;
            }
            p++;
            p += (short)BE16(p);
            break;
        case 0x70:
            GCL_Proc(p + 2);
            p++;
            p += *p;
            break;
        case 0:
            parse_pop_args(saved);
            return 0;
        default:
            printf("SCRIPT COMMAND ERROR %x\n", *p);
            *(int *)1 = 0;
            break;
        }
    }
    printf("ERROR in script\n");
    *(int *)1 = 0;
    return 1;
}

void GCL_ExecScript(void)
{
    unsigned char *p;

    p = script_loaded.main;
    if (*p != 0x40) {
        printf("NOT SCRIPT DATA !!\n");
        *(int *)1 = 0;
    }
    GCL_ExecBlock(p + 3, &script_no_args);
}
