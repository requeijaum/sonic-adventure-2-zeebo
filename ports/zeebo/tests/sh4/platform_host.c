#include <stdio.h>
#include "oracle.h"

void emit(const char *tag, unsigned value)
{
    printf("%s %08x\n", tag, value);
}

int main(void)
{
    oracle_run();
    printf("DONE\n");
    return 0;
}
