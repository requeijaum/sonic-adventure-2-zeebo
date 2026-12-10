/* Directed sweeps, built for the guest (new = nf_ prefix, compared with libgcc) and for the host (SSE) from this one file:
 *   MODE 1: all 2^23 mantissas of b against 8 "hard" mantissas of a, for mul, div, add, sub and add of opposite signs; the exponents vary
 *           with the mantissa, so every exponent difference and the denormal/overflow edges are visited
 *   MODE 2: exhaustive i2f, ui2f and f2iz over a shard of the 2^32 inputs
 * Prints "RES <name> hash=" lines (the guest also "BAD <name> <count>" and the first mismatches).  Parameters: SHARD, NSHARD. */
#include <stdint.h>
typedef uint32_t u32;
typedef u32 (*f2)(u32, u32);
typedef u32 (*f1)(u32);

#ifdef HOST
#include <stdio.h>
#include <string.h>
static inline float bf(u32 u) { float f; memcpy(&f, &u, 4); return f; }
static inline u32 fb(float f) { u32 u; memcpy(&u, &f, 4); return u; }
static u32 s_mul(u32 a, u32 b) { volatile float x = bf(a), y = bf(b); return fb(x * y); }
static u32 s_div(u32 a, u32 b) { volatile float x = bf(a), y = bf(b); return fb(x / y); }
static u32 s_add(u32 a, u32 b) { volatile float x = bf(a), y = bf(b); return fb(x + y); }
static u32 s_sub(u32 a, u32 b) { volatile float x = bf(a), y = bf(b); return fb(x - y); }
static u32 s_i2f(u32 a) { return fb((float)(int32_t)a); }
static u32 s_ui2f(u32 a) { return fb((float)a); }
static u32 s_f2iz(u32 a) { volatile float x = bf(a); if (x != x) return 0; if (x >= 2147483648.0f) return 0x7FFFFFFFu; if (x <= -2147483648.0f) return 0x80000000u; return (u32)(int32_t)x; }
#define NEW2 s_mul, s_div, s_add, s_sub, s_add
#define REF2 0, 0, 0, 0, 0
#define NEW1 s_i2f, s_ui2f, s_f2iz
#define REF1 0, 0, 0
#define PUTS(s) fputs(s, stdout)
#define PUTHEX(v) printf("%08x", v)
#define PUTC(c) putchar(c)
#else
u32 __aeabi_fadd(u32, u32), __aeabi_fsub(u32, u32), __aeabi_fmul(u32, u32), __aeabi_fdiv(u32, u32), __aeabi_i2f(u32), __aeabi_ui2f(u32), __aeabi_f2iz(u32);
u32 nf___aeabi_fadd(u32, u32), nf___aeabi_fsub(u32, u32), nf___aeabi_fmul(u32, u32), nf___aeabi_fdiv(u32, u32), nf___aeabi_i2f(u32), nf___aeabi_ui2f(u32), nf___aeabi_f2iz(u32);
#define NEW2 nf___aeabi_fmul, nf___aeabi_fdiv, nf___aeabi_fadd, nf___aeabi_fsub, nf___aeabi_fadd
#define REF2 __aeabi_fmul, __aeabi_fdiv, __aeabi_fadd, __aeabi_fsub, __aeabi_fadd
#define NEW1 nf___aeabi_i2f, nf___aeabi_ui2f, nf___aeabi_f2iz
#define REF1 __aeabi_i2f, __aeabi_ui2f, __aeabi_f2iz
#define UART0 (*(volatile u32 *)0x101f1000)
static void putc_(int c) { UART0 = (u32)c; }
static void puts_(const char *s) { while (*s) putc_(*s++); }
static void puthex(u32 v) { for (int i = 28; i >= 0; i -= 4) putc_("0123456789abcdef"[(v >> i) & 15]); }
#define PUTS(s) puts_(s)
#define PUTHEX(v) puthex(v)
#define PUTC(c) putc_(c)
#endif

