/* vector_dot_from (FIPR): src/system/vector.c (SH-4 asm) against ports/zeebo/src/vector_zeebo.c. Needs the patched qemu.
 * sh4: build/dc/src/system/vector.o
 * zeebo: ports/zeebo/src/vector_zeebo.c
 * ulps: 0 */
#include "../oracle.h"

float vector_dot_from(const float *from, const float *first, const float *second);

void oracle_run(void)
{
    int i;

    for (i = 0; i < 300; i++) {
        float a[3] = {rndf(50.0F), rndf(50.0F), rndf(50.0F)};
        float b[3] = {rndf(50.0F), rndf(50.0F), rndf(50.0F)};
        float c[3] = {rndf(50.0F), rndf(50.0F), rndf(50.0F)};

        emit("f_dot", fbits(vector_dot_from(a, b, c)));
    }
}
