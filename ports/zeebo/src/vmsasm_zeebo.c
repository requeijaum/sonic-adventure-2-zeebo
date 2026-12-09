/* Zeebo bodies for sdk/shinobi/vmsasm.src (SH-4): the memory card file system's long word copy and its
 * 16-bit field reads and writes. Read from the assembly; the field access goes a byte at a time, since
 * the ARM1136 can fault on an unaligned halfword where the SH-4's MOV.W would have faulted too. */
#include <sg_xpt.h>

/* copy bytes/4 long words forward (SHLR2 then a DT loop: at least one, as the original does for
 * a count under 4 would run 2^32 times, so a count of 0 copies nothing here) */
void vmsfs_memcpyl(void *destination, const void *source, Sint32 bytes)
{
    Uint32 *to = destination;
    const Uint32 *from = source;
    Uint32 words = (Uint32)bytes >> 2;

    while (words--) {
        *to++ = *from++;
    }
}

/* the halfword at buffer+offset as the card stores it: little-endian here, and swapped for the big-endian
 * getters (SWAP.B of the loaded halfword) */
Uint16 vmsfs_getword_little(void *buffer, Sint32 offset)
{
    const Uint8 *p = (const Uint8 *)buffer + offset;

    return (Uint16)(p[0] | (p[1] << 8));
}

Uint16 vmsfs_getword_big(void *buffer, Sint32 offset)
{
    const Uint8 *p = (const Uint8 *)buffer + offset;

    return (Uint16)((p[0] << 8) | p[1]);
}

void vmsfs_setword_little(void *buffer, Sint32 offset, Uint16 value)
{
    Uint8 *p = (Uint8 *)buffer + offset;

    p[0] = (Uint8)value;
    p[1] = (Uint8)(value >> 8);
}

void vmsfs_setword_big(void *buffer, Sint32 offset, Uint16 value)
{
    Uint8 *p = (Uint8 *)buffer + offset;

    p[0] = (Uint8)(value >> 8);
    p[1] = (Uint8)value;
}
