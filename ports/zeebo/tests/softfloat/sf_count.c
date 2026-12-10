/* Dynamic instruction counts of the soft-float helpers per operand class, under qemu-system-arm with -d exec (one log line per executed
 * instruction, conditionally skipped ones included, like ports/zeebo/pending/armdyn.sh).  Each class calls one helper 64 times on
 * generated operands, bracketed by mark_<k>() calls; count.sh counts the logged instructions whose pc is outside this test program
 * (= inside the helper and its internal tails) between the two markers of a class.  Built twice: against libgcc and against
 * softfloat_arm.S (no prefix: this is also the link-order test). */
#include <stdint.h>
#include "sf_gen.h"

typedef uint32_t u32;
u32 __aeabi_fadd(u32, u32), __aeabi_fsub(u32, u32), __aeabi_fmul(u32, u32), __aeabi_fdiv(u32, u32);
u32 __aeabi_fcmplt(u32, u32), __aeabi_fcmple(u32, u32), __aeabi_fcmpgt(u32, u32), __aeabi_fcmpge(u32, u32), __aeabi_fcmpeq(u32, u32);
u32 __nesf2(u32, u32), __ltsf2(u32, u32), __gesf2(u32, u32);
u32 __aeabi_cfcmple(u32, u32);
u32 __aeabi_i2f(u32), __aeabi_f2iz(u32);
u32 sf_cf_wrap(u32 a, u32 b);

enum { ADD, SUB, MUL, DIV, LT, LE, GT, GE, EQ, NE, LTSF2, GESF2, CFLE, I2F, F2IZ };
#define NC 64
static u32 A[NC], B[NC];
static volatile u32 sink;

#define MARK(k) void mark_##k(void) { sink = k; }
MARK(0) MARK(1) MARK(2) MARK(3) MARK(4) MARK(5) MARK(6) MARK(7) MARK(8) MARK(9) MARK(10) MARK(11) MARK(12) MARK(13) MARK(14) MARK(15)
MARK(16) MARK(17) MARK(18) MARK(19) MARK(20) MARK(21) MARK(22) MARK(23) MARK(24) MARK(25) MARK(26) MARK(27) MARK(28) MARK(29) MARK(30) MARK(31)
void (*const marks[])(void) = { mark_0, mark_1, mark_2, mark_3, mark_4, mark_5, mark_6, mark_7, mark_8, mark_9, mark_10, mark_11, mark_12,
    mark_13, mark_14, mark_15, mark_16, mark_17, mark_18, mark_19, mark_20, mark_21, mark_22, mark_23, mark_24, mark_25, mark_26, mark_27,
    mark_28, mark_29, mark_30, mark_31 };

