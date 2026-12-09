/* Zeebo replacement for sdk/ninja/njSetCameraAngle.c, whose body is SH-4 assembly (#pragma inline_asm). Read from the
 * assembly, not from the Dreamcast's C: each comment says what the instructions do. */
#include <ninja.h>

/* the asm is one store, to offset 28 of the camera: its ang */
void njSetCameraAngle(NJS_CAMERA *c, Angle ang)
{
    c->ang = ang;
}
