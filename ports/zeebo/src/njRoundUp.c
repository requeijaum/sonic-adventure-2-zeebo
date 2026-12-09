/* Zeebo replacement for sdk/ninja/njRoundUp.c, whose body is SH-4 assembly (#pragma inline_asm). Read from the
 * assembly, not from the Dreamcast's C: each comment says what the instructions do. */
#include <ninja.h>

/* the asm rounds away from zero through ceilf of the magnitude: ceilf(|n|) with n's sign back.
 * the tree's calls use the macro, which names zam_njRoundUp; this is the out-of-line symbol */
Float(njRoundUp)(Float n)
{
    return zam_njRoundUp(n);
}
