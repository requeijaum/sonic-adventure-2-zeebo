        .syntax unified
        .arm
        .text
        .global sf_cf_wrap
sf_cf_wrap:                     @ calls __aeabi_cfcmple(a, b) and returns the Z/C flags as a number
        push    {r4, lr}
        bl      __aeabi_cfcmple
        mrs     r4, cpsr
        mov     r0, r4, lsr #29
        and     r0, r0, #3
        pop     {r4, pc}
        .global sf_test_end
sf_test_end:
