/* memcpy, memmove and memset for the Zeebo: sdk/runtime's (memcpy.c, memset.c) are the Dreamcast's, with SH4ZAM's copy for
 * blocks in the console's RAM, which the compiler turns into an endless loop on the ARM. Plain loops here, long words where
 * both pointers and the size are multiples of 4. -fno-tree-loop-distribute-patterns keeps the compiler from turning the
 * loops back into calls of these functions. */
typedef unsigned long size_t;

void *memmove(void *dst, const void *src, size_t n)
{
    unsigned char *d = (unsigned char *)dst;
    const unsigned char *s = (const unsigned char *)src;

    if (d == s || n == 0) {
        return dst;
    }
    if (d < s || d >= s + n) {
        if ((((unsigned long)d | (unsigned long)s | n) & 3) == 0) {
            unsigned *dw = (unsigned *)d;
            const unsigned *sw = (const unsigned *)s;

            for (n >>= 2; n; n--) {
                *dw++ = *sw++;
            }
        } else {
            while (n--) {
                *d++ = *s++;
            }
        }
    } else {
        d += n;
        s += n;
        while (n--) {
            *--d = *--s;
        }
    }
    return dst;
}

void *memcpy(void *dst, const void *src, size_t n)
{
    return memmove(dst, src, n);
}

void *memset(void *dst, int c, size_t n)
{
    unsigned char *d = (unsigned char *)dst;
    unsigned char b = (unsigned char)c;

    if (((unsigned long)d & 3) == 0 && n >= 4) {
        unsigned w = b * 0x01010101u;
        unsigned *dw = (unsigned *)d;

        for (; n >= 4; n -= 4) {
            *dw++ = w;
        }
        d = (unsigned char *)dw;
    }
    while (n--) {
        *d++ = b;
    }
    return dst;
}
