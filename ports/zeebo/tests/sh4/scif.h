/* the r2d board's first serial, the SH7750 SCI at 0xffe00000, which qemu sends to -serial (the SCIF at 0xffe80000 is the second): write a byte to TDR once SCR has TE set */
#ifndef SCIF_H
#define SCIF_H
#define SCIF_BASE 0xffe00000u
static inline void scif_init(void)
{
    *(volatile unsigned short *)(SCIF_BASE + 0x08) = 0x0030; /* SCR: TE | RE */
}
static inline void scif_putc(char c)
{
    *(volatile unsigned char *)(SCIF_BASE + 0x0c) = (unsigned char)c;
}
static inline void scif_puts(const char *s)
{
    while (*s) {
        scif_putc(*s++);
    }
}
static inline void scif_hex(unsigned v)
{
    int i;
    for (i = 28; i >= 0; i -= 4) {
        scif_putc("0123456789abcdef"[(v >> i) & 15]);
    }
}
#endif
