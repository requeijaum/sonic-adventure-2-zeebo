/* njProjectScreen (matrix path, FIPR): sdk/ninja/njProjectScreen.c (SH-4 asm) against ports/zeebo/src/njProjectScreen.c.
 * Needs the patched qemu.
 * sh4: build/dc/sdk/ninja/njProjectScreen.o
 * zeebo: ports/zeebo/src/njProjectScreen.c
 * ulps: 0 */
#include "../oracle.h"

struct screen { float dist, w, h, cx, cy; };
struct screen _nj_screen_ = {500.0F, 640.0F, 480.0F, 320.0F, 240.0F};
float _nj_scr_aspect_x_ = 1.0F;
float _nj_scr_aspect_y_ = 1.0F;
void njProjectScreen(float (*m)[16], float *p3, float *p2);

void oracle_run(void)
{
    int i;
    int k;

    for (i = 0; i < 100; i++) {
        float m[16];
        float p[3];
        float out[2];

        for (k = 0; k < 16; k++) {
            m[k] = (k % 5 == 0) ? 1.0F + rndf(0.5F) : rndf(0.5F);
        }
        m[14] = 50.0F + rndf(20.0F);
        p[0] = rndf(30.0F);
        p[1] = rndf(30.0F);
        p[2] = rndf(30.0F);
        _nj_scr_aspect_x_ = (i & 1) ? 0.75F : 1.0F;
        _nj_scr_aspect_y_ = (i & 2) ? 1.25F : 1.0F;
        njProjectScreen((float (*)[16])m, p, out);
        emit("f_x", fbits(out[0]));
        emit("f_y", fbits(out[1]));
    }
}
