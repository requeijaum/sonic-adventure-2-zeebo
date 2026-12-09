/* Zeebo replacement for sdk/ninja/njRoundOff.c, whose body is SH-4 assembly (#pragma inline_asm). Read from the
 * assembly, not from the Dreamcast's C: each comment says what the instructions do. */
#include <ninja.h>

/* the out-of-line symbol behind the macro njRoundOff, which names zam_njRoundOff (truncation) */
Float(njRoundOff)(Float n)
{
    return zam_njRoundOff(n);
}
