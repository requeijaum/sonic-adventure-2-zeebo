@ sf_cflags(fn, a, b): calls a status-returning compare helper (flags result, "preserves all registers but ip/lr/cpsr") with r2/r3 loaded with
@ sentinels; returns (Z<<1 | C) | 0x100 if r0-r3 came back unchanged.
        .syntax unified
        .arm
        .text
        .global sf_cflags
sf_cflags:
        push    {r4-r7, lr}
        mov     r7, r0
        mov     r4, r1
        mov     r5, r2
        mov     r0, r4
        mov     r1, r5
        ldr     r2, =0x11111111
        ldr     r3, =0x22222222
        blx     r7
        mrs     r6, cpsr
        cmp     r0, r4
        cmpeq   r1, r5
        ldr     r12, =0x11111111
        cmpeq   r2, r12
        ldr     r12, =0x22222222
        cmpeq   r3, r12
        mov     r7, #0
        moveq   r7, #0x100
        and     r6, r6, #0x60000000
        mov     r6, r6, lsr #29
        orr     r0, r6, r7
        pop     {r4-r7, pc}
        .ltorg
