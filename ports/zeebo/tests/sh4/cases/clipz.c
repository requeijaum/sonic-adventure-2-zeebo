/* njClipZ: sdk/ninja/njClipZ.c (SH-4 asm) against ports/zeebo/src/njClipZ.c
 * sh4: build/dc/sdk/ninja/njClipZ.o
 * zeebo: ports/zeebo/src/njClipZ.c
 * ulps: 0 */
#include "../oracle.h"

float _nj_near_clip_;
float _nj_far_clip_;
void njClipZ(float n, float f);

void oracle_run(void)
{
    static const float v[] = {-0.5F, -1.0F, -1.5F, -100.0F, -65534.0F, -65535.0F, -70000.0F, 0.0F, 3.0F, -2.0F};
    int i;
    int j;

    for (i = 0; i < 10; i++) {
        for (j = 0; j < 10; j++) {
            njClipZ(v[i], v[j]);
            emit("f_near", fbits(_nj_near_clip_));
            emit("f_far", fbits(_nj_far_clip_));
        }
    }
}