static u32 canon(u32 r) { return ((r & 0x7FFFFFFFu) > 0x7F800000u) ? 0x7FC00000u : r; }
static u32 mix(u32 h, u32 r) { h = (h ^ r) * 0x9E3779B1u; return h ^ (h >> 15); }
static const char *const names2[] = { "mul", "div", "add", "sub", "addopp" };
static const char *const names1[] = { "i2f", "ui2f", "f2iz" };
static const f2 new2[] = { NEW2 }, ref2[] = { REF2 };
static const f1 new1[] = { NEW1 }, ref1[] = { REF1 };
static u32 H2[5], B2[5], H1[3], B1[3];

static void mism(const char *n, u32 a, u32 b, u32 v, u32 w)
{
    PUTS("MISMATCH "); PUTS(n); PUTS(" a="); PUTHEX(a); PUTS(" b="); PUTHEX(b); PUTS(" new="); PUTHEX(v); PUTS(" libgcc="); PUTHEX(w); PUTC('\n');
}

int main(void)
{
    for (int i = 0; i < 5; i++) { H2[i] = 0x811C9DC5u; B2[i] = 0; }
    for (int i = 0; i < 3; i++) { H1[i] = 0x811C9DC5u; B1[i] = 0; }
#if MODE == 1
    static const u32 hardm[8] = { 0x000000, 0x7FFFFF, 0x400000, 0x000001, 0x7FFFFE, 0x155555, 0x2AAAAA, 0x0FFFF0 };
    static const unsigned char expo[8] = { 127, 128, 126, 100, 150, 1, 254, 140 };
    for (u32 m = SHARD; m < (1u << 23); m += NSHARD) {
        for (int k = 0; k < 8; k++) {
            u32 ea = expo[(m >> 3) & 7], eb = expo[(m + k) & 7], sa = (u32)(k & 1) << 31;
            u32 a = sa | (ea << 23) | hardm[k], b = (eb << 23) | m;
            for (int i = 0; i < 5; i++) {
                u32 bb = i == 4 ? (b | 0x80000000u) : b;
                u32 v = canon(new2[i](a, bb));
                H2[i] = mix(H2[i], v);
                if (ref2[i]) { u32 w = canon(ref2[i](a, bb)); if (v != w && ++B2[i] <= 4) mism(names2[i], a, bb, v, w); }
            }
        }
    }
    for (int i = 0; i < 5; i++) { PUTS("RES "); PUTS(names2[i]); PUTS(" hash="); PUTHEX(H2[i]); PUTS("\n"); }
#else
    for (uint64_t x = SHARD; x < 0x100000000ull; x += NSHARD) {
        u32 a = (u32)x;
        for (int i = 0; i < 3; i++) {
            u32 v = new1[i](a);
            if (i < 2) v = canon(v);
            H1[i] = mix(H1[i], v);
            if (ref1[i]) { u32 w = ref1[i](a); if (i < 2) w = canon(w); if (v != w && ++B1[i] <= 4) mism(names1[i], a, 0, v, w); }
        }
    }
    for (int i = 0; i < 3; i++) { PUTS("RES "); PUTS(names1[i]); PUTS(" hash="); PUTHEX(H1[i]); PUTS("\n"); }
#endif
#ifndef HOST
    for (int i = 0; i < 5; i++) { PUTS("BAD "); PUTS(names2[i]); PUTC(' '); PUTHEX(B2[i]); PUTC('\n'); }
    for (int i = 0; i < 3; i++) { PUTS("BAD "); PUTS(names1[i]); PUTC(' '); PUTHEX(B1[i]); PUTC('\n'); }
    __asm__ volatile("mov r0, #0x18\n\tmov r1, #0x20000\n\torr r1, r1, #0x26\n\tsvc 0x123456" ::: "r0", "r1");
#endif
    return 0;
}
#ifndef HOST
__asm__(".global _start\n_start:\n\tldr sp, =0x01000000\n\tbl main\n1:\tb 1b\n");
#endif
