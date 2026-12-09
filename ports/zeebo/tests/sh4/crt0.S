/* SH-4 oracle harness: boot for qemu-system-sh4 (-M r2d -cpu sh7750r). Clears SR.BL (qemu resets the CPU on any exception while it is set), sets the stack, clears bss, calls
 * test_main, then spins. FPSCR is at its reset value (single precision, no pair moves). */
        .section .text.start,"ax"
        .global _start
_start:
        mov.l   sr_value, r0
        ldc     r0, sr
        mov.l   stack_top, r15
        mov.l   bss_start, r1
        mov.l   bss_end, r2
        mov     #0, r0
1:      cmp/hs  r2, r1
        bt      2f
        mov.l   r0, @r1
        bra     1b
        add     #4, r1
2:      mov.l   main_addr, r0
        jsr     @r0
        nop
3:      bra     3b
        nop
        .align  2
sr_value:   .long   0x400000f0
stack_top:  .long   0x8d000000
bss_start:  .long   __bss_start
bss_end:    .long   __bss_end
main_addr:  .long   _test_main
