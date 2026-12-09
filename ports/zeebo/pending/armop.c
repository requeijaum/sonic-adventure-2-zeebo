/* micro-benchmark for armop.sh: BENCH selects the operation, run NN times */
#include <stdint.h>
#include "cnk_simple_math.h"
volatile float sa = 1.37F, sb = -2.51F, sc = 0.37F, sd = 300.1F, se = 5.5F, sf = -0.8F, sg = 17.3F;
volatile uint32_t sink;
void main(void)
{
    int i;
    for (i = 0; i < NN; i++) {
        float a = sa, b = sb, c = sc, d = sd, e = se, f = sf, g = sg, r = 0;
#if BENCH == 0
        r = a * b;
#elif BENCH == 1
        r = a + b;
#elif BENCH == 2
        r = a / b;
#elif BENCH == 3
        r = a * b + c * d + e * f + g;
#elif BENCH == 4
        r = cs_dot4(a, b, c, d, e, f, g);
#elif BENCH == 5
        r = (a * b) * c + d;
#elif BENCH == 6
        r = cs_scr(a, b, c, d);
#elif BENCH == 7
        r = cs_fma(a, b, c);
#elif BENCH == 8
        r = cs_dot3(a, b, c, d, e, f);
#elif BENCH == 9
        { float p = a * a; p = p * p; p = p * p; p = p * p; r = p * a; }
#elif BENCH == 10
        sink = cs_pow17(a);
#endif
        sink = *(uint32_t *)&r;
    }
    __asm__ volatile("mov r0, #0x18\n\tldr r1, =0x20026\n\tsvc 0x123456" ::: "r0", "r1");
}
__asm__(".global _start\n_start:\n\tldr sp, =0x01000000\n\tbl main\n1:\tb 1b\n");
