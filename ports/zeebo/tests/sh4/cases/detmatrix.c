/* njDetMatrix (matrix path): sdk/ninja/njDetMatrix.c (SH-4 asm) against ports/zeebo/src/njDetMatrix.c
 * sh4: build/dc/sdk/ninja/njDetMatrix.o
 * zeebo: ports/zeebo/src/njDetMatrix.c
 * ulps: 256 (the sums cancel: entries up to 3 give terms near 80, so the order of the additions moves the last digits) */
#include "../oracle.h"

float njDetMatrix(float (*m)[16]);

void oracle_run(void)
{
    int i;
    int k;

    for (i = 0; i < 100; i++) {
        float m[16];

        for (k = 0; k < 16; k++) {
            m[k] = rndf(3.0F);
        }
        emit("f_det", fbits(njDetMatrix((float (*)[16])m)));
    }
    {
        float id[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};

        emit("f_id", fbits(njDetMatrix((float (*)[16])id)));
    }
}
