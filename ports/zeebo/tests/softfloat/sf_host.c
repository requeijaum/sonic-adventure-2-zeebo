/* Host reference: the same operand streams as sf_guest.c, computed with x86 SSE single precision (IEEE-754, round to nearest even,
 * denormals kept).  Prints one "RES op n= hash=" line per operation; the guest must print identical lines. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "sf_gen.h"
#include "sf_ops.h"

static inline float bf(uint32_t u) { float f; memcpy(&f, &u, 4); return f; }
static inline uint32_t fb(float f) { uint32_t u; memcpy(&u, &f, 4); return u; }

static inline uint32_t host_op(int op, uint32_t a, uint32_t b, uint32_t i, uint32_t lo, uint32_t hi)
{
    volatile float x = bf(a), y = bf(b);
    switch (op) {
    case OP_add: return fb(x + y);
    case OP_sub: return fb(x - y);
    case OP_rsub: return fb(y - x);
    case OP_mul: return fb(x * y);
    case OP_div: return fb(x / y);
    case OP_fcmplt: case OP_ltsf2: return x < y;
    case OP_fcmple: case OP_lesf2: return x <= y;
    case OP_fcmpgt: case OP_gtsf2: return x > y;
    case OP_fcmpge: case OP_gesf2: return x >= y;
    case OP_fcmpeq: case OP_eqsf2: return x == y;
    case OP_nesf2: return !(x == y);
    case OP_cmpsf2: return x < y ? (uint32_t)-1 : x == y ? 0 : 1;
    case OP_cfcmple: case OP_cfcmpeq: return 0x100u | (x == y ? 2u : 0u) | (x < y ? 0u : 1u);   /* Z,C: lt: C=0; eq: Z,C; gt: C; unordered: C */
    case OP_cfrcmple: return 0x100u | (y == x ? 2u : 0u) | (y < x ? 0u : 1u);
    case OP_i2f: return fb((float)(int32_t)i);
    case OP_ui2f: return fb((float)(uint32_t)i);
    case OP_l2f: return fb((float)(int64_t)(((uint64_t)hi << 32) | lo));
    case OP_ul2f: return fb((float)(((uint64_t)hi << 32) | lo));
    case OP_f2iz: {
        if (x != x) return 0;
        if (x >= 2147483648.0f) return 0x7FFFFFFFu;
        if (x <= -2147483648.0f) return 0x80000000u;
        return (uint32_t)(int32_t)x;
    }
    }
    return 0;
}

int main(int argc, char **argv)
{
    uint32_t seed = argc > 1 ? strtoul(argv[1], 0, 0) : 1;
    uint64_t iters = argc > 2 ? strtoull(argv[2], 0, 0) : 1000000;
    uint32_t h[OP_COUNT];
    uint64_t cls[5][6] = {{0}};   /* per arithmetic op: result classes zero, denormal, normal, inf, NaN, (and ties are not tracked) */
    rng_t r;
    rng_seed(&r, seed);
    for (int i = 0; i < OP_COUNT; i++) h[i] = 0x811C9DC5u;
    for (uint64_t it = 0; it < iters; it++) {
        uint32_t a, b, lo, hi, iv;
        gen_pair(&r, &a, &b);
        iv = gen_int(&r);
        gen_int64(&r, &lo, &hi);
        for (int op = 0; op < OP_COUNT; op++) {
            uint32_t v = host_op(op, a, b, iv, lo, hi);
            if (op <= OP_div) {
                uint32_t m = v & 0x7FFFFFFFu, c = m == 0 ? 0 : m < 0x00800000u ? 1 : m < 0x7F800000u ? 2 : m == 0x7F800000u ? 3 : 4;
                cls[op][c]++;
            }
            if (sf_opkind[op] == 'F') v = sf_canon_F(v);
            h[op] = sf_mix(h[op], v);
        }
    }
    if (getenv("SF_STATS"))
        for (int op = 0; op <= OP_div; op++) printf("STAT %-5s results: zero %llu denormal %llu normal %llu inf %llu nan %llu\n", sf_opname[op], (unsigned long long)cls[op][0], (unsigned long long)cls[op][1], (unsigned long long)cls[op][2], (unsigned long long)cls[op][3], (unsigned long long)cls[op][4]);
    for (int op = 0; op < OP_COUNT; op++) printf("RES %s n=%llu hash=%08x\n", sf_opname[op], (unsigned long long)iters, h[op]);
    return 0;
}
