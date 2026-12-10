@ softfloat_arm.S - hand-tuned ARMv6 (ARM1136J-S, no VFP, ARM state) replacements for the libgcc single-precision soft-float helpers.
@
@ Drop-in: same symbols and calling convention (AAPCS soft-float: args r0/r1, result r0; the cf* routines return flags and preserve every
@ register but ip/lr/cpsr), IEEE-754 binary32, round-to-nearest-even, exact denormals (no flush-to-zero), inf and NaN (a NaN result is the
@ default quiet NaN 0x7FC00000; the payload of an input NaN is not propagated).  Verified bit-exact against x86 SSE and against libgcc under
@ qemu-system-arm: see ports/zeebo/tests/softfloat/.
@
@ Every symbol of the libgcc archive members _arm_addsubsf3, _arm_muldivsf3, _arm_cmpsf2 and _arm_fixsfsi is defined here, so linking this
@ object ahead of -lgcc never pulls those members (no duplicate definitions).  __aeabi_fcmpun/__unordsf2, __aeabi_f2uiz, __aeabi_fneg ...
@ still come from libgcc.
@
@ How the common paths are kept short:
@  * both exponents of a normal-operand fast path are range-checked with 5 instructions (on u = x<<1, whose top byte is the exponent);
@    zero/denormal/inf/NaN/extreme exponents branch to an exact, generic slow path;
@  * mul: UMULL of A = (a<<8 | 1<<31) by B = (b & 0xFFFFFF | 1<<23) leaves the 24-bit mantissa in RdHi and the whole rounding remainder in
@    RdLo, so round-to-nearest-even is movs/sbcs/adc (SBCS with C = lsb leaves "remainder > half, or == half and lsb odd" in the carry);
@  * add/sub: operands ordered by magnitude, the smaller mantissa shifted into a 64-bit hi:lo with register shifts (shift counts >= 32 give 0
@    and so drop only bits far below half an ulp), the exponent/sign of the result is the integer sum r0 - X + F;
@  * div: 128-entry seed table + 2 Newton-Raphson steps (UMULL) give an under-estimated reciprocal; q = floor(A*2^25/B) is corrected once
@    from an exact 32-bit remainder (mul/rsb) so the rounding is exact;
@  * compares: sign-magnitude on the raw bits, NaN/inf checked up front, only ip is touched by the cf* variants.
@
@ Build with -DSF_PFX=nf_ to give every symbol a prefix (the test harness links the new code next to libgcc and compares them).

        .syntax unified
        .arch   armv6
        .arm
        .text

#ifndef SF_PFX
#define SF_PFX
#endif
#define SF_C2(a, b) a##b
#define SF_C(a, b) SF_C2(a, b)
#define N(x) SF_C(SF_PFX, x)

        .macro  GLOB name
        .global \name
        .type   \name, %function
\name:
        .endm

        .align  2
@ ---------------------------------------------------------------------------------------------------------------------------------
@ tails shared by the slow paths (all end in bx lr)
@ ---------------------------------------------------------------------------------------------------------------------------------
.Lret_nan:
        mov     r0, #0x7F000000
        orr     r0, r0, #0x00C00000          @ 0x7FC00000
        bx      lr
.Lret_sign:                                  @ r12 = sign bit only: +-0
        mov     r0, r12
        bx      lr
.Linf_sign:                                  @ r12 = sign bit only: +-inf
        orr     r0, r12, #0x7F000000
        orr     r0, r0, #0x00800000
        bx      lr

@ .Lunpack: r0 = finite non-zero float -> r0 = M (bit 31 set; value = M * 2^(e-158)), r1 = e (<= 0 for denormals); clobbers r2
.Lunpack:
        mov     r1, r0, lsl #1
        mov     r1, r1, lsr #24
        mov     r0, r0, lsl #8
        cmp     r1, #0
        orrne   r0, r0, #0x80000000
        bxne    lr
        clz     r2, r0
        mov     r0, r0, lsl r2
        rsb     r1, r2, #1
        bx      lr

@ .Lpack: round and pack. r0 = M (bit 31 set), r1 = sticky (non-zero: bits below M), r2 = e (value = M*2^(e-158), any integer),
@ r3 = sign (bit 31 only).  Result in r0, returns through lr; clobbers r1-r3, r12.
.Lpack:
        sub     r12, r2, #1
        cmp     r12, #254
        bhs     .Lpk_ex
        cmp     r1, #1                       @ C = sticky != 0
        movslo  r1, r0, lsr #9               @ else C = lsb of the mantissa
        mov     r1, r0, lsl #24
        sbcs    r1, r1, #0x80000000          @ C = round up (to nearest, ties to even)
        mov     r0, r0, lsr #8
        adc     r0, r0, r12, lsl #23         @ + (e-1)<<23 (the hidden bit adds the missing 1) + round-up
        orr     r0, r0, r3
        bx      lr
