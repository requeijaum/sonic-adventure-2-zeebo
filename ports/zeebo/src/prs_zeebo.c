/* Zeebo body for prs_decompress, whose body is src/system/prs.src (SH-4). Written from the
 * format the assembly documents at its top (the file is not assembled here):
 *
 *   1 b        the byte b
 *   00 x y b   copy 2x+y+2 bytes (2-5) from 256-b back (1-256)
 *   01 w       copy (w&7)+2 bytes (3-9) from 8192-(w>>3) back (1-8192)
 *   01 w n     the same, with w&7 0: copy n+1 bytes (1-256), from 1-8191 back
 *   01 0       the end
 *
 * control bits come from the low end of a control byte, read whenever none is left; w is a
 * little-endian word. like the original it checks nothing: engine/dc/prs_checked.c is the
 * validating decoder. */
#include "system/prs.h"

Sint32 prs_decompress(const void *from, void *to)
{
    const Uint8 *in = from;
    Uint8 *out = to;
    Uint8 *start = out;
    Uint32 control = *in++;
    int bits = 8;

#define PRS_BIT(var)                                                           \
    do {                                                                       \
        if (bits == 0) {                                                       \
            control = *in++;                                                   \
            bits = 8;                                                          \
        }                                                                      \
        (var) = control & 1;                                                   \
        control >>= 1;                                                         \
        bits--;                                                                \
    } while (0)

    for (;;) {
        Uint32 bit;
        Sint32 distance;
        Uint32 length;

        PRS_BIT(bit);
        if (bit) {
            *out++ = *in++;
            continue;
        }
        PRS_BIT(bit);
        if (!bit) {
            Uint32 x;
            Uint32 y;

            PRS_BIT(x);
            PRS_BIT(y);
            length = ((x << 1) | y) + 2;
            distance = (Sint32)*in++ - 256;
        } else {
            Uint32 low = *in++;
            Uint32 high = *in++;
            Uint32 w = low | (high << 8);

            if (w == 0) {
                break;
            }
            distance = (Sint32)(w >> 3) - 8192;
            length = low & 7;
            if (length != 0) {
                length += 2;
            } else {
                length = (Uint32)*in++ + 1;
            }
        }
        /* a forward byte copy, so that a copy may run over its own output */
        while (length--) {
            *out = out[distance];
            out++;
        }
    }
#undef PRS_BIT
    return (Sint32)(out - start);
}
