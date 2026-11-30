// Script expressions: postfix code worked out on a stack in the scratchpad (0x1F800200).
#include "sdk.h"
#include "error.h"
#include "gcl.h"

typedef struct {
    int value;
    unsigned char *var;                 // the value's code, which assignment writes through; 0 for a result
} expr_entry;

#define EXPR_STACK ((expr_entry *)getScratchAddr(128))

int expr_op(int op, int a, int b)
{
    switch (op) {
    case 1:
        return -b;
    case 2:
        return !b;
    case 3:
        return ~b;
    case 4:
        return a + b;
    case 5:
        return a - b;
    case 6:
        return a * b;
    case 7:
        return a / b;
    case 8:
        return a % b;
    case 9:
        return a == b;
    case 10:
        return a != b;
    case 11:
        return a < b;
    case 12:
        return a <= b;
    case 13:
        return a > b;
    case 14:
        return a >= b;
    case 15:
        return a | b;
    case 16:
        return a & b;
    case 17:
        return a ^ b;
    case 18:
        return a || b;
    case 19:
        return a && b;
    }
    return 0;
}

// Every operator takes the top two entries, the unary ones too (they ignore the first).
int GCL_Expr(unsigned char *expr, int *out)
{
    expr_entry *top;
    unsigned char *p;
    int type, value, op;

    top = EXPR_STACK;
    p = expr;
    for (;;) {
        type = *p;
        if (type == 0x31) {
            op = p[1];
            if (op == 0) {
                if (out) {
                    *out = top[-1].value;
                }
                return top[-1].value;
            }
            if (op == 20) {
                if (!top[-2].var) {
                    assertion_failed("expr.c", 91);
                }
                GCL_SetVar(top[-2].var, top[-1].value);
                top[-2].value = top[-1].value;
            } else {
                top[-2].value = expr_op(op, top[-2].value, top[-1].value);
                top[-2].var = 0;
            }
            top--;
            p += 2;
        } else {
            top->var = p;
            p = GCL_GetNextValue(p, &type, &value);
            top->value = value;
            top++;
        }
    }
}
