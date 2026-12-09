/* Zeebo bodies for the C-visible half of sdk/shinobi/sg_syf2.src: the first frame of a fiber, and the switch variants.
 * The switch itself is fiber_zeebo.S. */
#include <sg_syfbr.h>
#include <sg_xpt.h>

void syFbrSwitchToFiber(SYFBR fbr);
void syfbr_fiber_start(void);

Uint32 isr_pc;
Uint32 isr_sr;

/* the frame syFbrSwitchToFiber pops: r4 to r12 and lr, ten words, at the top of the stack rounded down to 8. r4 is
 * the function and r5 its argument; syfbr_fiber_start calls r4(r5). returns the frame's address, the first sp */
void *syFbrCreateFiberMain(void *stack, Sint32 size, SyFbrYfunc entry, void *arg)
{
    Uint32 top = ((Uint32)stack + (Uint32)size) & ~7u;
    Uint32 *frame = (Uint32 *)top - 10;
    int i;

    for (i = 0; i < 10; i++) {
        frame[i] = 0;
    }
    frame[0] = (Uint32)entry;
    frame[1] = (Uint32)arg;
    frame[9] = (Uint32)syfbr_fiber_start;
    return frame;
}

/* the SH-4 saves the floats of the running fiber only in syFbrSwitchToFiber: here nothing is saved either way */
void syFbrSwitchToFiber2(SYFBR fbr)
{
    syFbrSwitchToFiber(fbr);
}

/* an interrupt asking for a switch once it returns: the Zeebo has no such interrupt, so the switch is immediate */
void syFbrDelayedSwitchToFiber(SYFBR fbr)
{
    syFbrSwitchToFiber(fbr);
}

void syFbrDelayedSwitchToFiber2(SYFBR fbr)
{
    syFbrSwitchToFiber(fbr);
}

void syFbrSwitchToFiber_ISR_START(void)
{
}
