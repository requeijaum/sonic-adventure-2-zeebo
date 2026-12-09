/* vlist_shade, vlist_copy_shaded, point_midpoint: modules/shared/vertex_colors.c (SH-4 asm) against
 * ports/zeebo/src/vertex_colors_zeebo.c. The chunk is a D8 vertex list: 2 head words (the second holds the
 * count in its high half), then 4 words a vertex (point, color), then the end word NJD_CE (255).
 * sh4: build/dc/modules/shared/vertex_colors.o
 * zeebo: ports/zeebo/src/vertex_colors_zeebo.c
 * ulps: 0 */
#include "../oracle.h"

int vlist_shade(int *vlist, unsigned color);
int vlist_copy_shaded(int *dst, int *vlist, unsigned color, unsigned mask);
void point_midpoint(float *from, float *to, float *mid);

static void dump(const char *tag, const int *w, int n)
{
    int i;

    for (i = 0; i < n; i++) {
        emit(tag, (unsigned)w[i]);
    }
}

void oracle_run(void)
{
    int round;

    for (round = 0; round < 40; round++) {
        int count = 1 + (int)(rnd() % 6);
        int src[2 + 6 * 4 + 1];
        int dst[2 + 6 * 4 + 1];
        int i;
        unsigned color = rnd() * 2654435761u;

        src[0] = 0x00000a00 | 0x1;
        src[1] = count << 16 | (count * 4 + 1);
        for (i = 0; i < count * 4; i++) {
            src[2 + i] = (int)(rnd() * 2654435761u);
        }
        src[2 + count * 4] = 255;
        for (i = 0; i < 2 + count * 4 + 1; i++) {
            dst[i] = 0x55555555;
        }
        vlist_copy_shaded(dst, src, color, 0);
        dump("copy", dst, 2 + count * 4 + 1);
        vlist_shade(src, color);
        dump("shade", src, 2 + count * 4 + 1);
    }
    for (round = 0; round < 50; round++) {
        float a[3] = {rndf(90.0F), rndf(90.0F), rndf(90.0F)};
        float b[3] = {rndf(90.0F), rndf(90.0F), rndf(90.0F)};
        float m[3];

        point_midpoint(a, b, m);
        emit("f_mx", fbits(m[0]));
        emit("f_my", fbits(m[1]));
        emit("f_mz", fbits(m[2]));
    }
}
