/* host test: byte01_bits (ports/zeebo/src/ta_zeebo.c) == byte01 for every float bit pattern (NaN excluded).
 * gcc -O2 -msse2 -mfpmath=sse ta_byte01_test.c && ./a.out   (functions copied from ta_zeebo.c; regenerate if they change) */
#include <stdio.h>
#include <string.h>
static unsigned char byte01(float v)
{
    if (v <= 0.0F) {
        return 0;
    }
    if (v >= 1.0F) {
        return 255;
    }
    return (unsigned char)(v * 255.0F);
}

/* the same conversion from the float's bits, in integer ops (the ARM11 has no FPU: every float compare/multiply is a library call).
 * byte01(v) = v <= 0 ? 0 : v >= 1 ? 255 : (unsigned char)(v * 255.0F), where v * 255.0F is rounded to float (nearest even) first.
 * Verified against the float version for every float bit pattern in tools/zeebo/tests (ta_byte01_test.c) */
static unsigned char byte01_bits(unsigned b)
{
    unsigned e = b >> 23, m, p, nb, low, r;
    unsigned long long pr;
    unsigned s;

    if (b >= 0x3F800000u && b < 0x80000000u) {
        return 255; /* v >= 1 (and +inf, +NaN) */
    }
    if ((b & 0x80000000u) || e == 0) {
        return 0; /* v <= 0, or denormal (v * 255 < 1) */
    }
    m = (b & 0x7FFFFFu) | 0x800000u;
    p = m * 255u; /* v * 255 = p * 2^(e - 127 - 23), p < 2^32 */
    s = 150u - e; /* the shift to the integer part, >= 24 */
    if (p >= 0x1000000u) {
        nb = 32u - (unsigned)__builtin_clz(p) - 24u;
        low = p & ((1u << nb) - 1u);
        pr = p - low;
        r = 1u << nb;
        if (low > (r >> 1) || (low == (r >> 1) && ((p >> nb) & 1u))) {
            pr += r;
        }
    } else {
        pr = p;
    }
    if (s > 32u) {
        return 0;
    }
    pr >>= s;
    return pr > 255u ? 255 : (unsigned char)pr;
}

static unsigned bits_of(float v)
{
    union {
        unsigned u;
        float f;
    } c;

    c.f = v;
    return c.u;
}

/* float compare a > b from the bits, as a total order (-0 < +0: irrelevant for the callers) */
static int gt_bits(unsigned a, unsigned b)
{
    unsigned ka = (a & 0x80000000u) ? ~a : (a | 0x80000000u);
    unsigned kb = (b & 0x80000000u) ? ~b : (b | 0x80000000u);

    return ka > kb;
}


static float F(unsigned u){float f;memcpy(&f,&u,4);return f;}
int main(void){
    unsigned long long bad=0,n=0; unsigned u=0;
    do{
        float v=F(u);
        if(v==v){
            unsigned a=byte01(v), b=byte01_bits(u);
            if(a!=b){ if(bad<10) printf("DIFF %08x float %u bits %u\n",u,a,b); bad++; }
            n++;
        }
        u++;
    }while(u);
    printf("%llu patterns, %llu differences\n",n,bad);
    return bad!=0;
}