static rng_t R;
static u32 exps(int lo, int hi) { return lo + rnd(&R) % (hi - lo + 1); }
static u32 mk(u32 s, u32 e, u32 m) { return (s << 31) | (e << 23) | m; }
/* operand classes */
enum { G_SAME_NEAR, G_SAME_FAR, G_OPP_FAR, G_OPP_NEAR, G_MIXED, G_ZERO, G_MUL, G_DIV, G_CMP_POS, G_CMP_MIXED, G_CMP_NEG, G_INT, G_FLOAT };
static void gen_class(int g)
{
    for (int i = 0; i < NC; i++) {
        u32 ea = exps(122, 132), s = rnd(&R) & 1, ma = rnd(&R) & 0x7FFFFF, mb = rnd(&R) & 0x7FFFFF, d, sb = s, eb;
        u32 a, b;
        switch (g) {
        case G_SAME_NEAR: d = rnd(&R) % 3; eb = (rnd(&R) & 1) ? ea - d : ea + d; break;
        case G_SAME_FAR: d = 3 + rnd(&R) % 21; eb = ea - d; break;
        case G_OPP_FAR: d = 2 + rnd(&R) % 22; eb = ea - d; sb = !s; break;
        case G_OPP_NEAR: d = rnd(&R) % 2; eb = ea - d; sb = !s; break;
        case G_MIXED: eb = exps(122, 132); sb = rnd(&R) & 1; break;
        case G_ZERO: eb = 0; mb = 0; break;
        case G_MUL: case G_DIV: eb = exps(110, 140); sb = rnd(&R) & 1; break;
        case G_CMP_POS: s = sb = 0; eb = exps(122, 132); break;
        case G_CMP_NEG: s = sb = 1; eb = exps(122, 132); break;
        case G_CMP_MIXED: eb = exps(122, 132); sb = rnd(&R) & 1; break;
        default: eb = ea; break;
        }
        a = mk(s, ea, ma); b = mk(sb, eb, mb);
        if (g == G_INT) { a = (rnd(&R) >> (12 + rnd(&R) % 8)) * ((rnd(&R) & 1) ? 1 : -1); b = 0; }
        if (g == G_FLOAT) { a = mk(rnd(&R) & 1, exps(100, 140), ma); b = 0; }
        A[i] = a; B[i] = b;
    }
}
static void call_class(int op)
{
    u32 acc = 0;
    for (int i = 0; i < NC; i++) {
        u32 a = A[i], b = B[i];
        switch (op) {
        case ADD: acc += __aeabi_fadd(a, b); break;
        case SUB: acc += __aeabi_fsub(a, b); break;
        case MUL: acc += __aeabi_fmul(a, b); break;
        case DIV: acc += __aeabi_fdiv(a, b); break;
        case LT: acc += __aeabi_fcmplt(a, b); break;
        case LE: acc += __aeabi_fcmple(a, b); break;
        case GT: acc += __aeabi_fcmpgt(a, b); break;
        case GE: acc += __aeabi_fcmpge(a, b); break;
        case EQ: acc += __aeabi_fcmpeq(a, b); break;
        case NE: acc += __nesf2(a, b); break;
        case LTSF2: acc += __ltsf2(a, b); break;
        case GESF2: acc += __gesf2(a, b); break;
        case CFLE: acc += sf_cf_wrap(a, b); break;
        case I2F: acc += __aeabi_i2f(a); break;
        case F2IZ: acc += __aeabi_f2iz(a); break;
        }
    }
    sink = acc;
}
struct cls { const char *name; int op, gen; };
static const struct cls classes[] = {
    { "fadd same-sign, exp diff 0-2", ADD, G_SAME_NEAR },
    { "fadd same-sign, exp diff 3-23", ADD, G_SAME_FAR },
    { "fadd opposite-sign, exp diff 2-23 (no cancellation)", ADD, G_OPP_FAR },
    { "fadd opposite-sign, exp diff 0-1 (cancellation)", ADD, G_OPP_NEAR },
    { "fadd mixed signs, nearby exponents", ADD, G_MIXED },
    { "fadd x + 0.0 (zero operand)", ADD, G_ZERO },
    { "fsub mixed signs, nearby exponents", SUB, G_MIXED },
    { "fmul normal*normal (mixed signs)", MUL, G_MUL },
    { "fmul x * 0.0 (zero operand)", MUL, G_ZERO },
    { "fdiv normal/normal (mixed signs)", DIV, G_DIV },
    { "fcmplt both positive", LT, G_CMP_POS },
    { "fcmplt both negative", LT, G_CMP_NEG },
    { "fcmplt mixed signs", LT, G_CMP_MIXED },
    { "fcmple both positive", LE, G_CMP_POS },
    { "fcmpgt mixed signs", GT, G_CMP_MIXED },
    { "fcmpge both positive", GE, G_CMP_POS },
    { "fcmpeq (random equal exponents: unequal)", EQ, G_CMP_POS },
    { "__nesf2 (unequal)", NE, G_CMP_POS },
    { "__ltsf2 mixed signs", LTSF2, G_CMP_MIXED },
    { "__gesf2 both positive", GESF2, G_CMP_POS },
    { "__aeabi_cfcmple both positive", CFLE, G_CMP_POS },
    { "__aeabi_cfcmple mixed signs", CFLE, G_CMP_MIXED },
    { "__aeabi_i2f (int up to 2^20)", I2F, G_INT },
    { "__aeabi_f2iz (|x| < 2^13..2^14)", F2IZ, G_FLOAT },
};
int main(void)
{
    rng_seed(&R, 5);
    for (int k = 0; k < (int)(sizeof(classes) / sizeof(classes[0])); k++) {
        gen_class(classes[k].gen);
        marks[k]();
        call_class(classes[k].op);
        marks[k]();
    }
    __asm__ volatile("mov r0, #0x18\n\tmov r1, #0x20000\n\torr r1, r1, #0x26\n\tsvc 0x123456" ::: "r0", "r1");
    return 0;
}
__asm__(".global _start\n_start:\n\tldr sp, =0x01000000\n\tbl main\n1:\tb 1b\n");
