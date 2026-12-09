/* Zeebo replacement for sdk/ninja/njSetPerspective.c, whose body is SH-4 assembly (#pragma inline_asm). Read from the
 * assembly, not from the Dreamcast's C: each comment says what the instructions do. */
#include <ninja.h>

/* the asm calls njTan(ang >> 1, arithmetic), doubles it (FADD of the result to itself), and
 * stores _nj_screen_.w divided by that in _nj_screen_.dist */
void njSetPerspective(Angle ang)
{
    Float t = njTan(ang >> 1);

    _nj_screen_.dist = _nj_screen_.w / (t + t);
}
