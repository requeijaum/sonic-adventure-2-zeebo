/* Zeebo bodies for the three assembly routines modules/shared/vertex_colors.c leaves out under
 * ZEEBO (#pragma asm, SH-4): vlist_copy_shaded, vlist_shade and point_midpoint. Read from the
 * assembly. The asm of the first two spins for ever unless the word after the chunk is NJD_CE
 * (255), which the header documents as a trap; here they return 0 either way. They also run a
 * list of no vertices zero times, where the asm's DT loop would run 2^32. */
#include <ninja.h>
#include "draw/chunk.h"
#include "shared/vertex_colors.h"

/* each of the four bytes of a vertex color times the same byte of color, keeping the high byte of
 * the 16-bit product (MULU.W, then the product's bits 8 to 15 back in the byte's place) */
static Uint32 shade_word(Uint32 vertex, Uint32 color)
{
    Uint32 out = 0;
    Uint32 shift;

    for (shift = 0; shift < 32; shift += 8) {
        Uint32 product = ((vertex >> shift) & 0xFF) * ((color >> shift) & 0xFF);

        out |= ((product >> 8) & 0xFF) << shift;
    }
    return out;
}

/* copy the chunk's two head words and each vertex (its point as it is, its color shaded), then
 * the word after the chunk */
Sint32 vlist_copy_shaded(Sint32 *dst, Sint32 *vlist, Uint32 color, Uint32 mask)
{
    Uint32 count = CHUNK_VERTEX_COUNT(vlist);
    Uint32 i;

    (void)mask;
    dst[0] = vlist[0];
    dst[1] = vlist[1];
    dst += CHUNK_HEAD_WORDS;
    vlist += CHUNK_HEAD_WORDS;
    for (i = 0; i < count; i++) {
        dst[0] = vlist[0];
        dst[1] = vlist[1];
        dst[2] = vlist[2];
        dst[3] = (Sint32)shade_word((Uint32)vlist[3], color);
        dst += CHUNK_D8_WORDS;
        vlist += CHUNK_D8_WORDS;
    }
    dst[0] = vlist[0];
    return 0;
}

/* shade each vertex color of the chunk in place */
Sint32 vlist_shade(Sint32 *vlist, Uint32 color)
{
    Uint32 count = CHUNK_VERTEX_COUNT(vlist);
    Uint32 i;

    vlist += CHUNK_HEAD_WORDS;
    for (i = 0; i < count; i++) {
        vlist[3] = (Sint32)shade_word((Uint32)vlist[3], color);
        vlist += CHUNK_D8_WORDS;
    }
    return 0;
}

/* mid = (from + to) * 0.5, each sum then the product by 0.5 as the asm takes them */
void point_midpoint(NJS_POINT3 *from, NJS_POINT3 *to, NJS_POINT3 *mid)
{
    mid->x = (from->x + to->x) * 0.5F;
    mid->y = (from->y + to->y) * 0.5F;
    mid->z = (from->z + to->z) * 0.5F;
}
