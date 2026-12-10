/* Guest test program: runs on a bare-metal ARM1136 under qemu-system-arm (versatilepb). For every operation it computes the result with
 * the new code (symbols prefixed nf_, see softfloat_arm.S -DSF_PFX=nf_) and with libgcc, compares them (NaN-ness only for NaNs) and
 * hashes the new result; sf_host.c computes the same stream with x86 SSE, the hashes must be equal.
 * Built with -DSEED=<n> -DITERS=<n>. */
#include <stdint.h>
#include "sf_gen.h"
#include "sf_ops.h"

typedef uint32_t u32;
#define UART0 (*(volatile u32 *)0x101f1000)

#define DECL2(n) u32 n(u32, u32); u32 nf_##n(u32, u32);
DECL2(__aeabi_fadd) DECL2(__aeabi_fsub) DECL2(__aeabi_frsub) DECL2(__aeabi_fmul) DECL2(__aeabi_fdiv)
DECL2(__aeabi_fcmplt) DECL2(__aeabi_fcmple) DECL2(__aeabi_fcmpgt) DECL2(__aeabi_fcmpge) DECL2(__aeabi_fcmpeq)
DECL2(__ltsf2) DECL2(__lesf2) DECL2(__gtsf2) DECL2(__gesf2) DECL2(__eqsf2) DECL2(__nesf2) DECL2(__cmpsf2)
DECL2(__aeabi_cfcmple) DECL2(__aeabi_cfcmpeq) DECL2(__aeabi_cfrcmple)
u32 __aeabi_i2f(u32); u32 nf___aeabi_i2f(u32); u32 __aeabi_ui2f(u32); u32 nf___aeabi_ui2f(u32);
u32 __aeabi_l2f(u32, u32); u32 nf___aeabi_l2f(u32, u32); u32 __aeabi_ul2f(u32, u32); u32 nf___aeabi_ul2f(u32, u32);
u32 __aeabi_f2iz(u32); u32 nf___aeabi_f2iz(u32);
u32 sf_cflags(void *fn, u32 a, u32 b);      /* sf_guest_asm.S: flags (Z<<1|C) | 0x100 if r0-r3 were preserved */

static void putc_(int c) { UART0 = (u32)c; }
static void puts_(const char *s) { while (*s) putc_(*s++); }
static void puthex(u32 v) { for (int i = 28; i >= 0; i -= 4) putc_("0123456789abcdef"[(v >> i) & 15]); }

