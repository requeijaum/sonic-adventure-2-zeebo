/* Z1 selftest: ported code run on the Zeebo. No BREW header here, so the file builds on the host
 * too. Each test returns 0 where it passes. Float tests use values a binary float holds exactly. */
#include "selftest_data.h"

int prs_decompress(const void *from, void *to);

static unsigned char selftest_out[SELFTEST_TEXT_LEN + 64];

static unsigned fnv1a(const unsigned char *p, int n)
{
    unsigned h = 2166136261u;
    int i;

    for (i = 0; i < n; i++) {
        h = (h ^ p[i]) * 16777619u;
    }
    return h;
}

/* prs_decompress (ports/zeebo/src/prs_zeebo.c) on a stream made by gen_selftest.py */
int selftest_prs(void)
{
    int n = prs_decompress(selftest_prs_stream, selftest_out);

    if (n != SELFTEST_TEXT_LEN) {
        return 1;
    }
    return fnv1a(selftest_out, n) == SELFTEST_TEXT_FNV ? 0 : 2;
}

/* soft float: the compiler calls libgcc's __aeabi_fmul/fadd/fdiv, as there is no VFP */
int selftest_float(void)
{
    volatile float a = 1.5F;
    volatile float b = 2.25F;
    volatile float c = 0.125F;
    float r = a * b + c;
    float q = r / 0.5F;

    if ((int)(r * 1000.0F) != 3500) {
        return 1;
    }
    return (int)(q * 1000.0F) == 7000 ? 0 : 2;
}

/* 64-bit integer division and modulo, which the SH-4 code leans on through libgcc */
int selftest_div(void)
{
    volatile unsigned long long x = 1000000007ULL * 12345ULL + 678ULL;
    volatile unsigned long long y = 12345ULL;

    if (x / y != 1000000007ULL) {
        return 1;
    }
    return (x % y == 678ULL) ? 0 : 2;
}
