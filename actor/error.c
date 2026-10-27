// Assertion handler + error prints. A failed check stops the game by writing to address 1 (address error).
// print_error/fatal_error take three values and pass them on as they are; error.h declares them with "..."
// so callers can pass fewer.

#include "sdk.h"

void assertion_failed(char *file, int line)
{
    printf("Assertion failed: %s, line %d\n", file, line);
    *(int *)1 = 0;
}

void print_error(char *format, int a, int b, int c)
{
    printf(format, a, b, c);
}

void fatal_error(char *format, int a, int b, int c)
{
    print_error(format, a, b, c);
    *(int *)1 = 0;
}