.Lpk_ex:
        cmp     r2, #0
        bgt     .Lpk_inf                     @ e >= 255: overflow
        rsb     r12, r2, #9                  @ denormal: shift right by s = 9 - e
        cmp     r12, #33
        movhi   r0, r3                       @ below half of the smallest denormal: +-0
        bxhi    lr
        sub     r12, r12, #1
        mov     r2, r0, lsr r12              @ f*2 + guard
        rsb     r12, r12, #32
        mov     r0, r0, lsl r12              @ the bits below the guard
        orrs    r0, r0, r1
        movne   r0, #1                       @ sticky
        orr     r0, r0, r2, lsr #1
        and     r0, r0, r2
        and     r0, r0, #1                   @ round up = guard & (sticky | lsb)
        add     r0, r0, r2, lsr #1
        orr     r0, r0, r3
        bx      lr
.Lpk_inf:
        orr     r0, r3, #0x7F000000
        orr     r0, r0, #0x00800000
        bx      lr

@ ---------------------------------------------------------------------------------------------------------------------------------
@ __aeabi_fmul / __mulsf3
@ ---------------------------------------------------------------------------------------------------------------------------------
        .align  2
GLOB    N(__aeabi_fmul)
GLOB    N(__mulsf3)
        mov     ip, #255
        ands    r2, ip, r0, lsr #23          @ ea (Z if 0)
        andsne  r3, ip, r1, lsr #23          @ eb
        teqne   r2, ip
        teqne   r3, ip
        beq     .Lmul_slow                   @ a zero/denormal/inf/NaN operand
        add     r2, r2, r3                   @ ea+eb
        eor     ip, r0, r1                   @ sign in bit 31
        mov     r0, r0, lsl #8
        orr     r0, r0, #0x80000000          @ A = 1.ma << 31
        bic     r1, r1, #0xFF000000
        orr     r1, r1, #0x00800000          @ B = 1.mb << 23
        umull   r3, r1, r0, r1               @ r1 = hi = 24/23-bit mantissa, r3 = lo = remainder (guard at bit 31)
        and     r0, ip, #0x80000000          @ sign
        cmp     r1, #0x00800000              @ C = product >= 2
        movlo   r1, r1, lsl #1               @ else normalise (hi:lo <<= 1)
        orrlo   r1, r1, r3, lsr #31
        movlo   r3, r3, lsl #1
        sbc     r2, r2, #127                 @ ea+eb-128 + C = (result exponent - 1)
        cmp     r2, #254
        bhs     .Lmul_ex                     @ over/underflow (a negative value wraps)
        add     r0, r0, r1                   @ sign + 24-bit mantissa (hidden bit included)
        movs    ip, r1, lsr #1               @ C = lsb of the mantissa
        sbcs    ip, r3, #0x80000000          @ C = round up
        adc     r0, r0, r2, lsl #23
        bx      lr

.Lmul_ex:                                    @ r0 = sign, r1 = F (24 bits), r3 = remainder word, r2 = e-1 out of [0,253]
        mov     ip, r3, lsl #8               @ sticky
        mov     r1, r1, lsl #8
        orr     r1, r1, r3, lsr #24          @ M
        add     r2, r2, #1                   @ e
        mov     r3, r0
        mov     r0, r1
        mov     r1, ip
        b       .Lpack

.Lmul_slow:                                  @ r0 = a, r1 = b (untouched)
        movs    r2, r0, lsl #1
        movsne  r3, r1, lsl #1
        bne     1f                           @ no zero operand
        orr     r2, r0, r1                   @ one is +-0, so a|b is the other one
        mov     r2, r2, lsl #1
        cmp     r2, #0xFF000000
        bhs     .Lret_nan                    @ 0 * inf, 0 * NaN
        eor     r0, r0, r1
        and     r0, r0, #0x80000000          @ +-0
        bx      lr
1:      eor     r12, r0, r1
        and     r12, r12, #0x80000000
        mov     r2, r0, lsl #1
        mov     r3, r1, lsl #1
        cmp     r2, #0xFF000000
        cmpls   r3, #0xFF000000
        bhi     .Lret_nan
        cmp     r2, #0xFF000000
        cmpne   r3, #0xFF000000
        beq     .Linf_sign                   @ inf * non-zero
        stmfd   sp!, {r4-r6, lr}
        mov     r4, r12
        mov     r5, r1
        bl      .Lunpack
        mov     r12, r0                      @ Ma
        mov     r6, r1                       @ ea
        mov     r0, r5
        bl      .Lunpack                     @ r0 = Mb, r1 = eb
        add     r2, r6, r1
        sub     r2, r2, #127                 @ e
        umull   r1, r0, r12, r0              @ r0 = hi, r1 = lo
        cmp     r0, #0
        addmi   r2, r2, #1
        movpl   r0, r0, lsl #1
        orrpl   r0, r0, r1, lsr #31
        movpl   r1, r1, lsl #1
        mov     r3, r4
        ldmfd   sp!, {r4-r6, lr}
        b       .Lpack

