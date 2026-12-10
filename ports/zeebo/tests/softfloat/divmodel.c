/* Host model of the Newton reciprocal used by fdiv in softfloat_arm.S: checks, for every 24-bit divisor, that every
 * step stays non-negative and that floor(A*2^25/B) - q_est is 0 or 1 (A: extremes + random). */
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#ifndef BIAS1
#define BIAS1 0   /* what softfloat_arm.S does: no bias after the first Newton step ... */
#define BIAS2 4   /* ... and R -= 4 after the second */
#endif
static uint32_t tab[256];
int main(void) {
    for (int i = 128; i < 256; i++) tab[i] = (uint32_t)(((uint64_t)1 << 31) * 128 / (i + 1));
    uint64_t s = 88172645463325252ull; int bad = 0, worst_lo = 0, worst_hi = 0;
    for (uint32_t B = 1u << 23; B < (1u << 24); B++) {
        uint32_t Bn = B << 8, R = tab[Bn >> 24];
        for (int it = 0; it < 2; it++) {
            uint32_t P = (uint32_t)(((uint64_t)Bn * R) >> 32);
            if (P > (1u << 30)) { printf("P overflow B=%x it=%d\n", B, it); bad++; break; }
            uint32_t eps = (1u << 30) - P;
            uint64_t prod = (uint64_t)R * eps;
            R = R + (uint32_t)(prod >> 30) - (it ? BIAS2 : BIAS1);
        }
        uint32_t As[6] = {1u << 23, (1u << 24) - 1, B, B - 1 > (1u << 23) ? B - 1 : B, 0, 0};
        for (int k = 4; k < 6; k++) { s ^= s << 13; s ^= s >> 7; s ^= s << 17; As[k] = (1u << 23) + (s % (1u << 23)); }
        for (int k = 0; k < 6; k++) {
            uint64_t A = As[k]; uint32_t q = (uint32_t)((A * R) >> 29);
            int64_t qt = (int64_t)((A << 25) / B); int d = (int)(qt - q);
            if (d < worst_lo) worst_lo = d; if (d > worst_hi) worst_hi = d;
            if (d < 0 || d > 1) bad++;
        }
    }
    printf("bad=%d d range [%d,%d]\n", bad, worst_lo, worst_hi);
    return bad != 0;
}
