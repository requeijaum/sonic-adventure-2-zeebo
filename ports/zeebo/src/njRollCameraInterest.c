/* Zeebo replacement for sdk/ninja/njRollCameraInterest.c, whose body is SH-4 assembly (#pragma inline_asm). Read from the
 * assembly, not from the Dreamcast's C: each comment says what the instructions do. */
#include <ninja.h>
#include <nj_light_state.h>

/* the asm: roll += ang; _nj_camera_matrix_ becomes the turn of ang about (vx, vy, vz); lx and ly
 * are each turned by it into themselves and scaled to unit length. it copies each vector to
 * the stack before the call, as njCalcVector reads its source while writing its target */
void njRollCameraInterest(NJS_CAMERA *c, Angle ang)
{
    NJS_VECTOR axis;
    NJS_VECTOR src;

    c->roll += ang;
    njUnitMatrix(&_nj_camera_matrix_);
    axis.x = c->vx;
    axis.y = c->vy;
    axis.z = c->vz;
    njRotate(&_nj_camera_matrix_, &axis, ang);
    src = c->lx;
    njCalcVector(&_nj_camera_matrix_, &src, &c->lx);
    njUnitVector(&c->lx);
    src = c->ly;
    njCalcVector(&_nj_camera_matrix_, &src, &c->ly);
    njUnitVector(&c->ly);
}
