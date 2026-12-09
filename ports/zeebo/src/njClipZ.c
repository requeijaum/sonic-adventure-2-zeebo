/* Zeebo replacement for sdk/ninja/njClipZ.c, whose body is SH-4 assembly (#pragma inline_asm). Read from the
 * assembly, not from the Dreamcast's C: each comment says what the instructions do. */
#include <ninja.h>

/* the asm clamps each distance to -65535..-1 (FCMP/GT against -1.0 and -65535.0, each test taken
 * on the argument as passed) and stores them negated in _nj_near_clip_ and _nj_far_clip_ */
static Float clip_z_clamp(Float z)
{
    if (z > -1.0F) {
        return -1.0F;
    }
    if (z < -65535.0F) {
        return -65535.0F;
    }
    return z;
}

void njClipZ(Float n, Float f)
{
    _nj_near_clip_ = -clip_z_clamp(n);
    _nj_far_clip_ = -clip_z_clamp(f);
}
