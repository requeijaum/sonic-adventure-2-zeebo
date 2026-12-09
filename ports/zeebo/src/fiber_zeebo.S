/* Zeebo fiber switch for ARM (replaces sdk/shinobi/sg_syf2.src, SH-4). The SH-4 version saves an interrupt-style frame
 * (SR, PC, the banked registers, the floats) and resumes by RTE. Here fibers are cooperative: a switch pushes the
 * callee-saved registers (r4-r12 and lr, ten words so that sp stays 8-aligned), saves sp in the running fiber's
 * record through syFbrSetSp unless no fiber runs, makes the requested fiber current, loads its sp from syFbrGetSp and
 * pops its frame. There are no floats to save (soft float) and no interrupt to wait for: the Zeebo's callbacks run on
 * BREW's thread, so the "delayed" switches are plain switches (fiber_zeebo.c). */
        .arm
        .text
        .align  2

        .global syFbrSwitchToFiber
        .type   syFbrSwitchToFiber, %function
syFbrSwitchToFiber:
        push    {r4-r12, lr}
        mov     r4, r0                  @ the fiber to run
        ldr     r1, =sygFbrCurrent
        ldr     r2, [r1]
        cmn     r2, #1                  @ NO_FIBER: nothing to save
        beq     1f
        mov     r0, r2
        mov     r1, sp
        bl      syFbrSetSp
1:      ldr     r1, =sygFbrCurrent
        str     r4, [r1]
        mov     r0, r4
        bl      syFbrGetSp
        mov     sp, r0
        pop     {r4-r12, lr}
        bx      lr
        .pool
        .size   syFbrSwitchToFiber, .-syFbrSwitchToFiber

/* where a new fiber starts: its first frame has r4 = func, r5 = arg, lr = here */
        .global syfbr_fiber_start
        .type   syfbr_fiber_start, %function
syfbr_fiber_start:
        mov     r0, r5
        blx     r4
2:      b       2b                      @ a fiber function that returns has nowhere to go, as on the SH-4
        .size   syfbr_fiber_start, .-syfbr_fiber_start