@ ---------------------------------------------------------------------------------------------------------------------------------
@ __aeabi_frsub / __aeabi_fsub / __aeabi_fadd / __addsf3 / __subsf3
@ ---------------------------------------------------------------------------------------------------------------------------------
@ Fast path: both operands normal (exponent field 1..254).  Ordered by exponent so that r0 has the larger one (r2 = its exponent, r3 = the
@ difference d).  The smaller mantissa Y = 1.mb<<23 goes into a 64-bit hi:lo by register shifts (counts >= 32 give 0: only bits far below half
@ an ulp are dropped), then
@   same sign:   hi = X + Yhi (X = 1.ma<<23); at most one carry bit;  result = sign | (E-1)<<23  +  hi  (+1<<23 on carry)  + round
@   opposite:    hi:lo = X:0 - Y (64-bit), normalised by 1 bit (d >= 2) or by CLZ (d <= 1, may cancel completely).
@ The mantissa hidden bit makes "+hi" add the missing 1 to the exponent field, so sign/exponent/mantissa/round-up are one integer sum.
        .align  2
GLOB    N(__aeabi_frsub)
        eor     r0, r0, #0x80000000
        b       .Lfadd
GLOB    N(__aeabi_fsub)
GLOB    N(__subsf3)
        eor     r1, r1, #0x80000000
GLOB    N(__aeabi_fadd)
GLOB    N(__addsf3)
.Lfadd:
        mov     ip, #255
        ands    r2, ip, r0, lsr #23          @ ea (Z if 0)
        andsne  r3, ip, r1, lsr #23          @ eb
        teqne   r2, ip
        teqne   r3, ip
        beq     .Ladd_slow                   @ zero/denormal/inf/NaN operand
        subs    r3, r2, r3                   @ d = ea - eb
        eorlo   r0, r0, r1                   @ ea < eb: swap, so that r0 has the larger exponent
        eorlo   r1, r1, r0
        eorlo   r0, r0, r1
        sublo   r2, r2, r3                   @ r2 = larger exponent
        rsblo   r3, r3, #0                   @ r3 = d >= 0
        teq     r0, r1
        bmi     .Ladd_sub
        bic     r12, r0, #0xFF000000
        orr     r12, r12, #0x00800000        @ X = 1.ma << 23
        sub     r2, r0, r12                  @ sign | (E-1)<<23
        bic     r1, r1, #0xFF000000
        orr     r1, r1, #0x00800000          @ Y = 1.mb << 23
        mov     r0, r1, lsr r3               @ Yhi
        rsb     r3, r3, #32
        mov     r3, r1, lsl r3               @ Ylo (the shifted-out bits; 0 for d >= 33)
        add     r12, r12, r0                 @ hi = X + Yhi
        tst     r12, #0x01000000
        bne     .Ladd_carry                  @ sum >= 2
        movs    r1, r12, lsr #1              @ C = lsb
        sbcs    r1, r3, #0x80000000          @ C = round up
        adc     r0, r2, r12
        bx      lr
.Ladd_carry:
        mov     r0, r2, lsl #1
        cmp     r0, #0xFD000000
        bhs     .Ladd_ovf                    @ exponent 254 + carry = inf
        mov     r3, r3, lsr #1               @ (hi:lo) >>= 1, exponent + 1
        orr     r3, r3, r12, lsl #31
        mov     r12, r12, lsr #1
        add     r2, r2, #0x00800000
        movs    r1, r12, lsr #1
        sbcs    r1, r3, #0x80000000
        adc     r0, r2, r12
        bx      lr
.Ladd_ovf:
        and     r0, r2, #0x80000000
        orr     r0, r0, #0x7F000000
        orr     r0, r0, #0x00800000
        bx      lr

