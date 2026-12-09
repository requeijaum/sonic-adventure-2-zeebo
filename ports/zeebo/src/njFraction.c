/* Zeebo replacement for sdk/ninja/njFraction.c, whose body is SH-4 assembly (#pragma inline_asm). Read from the
 * assembly, not from the Dreamcast's C: each comment says what the instructions do. */
#include <ninja.h>
#include <mathf.h>

/* the asm tail-jumps into modff(n, &FracInt): the fractional part comes back, and the integral
 * part stays in FracInt, which the member exports though no header declares it */
Float FracInt;

Float njFraction(Float n)
{
    return modff(n, &FracInt);
}
