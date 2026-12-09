/* vector_distance: src/system/vector.c (SH-4 asm block) against ports/zeebo/src/vector_zeebo.c. vector_dot_from
 * is left out: it is FIPR, which qemu's SH-4 gets wrong (see oracle.py)
 * sh4: build/dc/src/system/vector.o
 * zeebo: ports/zeebo/src/vector_zeebo.c
 * ulps: 2 */
#include "../oracle.h"

float vector_distance(const float *from, const float *to);

void oracle_run(void)
{
    int i;

    for (i = 0; i < 300; i++) {
        float a[3] = {rndf(50.0F), rndf(50.0F), rndf(50.0F)};
        float b[3] = {rndf(50.0F), rndf(50.0F), rndf(50.0F)};

        emit("f_dist", fbits(vector_distance(a, b)));
    }
    {
        float z[3] = {1.0F, 2.0F, 3.0F};

        emit("f_dist0", fbits(vector_distance(z, z)));
    }
}
