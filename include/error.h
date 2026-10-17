#ifndef ERROR_H
#define ERROR_H

void assertion_failed(char *file, int line);
// Defined with three int values (error.c); declared variadic so callers can pass fewer.
void print_error(char *format, ...);
void fatal_error(char *format, ...);

#endif
