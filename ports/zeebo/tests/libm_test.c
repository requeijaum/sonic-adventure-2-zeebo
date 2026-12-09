/* sqrtf, sinf, cosf of ports/zeebo/src/libm_zeebo.c against the host's libm, as the largest error in ulps (and
 * absolute, near the zeros of sin and cos).
 *   cc -O2 -fno-builtin -Dsqrtf=zsqrtf -Dsinf=zsinf -Dcosf=zcosf -c -o /tmp/lz.o ports/zeebo/src/libm_zeebo.c
 *   cc -O2 -o /tmp/libm_test ports/zeebo/tests/libm_test.c /tmp/lz.o -lm && /tmp/libm_test */
#include <math.h>
#include <stdio.h>
#include <string.h>

float zsqrtf(float);
float zsinf(float);
float zcosf(float);

static long ulps(float a, float b)
{
    int x;
    int y;

    memcpy(&x, &a, 4);
    memcpy(&y, &b, 4);
    if (x < 0) x = 0x80000000 - x;
    if (y < 0) y = 0x80000000 - y;
    return x > y ? x - y : y - x;
}

int main(void)
{
    long ws = 0, wsin = 0, wcos = 0;
    double wsa = 0, wca = 0;
    int i;

    for (i = 1; i < 2000000; i++) {
        float x = (float)i * 0.37F;
        long d = ulps(zsqrtf(x), sqrtf(x));
        if (d > ws) ws = d;
    }
    for (i = -300000; i < 300000; i++) {
        float x = (float)i * 0.0173F;
        double e1 = fabs((double)zsinf(x) - sin((double)x));
        double e2 = fabs((double)zcosf(x) - cos((double)x));
        if (e1 > wsa) wsa = e1;
        if (e2 > wca) wca = e2;
        if (fabsf(sinf(x)) > 0.1F) { long d = ulps(zsinf(x), sinf(x)); if (d > wsin) wsin = d; }
        if (fabsf(cosf(x)) > 0.1F) { long d = ulps(zcosf(x), cosf(x)); if (d > wcos) wcos = d; }
    }
    printf("sqrtf max %ld ulps; sinf max %ld ulps (|y|>0.1), abs %.3g; cosf max %ld ulps, abs %.3g\n", ws, wsin, wsa, wcos, wca);
    return 0;
}