.Ladd_sub:                                   @ opposite signs; r0 = larger exponent, r2 = its exponent, r3 = d
        cmp     r3, #2
        cmphs   r2, #2
        blo     .Ladd_near                   @ d < 2 (cancellation) or exponent 1 (the 1-bit shift could underflow)
        bic     r12, r0, #0xFF000000
        orr     r12, r12, #0x00800000        @ X
        sub     r2, r0, r12                  @ sign | (E-1)<<23
        bic     r1, r1, #0xFF000000
        orr     r1, r1, #0x00800000
        mov     r0, r1, lsr r3               @ Yhi
        rsb     r3, r3, #32
        mov     r3, r1, lsl r3               @ Ylo
        rsbs    r3, r3, #0                   @ lo = -Ylo
        sbc     r12, r12, r0                 @ hi = X - Yhi - borrow, in [2^22, 2^24)
        cmp     r12, #0x00800000
        movlo   r12, r12, lsl #1             @ one bit of cancellation
        orrlo   r12, r12, r3, lsr #31
        movlo   r3, r3, lsl #1
        sublo   r2, r2, #0x00800000
        movs    r1, r12, lsr #1
        sbcs    r1, r3, #0x80000000
        adc     r0, r2, r12
        bx      lr

.Ladd_near:                                  @ opposite signs, d = 0 or 1 (or exponent 1): any amount of cancellation
        bic     r12, r0, #0xFF000000
        orr     r12, r12, #0x00800000        @ X
        sub     r2, r0, r12
        bic     r1, r1, #0xFF000000
        orr     r1, r1, #0x00800000
        mov     r0, r1, lsr r3
        rsb     r3, r3, #32
        mov     r3, r1, lsl r3
        rsbs    r3, r3, #0                   @ lo = -Ylo
        sbcs    r12, r12, r0                 @ hi
        cmpeq   r3, #0
        beq     .Ladd_zero                   @ x - x = +0
        rsbcc   r12, r12, #0                 @ d = 0 and |b| > |a|: negate, take the sign of b
        eorcc   r2, r2, #0x80000000
        clz     r1, r12
        sub     r1, r1, #8                   @ s = left shift that puts the leading bit at 23 (24 if hi == 0)
        mov     r0, r2, lsl #1               @ (E-1)<<24
        cmp     r0, r1, lsl #24
        blo     .Ladd_under                  @ E - s <= 0: denormal result
        rsb     r0, r1, #32
        mov     r12, r12, lsl r1
        orr     r12, r12, r3, lsr r0         @ F = (hi:lo) << s >> 32
        mov     r3, r3, lsl r1               @ remainder
        sub     r2, r2, r1, lsl #23          @ exponent - s
        movs    r1, r12, lsr #1
        sbcs    r1, r3, #0x80000000
        adc     r0, r2, r12
        bx      lr
.Ladd_zero:
        mov     r0, #0
        bx      lr
.Ladd_under:                                 @ denormal result: hand over to the generic normalise + .Lpack
        stmfd   sp!, {r4-r6, lr}
        and     r4, r2, #0x80000000          @ sign
        mov     r5, r12                      @ hi
        mov     r0, r3                       @ lo
        mov     r12, r2, lsl #1
        mov     r12, r12, lsr #24
        add     r12, r12, #1                 @ Ebig
        mov     r2, r5
        b       .Ladd_gnorm

.Ladd_slow:                                  @ r0 = a, r1 = b: zero/denormal/inf/NaN operand
        movs    r2, r1, lsl #1
        bne     1f
        movs    r3, r0, lsl #1               @ b is +-0
        andeq   r0, r0, r1                   @ both zero: +0 unless both are -0
        bx      lr                           @ else a
1:      movs    r3, r0, lsl #1
        moveq   r0, r1                       @ a is +-0: b
        bxeq    lr
        mov     r2, r0, lsl #1
        mov     r3, r1, lsl #1
        cmp     r2, #0xFF000000
        cmpls   r3, #0xFF000000
        bhi     .Lret_nan
        cmp     r2, #0xFF000000
        beq     3f                           @ a is infinite
        cmp     r3, #0xFF000000
        moveq   r0, r1                       @ b is infinite
        bxeq    lr
        cmp     r2, r3
        bhs     2f
        eor     r0, r0, r1                   @ swap: |r0| >= |r1|
        eor     r1, r1, r0
        eor     r0, r0, r1
        eor     r2, r2, r3
        eor     r3, r3, r2
        eor     r2, r2, r3
2:      stmfd   sp!, {r4-r6, lr}             @ both finite and non-zero, possibly denormal
        and     r4, r0, #0x80000000          @ sign of the big operand
        eor     r5, r0, r1
        movs    r12, r2, lsr #24             @ Ebig
        bic     r2, r0, #0xFF000000
        orrne   r2, r2, #0x00800000
        moveq   r12, #1
        movs    r6, r3, lsr #24              @ Esmall
        bic     r3, r1, #0xFF000000
        orrne   r3, r3, #0x00800000
        moveq   r6, #1
        sub     r1, r12, r6                  @ d >= 0
        rsb     r0, r1, #32
        mov     r0, r3, lsl r0               @ Ylo
        mov     r3, r3, lsr r1               @ Yhi
        tst     r5, #0x80000000
        bne     4f
        add     r2, r2, r3
        b       .Ladd_gnorm
