/* polygon_distance2_fipr: src/collision/polygon.c (SH-4 inline asm) against ports/zeebo/src/polygon_zeebo.c. Needs the patched qemu.
 * sh4: build/dc/src/collision/polygon.o
 * zeebo: ports/zeebo/src/polygon_zeebo.c
 * ulps: 0 */
#include "../oracle.h"

float polygon_distance2_fipr(float *from, float *to);

void oracle_run(void)
{
    int i;

    for (i = 0; i < 300; i++) {
        float a[3] = {rndf(80.0F), rndf(80.0F), rndf(80.0F)};
        float b[3] = {rndf(80.0F), rndf(80.0F), rndf(80.0F)};

        emit("f_d2", fbits(polygon_distance2_fipr(a, b)));
    }
}
