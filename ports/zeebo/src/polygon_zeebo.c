/* Zeebo body for polygon_distance2_fipr, which src/collision/polygon.c leaves out under ZEEBO
 * (#pragma inline_asm, SH-4). Read from the assembly. */
#include <ninja.h>
#include "collision/polygon.h"

/* the squared distance: FIPR FV4,FV4 with the fourth element zeroed (FLDI0) sums the squares of
 * the three differences from - to */
Float polygon_distance2_fipr(Float *from, Float *to)
{
    Float dx = from[0] - to[0];
    Float dy = from[1] - to[1];
    Float dz = from[2] - to[2];

    return dx * dx + dy * dy + dz * dz;
}