4:      rsbs    r0, r0, #0
        sbc     r2, r2, r3
.Ladd_gnorm:                                 @ r2 = hi, r0 = lo (hi:lo = |sum| in units of 2^(E-150), E = r12), r4 = sign; pushed r4-r6, lr
        orrs    r3, r2, r0
        beq     .Ladd_gzero
        cmp     r2, #0
        beq     6f
        clz     r3, r2
        rsb     r1, r3, #32
        mov     r2, r2, lsl r3
        orr     r2, r2, r0, lsr r1
        mov     r1, r0, lsl r3               @ sticky
        add     r12, r12, #8
        sub     r12, r12, r3                 @ e = Ebig + 8 - clz
        b       7f
6:      clz     r3, r0
        mov     r2, r0, lsl r3
        mov     r1, #0
        sub     r12, r12, #24
        sub     r12, r12, r3
7:      mov     r0, r2
        mov     r2, r12
        mov     r3, r4
        ldmfd   sp!, {r4-r6, lr}
        b       .Lpack
.Ladd_gzero:
        mov     r0, #0
        ldmfd   sp!, {r4-r6, pc}
3:      cmp     r3, #0xFF000000              @ a infinite
        bxne    lr
        teq     r0, r1
        bmi     .Lret_nan                    @ inf - inf
        bx      lr

