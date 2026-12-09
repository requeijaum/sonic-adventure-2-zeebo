/* Zeebo setjmp and longjmp for ARM (replace sdk/runtime/setjmp.src and longjmp.src, SH-4). The tree's
 * jmp_buf is int[38] (sdk/include/setjmp.h); the ARM1136 with soft float needs the callee-saved
 * registers only: r4-r11, sp and lr, ten words. Written from the contract in setjmp.h: setjmp
 * saves and returns 0; longjmp returns to the setjmp's caller with value, or 1 for a value of 0. */
        .arm
        .text
        .align  2

        .global setjmp
        .type   setjmp, %function
setjmp:
        stmia   r0, {r4-r11, sp, lr}
        mov     r0, #0
        bx      lr
        .size   setjmp, .-setjmp

        .global longjmp
        .type   longjmp, %function
longjmp:
        ldmia   r0, {r4-r11, sp, lr}
        movs    r0, r1
        moveq   r0, #1
        bx      lr
        .size   longjmp, .-longjmp
