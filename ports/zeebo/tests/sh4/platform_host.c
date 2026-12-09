#include <fenv.h>
#include <stdio.h>
#include "oracle.h"

void emit(const char *tag, unsigned value)
{
    printf("%s %08x\n", tag, value);
}

/* the Dreamcast's FPSCR (0x00040001) rounds toward zero: so does the host here, or every case would show
 * the one-ulp noise of the two rounding modes instead of the difference between the two bodies */
int main(void)
{
    fesetround(FE_TOWARDZERO);
    oracle_run();
    printf("DONE\n");
    return 0;
}
