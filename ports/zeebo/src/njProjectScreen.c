/* Zeebo replacement for sdk/ninja/njProjectScreen.c, whose body is SH-4 assembly (#pragma inline_asm). Read from the
 * assembly, not from the Dreamcast's C: each comment says what the instructions do. */
#include <ninja.h>

/* the macro that routes the game's calls through the port's projection is not this body's */
#undef njProjectScreen

/* the asm transforms (x, y, z, 1) by m (translation at 12..14, or XMTRX where m is null), then
 * x' = cx + dist * x / z * aspect_x and y' = cy + dist * y / z * aspect_y, each product taken
 * in the asm's order: dist * x, then * (1/z), then * aspect */
void njProjectScreen(NJS_MATRIX *m, NJS_POINT3 *p3, NJS_POINT2 *p2)
{
    Float x;
    Float y;
    Float z;
    Float inv;

    if (m == NULL) {
        shz_vec4_t v = shz_xmtrx_transform_vec4(shz_vec4_init(p3->x, p3->y, p3->z, 1.0F));

        x = v.x;
        y = v.y;
        z = v.z;
    } else {
        const Float *a = *m;

        x = a[0] * p3->x + a[4] * p3->y + a[8] * p3->z + a[12];
        y = a[1] * p3->x + a[5] * p3->y + a[9] * p3->z + a[13];
        z = a[2] * p3->x + a[6] * p3->y + a[10] * p3->z + a[14];
    }
    inv = 1.0F / z;
    p2->x = _nj_screen_.dist * x * inv * _nj_scr_aspect_x_ + _nj_screen_.cx;
    p2->y = _nj_screen_.dist * y * inv * _nj_scr_aspect_y_ + _nj_screen_.cy;
}
