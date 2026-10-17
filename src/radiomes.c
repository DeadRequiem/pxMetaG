// Radio messages. Only radiomes_set_memory is in C so far; the rest of the file is still assembly.
#include "sdk.h"

char *func_80049680(int *out);
void func_80050960(int a, char *b);

// func_80049680's number and string, printed and given to radiomem.c's func_80050960: most likely into the
// radio memory, as the script's radio m option does.
void radiomes_set_memory(void)
{
    int n;
    char *s;

    s = func_80049680(&n);
    printf("set %d %s\n", n, s);
    func_80050960(n, s);
}
