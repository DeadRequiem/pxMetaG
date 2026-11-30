// Reading script values (GCL_GetNextValue), the procedure argument stack, the command option stack, and the
// reader's place.
#include "sdk.h"
#include "error.h"
#include "gcl.h"

int *parse_arg_sp;
unsigned char **parse_options_sp;
unsigned char *parse_arg_top;           // where the next value is read

int parse_args[32];                     // per running procedure: its arguments, last first, then their count
unsigned char *parse_options[8];        // where each running command's options begin

void GCL_SetArgTop(unsigned char *p)
{
    parse_arg_top = p;
}

// Returns the code after the value, 0 at the end (kind 0). Kinds: 1 signed halfword, 2-4 byte, 6 and 8 halfword,
// 7 string (address), 9 and 10 word, 0x1T variable (kind T), 0x20 procedure argument (given as kind 1),
// 0x30 expression, 0x40 block (address), 0x50 option (its letter in bits 16-23, the address of its values).
unsigned char *GCL_GetNextValue(unsigned char *top, int *type, int *value)
{
    unsigned char *p;
    int c;

    p = top;
    c = *p++;
    if ((c & 0xF0) == 0x10) {
        return GCL_GetVar(top, type, value);
    }
    *type = c;
    switch (c) {
    case 0:
        p = 0;
        break;
    case 1:
        *value = (short)(p[0] << 8 | p[1]);
        p += 2;
        break;
    case 9:
    case 10:
        *value = p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3];
        p += 4;
        break;
    case 6:
    case 8:
        *value = (unsigned short)(p[0] << 8 | p[1]);
        p += 2;
        break;
    case 2:
    case 3:
    case 4:
        *value = *p++;
        break;
    case 7:
        *value = (int)(p + 1);
        p += *p + 1;
        break;
    case 0x20:
        *value = parse_arg(*p++);
        *type = 1;
        break;
    case 0x40:
        *value = (int)(p + 2);
        p += (short)(p[0] << 8 | p[1]);
        break;
    case 0x30:
        *value = GCL_Expr(p + 1, value);
        p += *p;
        break;
    case 0x50:
        *type |= p[0] << 16;
        *value = (int)(p + 2);
        p += p[1] + 1;
        break;
    default:
        printf("GCL:WRONG CODE %x\n", c);
        *(int *)1 = 0;
        break;
    }
    parse_arg_top = p;
    return p;
}

void parse_reset_args(void)
{
    parse_arg_sp = parse_args;
}

int *parse_push_args(script_args *args)
{
    int *saved, *v;
    int n, i;

    if (!args) {
        return 0;
    }
    n = args->argc;
    v = &args->argv[n - 1];
    saved = parse_arg_sp;
    for (i = n; i > 0; i--) {
        *parse_arg_sp++ = *v--;
    }
    *parse_arg_sp++ = args->argc;
    if (parse_arg_sp > &parse_args[32]) {
        assertion_failed("parse.c", 121);
    }
    return saved;
}

void parse_pop_args(int *saved)
{
    if (saved) {
        parse_arg_sp = saved;
    }
}

// n counts from 1.
int parse_arg(int n)
{
    if (parse_arg_sp <= parse_args) {
        assertion_failed("parse.c", 136);
    }
    if (parse_arg_sp[-1] < n) {
        assertion_failed("parse.c", 137);
    }
    return parse_arg_sp[~n];
}

void parse_reset_options(void)
{
    parse_options_sp = parse_options;
}

void parse_push_options(unsigned char *p)
{
    *parse_options_sp++ = p;
    if (parse_options_sp > &parse_options[8]) {
        assertion_failed("parse.c", 155);
    }
}

void parse_pop_options(void)
{
    if (--parse_options_sp < parse_options) {
        assertion_failed("parse.c", 161);
    }
}

unsigned char *GCL_GetOption(char c)
{
    unsigned char *p;
    int type, value;

    p = parse_options_sp[-1];
    for (;;) {
        p = GCL_GetNextValue(p, &type, &value);
        if (!type) {
            return 0;
        }
        if ((type & 0xFF) == 0x50 && (type >> 16) == c) {
            parse_arg_top = (unsigned char *)value;
            return (unsigned char *)value;
        }
    }
}

int parse_int(unsigned char *p)
{
    int type, value;

    if (!p) {
        assertion_failed("parse.c", 187);
    }
    parse_arg_top = GCL_GetNextValue(p, &type, &value);
    return value;
}

int parse_vector(unsigned char *p, short *out)
{
    int type, value, i;

    if (!p) {
        assertion_failed("parse.c", 198);
    }
    for (i = 0; i < 3; i++) {
        p = GCL_GetNextValue(p, &type, &value);
        out[i] = value;
    }
    parse_arg_top = p;
    return 0;
}

char *parse_string(unsigned char *p)
{
    int type, value;

    parse_arg_top = GCL_GetNextValue(p, &type, &value);
    if (!parse_arg_top) {
        return 0;
    }
    if (type != 7) {
        assertion_failed("parse.c", 216);
    }
    return (char *)value;
}

// 0 when the next code is the end or an option.
unsigned char *parse_next(void)
{
    unsigned char *p;

    p = parse_arg_top;
    if (*p == 0 || *p == 0x50) {
        return 0;
    }
    return p;
}

int parse_next_int(void)
{
    return parse_int(parse_next());
}

int parse_next_vector(short *out)
{
    return parse_vector(parse_next(), out);
}

void parse_skip(unsigned char *p)
{
    int type, value;

    do {
        p = GCL_GetNextValue(p, &type, &value);
    } while (type);
}

void GCL_ParseInit(void)
{
    parse_reset_args();
    parse_reset_options();
}
