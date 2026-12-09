/* The oracle harness's one interface for a case (cases/*.c): portable, no libc, no tree header. The same
 * case runs against the Dreamcast build's SH-4 objects under qemu (platform_sh4.c) and against the Zeebo's
 * C bodies on the host (platform_host.c); oracle.py compares what emit() printed on each. */
#ifndef ORACLE_H
#define ORACLE_H
/* print "tag value" for a 32-bit pattern */
void emit(const char *tag, unsigned value);
static inline unsigned fbits(float f)
{
    union { float f; unsigned u; } c;
    c.f = f;
    return c.u;
}
static inline float bitsf(unsigned u)
{
    union { float f; unsigned u; } c;
    c.u = u;
    return c.f;
}
/* a small deterministic generator: the same numbers on both sides */
static unsigned oracle_seed = 12345u;
static inline unsigned rnd(void)
{
    oracle_seed = oracle_seed * 1664525u + 1013904223u;
    return oracle_seed >> 8;
}
/* a float in [-range, range] on a grid of 1/64: exact in binary, so the SH-4 (which rounds toward zero as the
 * Dreamcast sets it) and the host (to nearest) start every case from the same inputs */
static inline float rndf(float range)
{
    int span = (int)(range * 64.0F);

    return (float)((int)(rnd() % (unsigned)(2 * span + 1)) - span) * 0.015625F;
}
void oracle_run(void);
#endif