@ ---------------------------------------------------------------------------------------------------------------------------------
@ __aeabi_fdiv / __divsf3
@ ---------------------------------------------------------------------------------------------------------------------------------
@ DIVCORE: r0 = A, r1 = B (24-bit with the hidden bit) -> r6 = q = floor(A*2^25/B) (25 or 26 bits), r5 = remainder (0 iff exact).
@ Clobbers r3-r6.  The seed table holds floor(2^31*128/(i+1)) for i = 128..255 (index = the top 8 bits of B<<8): an under-estimate of 1/Y
@ (Q31) good to 2^-7; two Newton steps R += R*(1 - Y*R) leave R <= 1/Y with relative error < 2^-27 (checked exhaustively over all 2^23
@ divisors in tests/softfloat/divmodel.c), so q is at most 1 short and one conditional correction finishes it.
        .macro  DIVCORE
        mov     r3, r1, lsl #8               @ Y = B<<8 (Q31, in [1,2))
        adr     r6, .Ldiv_tab_m512
        mov     r5, r3, lsr #24
        ldr     r4, [r6, r5, lsl #2]         @ R0 = 2^31/Y_hi (Q31), under-estimate
        umull   r5, r6, r3, r4               @ P = Y*R >> 32 (Q30, <= 1.0)
        rsb     r6, r6, #0x40000000          @ eps = 1 - Y*R >= 0
        umull   r5, r6, r4, r6
        add     r4, r4, r6, lsl #2
        add     r4, r4, r5, lsr #30          @ R += R*eps
        umull   r5, r6, r3, r4
        rsb     r6, r6, #0x40000000
        umull   r5, r6, r4, r6
        add     r4, r4, r6, lsl #2
        add     r4, r4, r5, lsr #30
        sub     r4, r4, #4                   @ keep R an under-estimate
        umull   r5, r6, r0, r4               @ A*R
        mov     r6, r6, lsl #3
        orr     r6, r6, r5, lsr #29          @ q estimate = (A*R) >> 29
        mul     r5, r6, r1
        rsb     r5, r5, r0, lsl #25          @ rem = A*2^25 - q*B  (exact, small)
        cmp     r5, r1
        subhs   r5, r5, r1
        addhs   r6, r6, #1
        .endm

        .align  2
GLOB    N(__aeabi_fdiv)
GLOB    N(__divsf3)
        mov     r2, r0, lsl #1
        mov     r3, r1, lsl #1
        sub     r2, r2, #0x01000000
        sub     r3, r3, #0x01000000
        cmp     r2, #0xFE000000              @ ea in [1,254]
        cmplo   r3, #0xFE000000              @ eb in [1,254]
        bhs     .Ldiv_slow
        mov     r2, r2, lsr #24
        sub     r2, r2, r3, lsr #24          @ ea-eb
        add     r2, r2, #125                 @ e0-2 = ea-eb+125, e0 = ea-eb+127 the exponent if A >= B
        cmp     r2, #253                     @ e0-2 in [0,252]: the result exponent is surely normal
        bhs     .Ldiv_slow
        eor     r12, r0, r1
        bic     r0, r0, #0xFF000000
        orr     r0, r0, #0x00800000          @ A
        bic     r1, r1, #0xFF000000
        orr     r1, r1, #0x00800000          @ B
        stmfd   sp!, {r4-r6, lr}
        DIVCORE
        tst     r6, #0x02000000              @ A >= B (q has 26 bits)
        movne   r0, r6, lsr #2
        moveq   r0, r6, lsr #1               @ F (24 bits)
        movne   r3, r6, lsl #30
        moveq   r3, r6, lsl #31              @ remainder word (guard at bit 31)
        addne   r2, r2, #1
        cmp     r5, #0
        orrne   r3, r3, #1                   @ sticky
        movs    r1, r0, lsr #1
        sbcs    r1, r3, #0x80000000
        adc     r0, r0, r2, lsl #23
        and     r12, r12, #0x80000000
        add     r0, r0, r12
        ldmfd   sp!, {r4-r6, pc}

.Ldiv_slow:                                  @ r0 = a, r1 = b
        eor     r12, r0, r1
        and     r12, r12, #0x80000000
        mov     r2, r0, lsl #1
        mov     r3, r1, lsl #1
        cmp     r2, #0xFF000000
        cmpls   r3, #0xFF000000
        bhi     .Lret_nan
        cmp     r2, #0xFF000000
        beq     1f                           @ a infinite
        cmp     r3, #0xFF000000
        beq     .Lret_sign                   @ finite / inf = 0
        cmp     r3, #0
        beq     2f                           @ x / 0
        cmp     r2, #0
        beq     .Lret_sign                   @ 0 / x
        stmfd   sp!, {r4-r9, lr}
        mov     r9, r12
        mov     r5, r1
        bl      .Lunpack
        mov     r7, r0                       @ Ma
        mov     r8, r1                       @ ea
        mov     r0, r5
        bl      .Lunpack                     @ r0 = Mb, r1 = eb
        sub     r8, r8, r1
        add     r8, r8, #127                 @ e of the quotient if A >= B
        mov     r1, r0, lsr #8               @ B
        mov     r0, r7, lsr #8               @ A
        DIVCORE
        tst     r6, #0x02000000
        movne   r0, r6, lsl #6
        moveq   r0, r6, lsl #7               @ M
        mov     r1, r5                       @ sticky
        mov     r2, r8
        subeq   r2, r2, #1
        mov     r3, r9
        ldmfd   sp!, {r4-r9, lr}
        b       .Lpack
1:      cmp     r3, #0xFF000000              @ inf / inf = NaN, inf / x = inf
        beq     .Lret_nan
        b       .Linf_sign
2:      cmp     r2, #0                       @ 0 / 0 = NaN, x / 0 = inf
        beq     .Lret_nan
        b       .Linf_sign

        .align  2
.Ldiv_tab:
        .word   0x7F01FC07, 0x7E07E07E, 0x7D119679, 0x7C1F07C1
        .word   0x7B301ECC, 0x7A44C6AF, 0x795CEB24, 0x78787878
        .word   0x77975B8F, 0x76B981DA, 0x75DED952, 0x75075075
        .word   0x7432D63D, 0x73615A24, 0x7292CC15, 0x71C71C71
        .word   0x70FE3C07, 0x70381C0E, 0x6F74AE26, 0x6EB3E453
        .word   0x6DF5B0F7, 0x6D3A06D3, 0x6C80D901, 0x6BCA1AF2
        .word   0x6B15C06B, 0x6A63BD81, 0x69B4069B, 0x69069069
        .word   0x685B4FE5, 0x67B23A54, 0x670B453B, 0x66666666
        .word   0x65C393E0, 0x6522C3F3, 0x6483ED27, 0x63E7063E
        .word   0x634C0634, 0x62B2E43D, 0x621B97C2, 0x61861861
        .word   0x60F25DEA, 0x60606060, 0x5FD017F4, 0x5F417D05
        .word   0x5EB48823, 0x5E293205, 0x5D9F7390, 0x5D1745D1
        .word   0x5C90A1FD, 0x5C0B8170, 0x5B87DDAD, 0x5B05B05B
        .word   0x5A84F345, 0x5A05A05A, 0x5987B1A9, 0x590B2164
        .word   0x588FE9DC, 0x58160581, 0x579D6EE3, 0x572620AE
        .word   0x56B015AC, 0x563B48C2, 0x55C7B4F1, 0x55555555
        .word   0x54E42523, 0x54741FAB, 0x54054054, 0x5397829C
        .word   0x532AE21C, 0x52BF5A81, 0x5254E78E, 0x51EB851E
        .word   0x51832F1F, 0x511BE195, 0x50B59897, 0x50505050
        .word   0x4FEC04FE, 0x4F88B2F3, 0x4F265691, 0x4EC4EC4E
        .word   0x4E6470B0, 0x4E04E04E, 0x4DA637CF, 0x4D4873EC
        .word   0x4CEB916D, 0x4C8F8D28, 0x4C346404, 0x4BDA12F6
        .word   0x4B809701, 0x4B27ED36, 0x4AD012B4, 0x4A7904A7
        .word   0x4A22C04A, 0x49CD42E2, 0x497889C2, 0x49249249
        .word   0x48D159E2, 0x487EDE04, 0x482D1C31, 0x47DC11F7
        .word   0x478BBCEC, 0x473C1AB6, 0x46ED2901, 0x469EE584
        .word   0x46514E02, 0x46046046, 0x45B81A25, 0x456C797D
        .word   0x45217C38, 0x44D72044, 0x448D639D, 0x44444444
        .word   0x43FBC043, 0x43B3D5AF, 0x436C82A2, 0x4325C53E
        .word   0x42DF9BB0, 0x429A0429, 0x4254FCE4, 0x42108421
        .word   0x41CC9829, 0x4189374B, 0x41465FDF, 0x41041041
        .word   0x40C246D4, 0x40810204, 0x40404040, 0x40000000
        .set    .Ldiv_tab_m512, .Ldiv_tab - 512

@ ---------------------------------------------------------------------------------------------------------------------------------
@ comparisons
@ ---------------------------------------------------------------------------------------------------------------------------------
@ CFLAGS x, y, ret_ord, ret_un: sets the flags of "x vs y" (C clear: x < y; Z: equal; C set and Z clear: x > y) and runs ret_ord, or runs
@ ret_un if an operand is a NaN.  Only ip is used besides the flags.
        .macro  CFLAGS x, y, ret_ord, ret_un
        mov     ip, \x, lsl #1
        cmp     ip, #0xFF000000
        mov     ip, \y, lsl #1
        cmplo   ip, #0xFF000000
        bhs     8f                           @ an infinity or NaN
7:      teq     \x, \y
        bmi     3f                           @ different signs
        cmp     \x, #0
        bmi     2f
        cmp     \x, \y                       @ both positive: raw unsigned compare
        \ret_ord
2:      cmp     \y, \x                       @ both negative: reversed
        \ret_ord
3:      movs    ip, \x, lsl #1               @ different signs: x < y iff x is the negative one, except +0 vs -0
        movseq  ip, \y, lsl #1
        cmpne   \y, \x
        cmpeq   \x, \x
        \ret_ord
8:      mov     ip, \x, lsl #1
        cmp     ip, #0xFF000000
        bhi     9f
        mov     ip, \y, lsl #1
        cmp     ip, #0xFF000000
        bls     7b                           @ no NaN: ordered compare
9:      \ret_un
        .endm

        .macro  R_FLAGS
        bx      lr
        .endm
        .macro  U_FLAGS
        movs    ip, #1                       @ unordered: C = 1, Z = 0
        cmp     ip, #0
        bx      lr
        .endm
        .macro  R_LT
        movlo   r0, #1
        movhs   r0, #0
        bx      lr
        .endm
        .macro  R_LE
        movls   r0, #1
        movhi   r0, #0
        bx      lr
        .endm
        .macro  U_ZERO
        mov     r0, #0
        bx      lr
        .endm
        .macro  R_CMP
        mvnlo   r0, #0
        moveq   r0, #0
        movhi   r0, #1
        bx      lr
        .endm
        .macro  U_ONE
        mov     r0, #1
        bx      lr
        .endm
        .macro  U_MONE
        mvn     r0, #0
        bx      lr
        .endm

        .align  2
GLOB    N(__aeabi_cfcmple)
GLOB    N(__aeabi_cfcmpeq)
        CFLAGS  r0, r1, R_FLAGS, U_FLAGS
GLOB    N(__aeabi_cfrcmple)
        CFLAGS  r1, r0, R_FLAGS, U_FLAGS
GLOB    N(__aeabi_fcmplt)
        CFLAGS  r0, r1, R_LT, U_ZERO
GLOB    N(__aeabi_fcmple)
        CFLAGS  r0, r1, R_LE, U_ZERO
GLOB    N(__aeabi_fcmpgt)
        CFLAGS  r1, r0, R_LT, U_ZERO
GLOB    N(__aeabi_fcmpge)
        CFLAGS  r1, r0, R_LE, U_ZERO
GLOB    N(__cmpsf2)
GLOB    N(__ltsf2)
GLOB    N(__lesf2)
        CFLAGS  r0, r1, R_CMP, U_ONE
GLOB    N(__gtsf2)
GLOB    N(__gesf2)
        CFLAGS  r0, r1, R_CMP, U_MONE

@ __eqsf2 / __nesf2: 0 iff a == b (+0 == -0, a NaN is unequal to everything), else non-zero.  __aeabi_fcmpeq: 1 iff a == b.
GLOB    N(__eqsf2)
GLOB    N(__nesf2)
        cmp     r0, r1
        beq     1f
        orr     r2, r0, r1
        movs    r2, r2, lsl #1               @ both +-0?
        movne   r0, #1
        moveq   r0, #0
        bx      lr
1:      mov     r2, r0, lsl #1               @ identical bits: unequal only for a NaN
        cmp     r2, #0xFF000000
        movhi   r0, #1
        movls   r0, #0
        bx      lr
GLOB    N(__aeabi_fcmpeq)
        cmp     r0, r1
        beq     1f
        orr     r2, r0, r1
        movs    r2, r2, lsl #1
        moveq   r0, #1
        movne   r0, #0
        bx      lr
1:      mov     r2, r0, lsl #1
        cmp     r2, #0xFF000000
        movls   r0, #1
        movhi   r0, #0
        bx      lr

@ ---------------------------------------------------------------------------------------------------------------------------------
@ conversions
@ ---------------------------------------------------------------------------------------------------------------------------------
@ __aeabi_i2f / __floatsisf, __aeabi_ui2f / __floatunsisf
GLOB    N(__aeabi_ui2f)
GLOB    N(__floatunsisf)
        mov     r3, #0
        b       .Li2f_core
GLOB    N(__aeabi_i2f)
GLOB    N(__floatsisf)
        ands    r3, r0, #0x80000000
        rsbne   r0, r0, #0
.Li2f_core:
        cmp     r0, #0
        bxeq    lr
        clz     r2, r0
        mov     r0, r0, lsl r2               @ bit 31 set
        rsb     r2, r2, #157                 @ e - 1 with e = 127 + 31 - clz
        movs    r1, r0, lsr #9               @ C = lsb
        mov     r1, r0, lsl #24
        sbcs    r1, r1, #0x80000000          @ C = round up
        mov     r0, r0, lsr #8
        adc     r0, r0, r2, lsl #23
        orr     r0, r0, r3
        bx      lr

@ __aeabi_l2f / __floatdisf, __aeabi_ul2f / __floatundisf (r0 = low word, r1 = high word)
GLOB    N(__aeabi_ul2f)
GLOB    N(__floatundisf)
        mov     r3, #0
        b       .Ll2f_core
GLOB    N(__aeabi_l2f)
GLOB    N(__floatdisf)
        ands    r3, r1, #0x80000000
        beq     .Ll2f_core
        rsbs    r0, r0, #0
        rsc     r1, r1, #0
.Ll2f_core:
        orrs    r2, r0, r1
        bxeq    lr
        stmfd   sp!, {r4, lr}
        mov     r12, #190
        cmp     r1, #0
        moveq   r1, r0
        moveq   r0, #0
        moveq   r12, #158                    @ high word empty: 32 fewer
        clz     r4, r1
        rsb     r2, r4, #32
        mov     r1, r1, lsl r4
        orr     r1, r1, r0, lsr r2           @ M
        mov     r0, r0, lsl r4               @ sticky
        sub     r2, r12, r4                  @ e = 190 - clz64
        mov     r12, r0
        mov     r0, r1
        mov     r1, r12
        ldmfd   sp!, {r4, lr}
        b       .Lpack

@ __aeabi_f2iz / __fixsfsi: truncate; saturate; NaN -> 0
GLOB    N(__aeabi_f2iz)
GLOB    N(__fixsfsi)
        mov     r2, r0, lsl #1
        cmp     r2, #0x7F000000              @ |x| < 1
        blo     1f
        mov     r3, #158
        subs    r2, r3, r2, lsr #24          @ shift = 158 - e
        bls     2f                           @ e >= 158
        mov     r3, r0, lsl #8
        orr     r3, r3, #0x80000000
        tst     r0, #0x80000000
        mov     r0, r3, lsr r2
        rsbne   r0, r0, #0
        bx      lr
1:      mov     r0, #0
        bx      lr
2:      cmn     r2, #97                      @ e == 255: inf or NaN
        bne     3f
        movs    r2, r0, lsl #9
        bne     1b                           @ NaN
3:      ands    r0, r0, #0x80000000          @ saturate
        mvneq   r0, #0x80000000
        bx      lr