#define IS_NEW 1
static u32 run(int op, int use_new, u32 a, u32 b, u32 iv, u32 lo, u32 hi)
{
    int n = use_new;
    switch (op) {
    case OP_add: return n ? nf___aeabi_fadd(a, b) : __aeabi_fadd(a, b);
    case OP_sub: return n ? nf___aeabi_fsub(a, b) : __aeabi_fsub(a, b);
    case OP_rsub: return n ? nf___aeabi_frsub(a, b) : __aeabi_frsub(a, b);
    case OP_mul: return n ? nf___aeabi_fmul(a, b) : __aeabi_fmul(a, b);
    case OP_div: return n ? nf___aeabi_fdiv(a, b) : __aeabi_fdiv(a, b);
    case OP_fcmplt: return (n ? nf___aeabi_fcmplt(a, b) : __aeabi_fcmplt(a, b)) != 0;
    case OP_fcmple: return (n ? nf___aeabi_fcmple(a, b) : __aeabi_fcmple(a, b)) != 0;
    case OP_fcmpgt: return (n ? nf___aeabi_fcmpgt(a, b) : __aeabi_fcmpgt(a, b)) != 0;
    case OP_fcmpge: return (n ? nf___aeabi_fcmpge(a, b) : __aeabi_fcmpge(a, b)) != 0;
    case OP_fcmpeq: return (n ? nf___aeabi_fcmpeq(a, b) : __aeabi_fcmpeq(a, b)) != 0;
    case OP_ltsf2: return (int)(n ? nf___ltsf2(a, b) : __ltsf2(a, b)) < 0;
    case OP_lesf2: return (int)(n ? nf___lesf2(a, b) : __lesf2(a, b)) <= 0;
    case OP_gtsf2: return (int)(n ? nf___gtsf2(a, b) : __gtsf2(a, b)) > 0;
    case OP_gesf2: return (int)(n ? nf___gesf2(a, b) : __gesf2(a, b)) >= 0;
    case OP_eqsf2: return (n ? nf___eqsf2(a, b) : __eqsf2(a, b)) == 0;
    case OP_nesf2: return (n ? nf___nesf2(a, b) : __nesf2(a, b)) != 0;
    case OP_cmpsf2: { int r = (int)(n ? nf___cmpsf2(a, b) : __cmpsf2(a, b)); return r < 0 ? (u32)-1 : r > 0; }
    case OP_cfcmple: return n ? sf_cflags(nf___aeabi_cfcmple, a, b) : (sf_cflags(__aeabi_cfcmple, a, b) | 0x100);
    case OP_cfcmpeq: return n ? sf_cflags(nf___aeabi_cfcmpeq, a, b) : (sf_cflags(__aeabi_cfcmpeq, a, b) | 0x100);
    case OP_cfrcmple: return n ? sf_cflags(nf___aeabi_cfrcmple, a, b) : (sf_cflags(__aeabi_cfrcmple, a, b) | 0x100);
    case OP_i2f: return n ? nf___aeabi_i2f(iv) : __aeabi_i2f(iv);
    case OP_ui2f: return n ? nf___aeabi_ui2f(iv) : __aeabi_ui2f(iv);
    case OP_l2f: return n ? nf___aeabi_l2f(lo, hi) : __aeabi_l2f(lo, hi);
    case OP_ul2f: return n ? nf___aeabi_ul2f(lo, hi) : __aeabi_ul2f(lo, hi);
    case OP_f2iz: return n ? nf___aeabi_f2iz(a) : __aeabi_f2iz(a);
    }
    return 0;
}

int main(void)
{
    u32 h[OP_COUNT], bad[OP_COUNT];
    rng_t r;
    rng_seed(&r, SEED);
    for (int i = 0; i < OP_COUNT; i++) { h[i] = 0x811C9DC5u; bad[i] = 0; }
    for (u32 it = 0; it < ITERS; it++) {
        u32 a, b, lo, hi, iv;
        gen_pair(&r, &a, &b);
        iv = gen_int(&r);
        gen_int64(&r, &lo, &hi);
        for (int op = 0; op < OP_COUNT; op++) {
            u32 v = run(op, 1, a, b, iv, lo, hi), w = run(op, 0, a, b, iv, lo, hi);
            if (sf_opkind[op] == 'F') { v = sf_canon_F(v); w = sf_canon_F(w); }
            if (v != w) {
                if (++bad[op] <= 6) {
                    puts_("MISMATCH "); puts_(sf_opname[op]); puts_(" a="); puthex(a); puts_(" b="); puthex(b); puts_(" i="); puthex(iv);
                    puts_(" lo="); puthex(lo); puts_(" hi="); puthex(hi); puts_(" new="); puthex(v); puts_(" libgcc="); puthex(w); putc_('\n');
                }
            }
            h[op] = sf_mix(h[op], v);
        }
    }
    for (int op = 0; op < OP_COUNT; op++) {
        puts_("RES "); puts_(sf_opname[op]); puts_(" n="); { u32 n = ITERS, d = 1000000000; int started = 0; for (; d; d /= 10) { u32 q = n / d; n -= q * d; if (q || started || d == 1) { putc_('0' + q); started = 1; } } }
        puts_(" hash="); puthex(h[op]); puts_("\n");
    }
    for (int op = 0; op < OP_COUNT; op++) { puts_("BAD "); puts_(sf_opname[op]); putc_(' '); puthex(bad[op]); putc_('\n'); }
    __asm__ volatile("mov r0, #0x18\n\tmov r1, #0x20000\n\torr r1, r1, #0x26\n\tsvc 0x123456" ::: "r0", "r1");
    return 0;
}
__asm__(".global _start\n_start:\n\tldr sp, =0x01000000\n\tbl main\n1:\tb 1b\n");
