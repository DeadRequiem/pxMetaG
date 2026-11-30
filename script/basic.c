// The commands every script has: if (with elseif and else options), eval, return and foreach.
#include "sdk.h"
#include "error.h"
#include "gcl.h"

int basic_if(unsigned char *top);
int basic_eval(unsigned char *top);
int basic_return(unsigned char *top);
int basic_foreach(unsigned char *top);

script_command basic_commands[4] = {
    { 0x0D86, basic_if },               // name_code("if")
    { 0x64C0, basic_eval },             // name_code("eval")
    { 0xCD3A, basic_return },           // name_code("return")
    { 0x7636, basic_foreach },          // name_code("foreach")
};

script_table basic_table = { 0, 4, basic_commands };

// if cond block, then any 'i' options (cond block) and an 'e' option (block): runs the first block whose cond is not 0.
// p is never set from top: it works only because GCL_Command keeps the same pointer in $s0. The port must set p = top.
int basic_if(unsigned char *top)
{
    unsigned char *p;
    int type, value, block;

cond:
    p = GCL_GetNextValue(p, &type, &value);
    if (type != 0x30) {
        assertion_failed("basic.c", 25);
    }
body:
    p = GCL_GetNextValue(p, &type, &block);
    if (type != 0x40) {
        assertion_failed("basic.c", 29);
    }
    if (value) {
        GCL_ExecBlock((unsigned char *)block, 0);
        return 0;
    }
    if (!GCL_GetNextValue(p, &type, &value)) {
        return 0;
    }
    if ((unsigned char)type != 0x50) {
        assertion_failed("basic.c", 38);
    }
    p = (unsigned char *)value;
    type = (short)(type >> 16);
    if (type == 'e') {
        value = 1;
        goto body;
    }
    if (type == 'i') {
        goto cond;
    }
    assertion_failed("basic.c", 51);
    return 0;
}

int basic_eval(unsigned char *top)
{
    int type, value;

    GCL_GetNextValue(top, &type, &value);
    if (type != 0x30) {
        assertion_failed("basic.c", 98);
    }
    return 0;
}

// Runs the option's block once per value, the value as its one argument. At most 16 values; not checked.
int basic_foreach(unsigned char *top)
{
    int values[16];
    script_args args;
    int type, value, n, block;
    int *v;
    unsigned char *p;

    p = top;
    v = values;
    for (;;) {
        p = GCL_GetNextValue(p, &type, &value);
        if ((unsigned char)type == 0x50) {
            break;
        }
        *v++ = value;
        if (!p) {
            assertion_failed("basic.c", 121);
        }
    }
    GCL_GetNextValue((unsigned char *)value, &type, &value);
    if (type != 0x40) {
        assertion_failed("basic.c", 126);
    }
    n = v - values;
    block = value;
    args.argc = 1;
    args.argv = values;
    for (; n > 0; n--) {
        GCL_ExecBlock((unsigned char *)block, &args);
        args.argv++;
    }
    return 0;
}

// Ends only the innermost block: inside an if or foreach body, just that body.
int basic_return(unsigned char *top)
{
    return 1;
}

void GCL_InitBasicCommands(void)
{
    GCL_AddCommMulti(&basic_table);
}
