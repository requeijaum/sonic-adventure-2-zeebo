/* Zeebo bodies for the two assembly blocks src/system/vector.c leaves out under ZEEBO
 * (#pragma asm .. #pragma endasm, SH-4). Read from the assembly. */
#include <ninja.h>
#include "system/vector.h"

/* (first - from) . (second - from): the asm loads each difference into an FIPR vector whose
 * fourth element is zero (FLDI0), so FIPR sums three products */
Float vector_dot_from(const NJS_POINT3 *from, const NJS_POINT3 *first,
                      const NJS_POINT3 *second)
{
    Float ax = first->x - from->x;
    Float ay = first->y - from->y;
    Float az = first->z - from->z;
    Float bx = second->x - from->x;
    Float by = second->y - from->y;
    Float bz = second->z - from->z;

    return ax * bx + ay * by + az * bz;
}

/* the length of from - to. the asm sums the three squares (FMUL, then two FMAC), returns 0
 * for a sum of 0 (FCMP/EQ against 0), and takes FSQRT otherwise */
Float vector_distance(const NJS_POINT3 *from, const NJS_POINT3 *to)
{
    Float dx = from->x - to->x;
    Float dy = from->y - to->y;
    Float dz = from->z - to->z;
    Float sum = dx * dx;

    sum += dy * dy;
    sum += dz * dz;
    if (sum == 0.0F) {
        return 0.0F;
    }
    return sqrtf(sum);
}
