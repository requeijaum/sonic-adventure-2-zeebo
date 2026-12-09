/* Z1 selftest: ported code run on the Zeebo. No BREW header here, so the file builds on the host
 * too. Each test returns 0 where it passes. Float tests use values a binary float holds exactly. */
#include "selftest_data.h"

int prs_decompress(const void *from, void *to);
int setjmp(int *env);
void longjmp(int *env, int value);
unsigned short vmsfs_getword_big(void *buffer, int offset);
unsigned short vmsfs_getword_little(void *buffer, int offset);
void vmsfs_setword_big(void *buffer, int offset, unsigned short value);
void vmsfs_memcpyl(void *destination, const void *source, int bytes);

static unsigned char selftest_out[SELFTEST_TEXT_LEN + 64];

static unsigned fnv1a(const unsigned char *p, int n)
{
    unsigned h = 2166136261u;
    int i;

    for (i = 0; i < n; i++) {
        h = (h ^ p[i]) * 16777619u;
    }
    return h;
}

/* prs_decompress (ports/zeebo/src/prs_zeebo.c) on a stream made by gen_selftest.py */
int selftest_prs(void)
{
    int n = prs_decompress(selftest_prs_stream, selftest_out);

    if (n != SELFTEST_TEXT_LEN) {
        return 1;
    }
    return fnv1a(selftest_out, n) == SELFTEST_TEXT_FNV ? 0 : 2;
}

/* soft float: the compiler calls libgcc's __aeabi_fmul/fadd/fdiv, as there is no VFP */
int selftest_float(void)
{
    volatile float a = 1.5F;
    volatile float b = 2.25F;
    volatile float c = 0.125F;
    float r = a * b + c;
    float q = r / 0.5F;

    if ((int)(r * 1000.0F) != 3500) {
        return 1;
    }
    return (int)(q * 1000.0F) == 7000 ? 0 : 2;
}

/* 64-bit integer division and modulo, which the SH-4 code leans on through libgcc */
int selftest_div(void)
{
    volatile unsigned long long x = 1000000007ULL * 12345ULL + 678ULL;
    volatile unsigned long long y = 12345ULL;

    if (x / y != 1000000007ULL) {
        return 1;
    }
    return (x % y == 678ULL) ? 0 : 2;
}

/* setjmp/longjmp: the second return carries the value (0 becomes 1) and callee-saved locals survive */
static int jump_env[38];

static void jump_out(int v)
{
    longjmp(jump_env, v);
}

int selftest_jump(void)
{
    volatile int keep = 7;
    int r = setjmp(jump_env);

    if (r == 0) {
        keep = 11;
        jump_out(5);
        return 1;
    }
    if (r != 5 || keep != 11) {
        return 2;
    }
    r = setjmp(jump_env);
    if (r == 0) {
        jump_out(0);
        return 3;
    }
    return r == 1 ? 0 : 4;
}

/* vmsfs: the card's 16-bit fields, little and big endian, and the long word copy */
int selftest_vms(void)
{
    unsigned char buf[16] = {0x34, 0x12, 0xAB, 0xCD, 0, 0, 0, 0, 1, 2, 3, 4, 5, 6, 7, 8};
    unsigned char dst[8] = {0};

    if (vmsfs_getword_little(buf, 0) != 0x1234 || vmsfs_getword_big(buf, 0) != 0x3412) {
        return 1;
    }
    vmsfs_setword_big(buf, 4, 0xA1B2);
    if (buf[4] != 0xA1 || buf[5] != 0xB2) {
        return 2;
    }
    vmsfs_memcpyl(dst, buf + 8, 8);
    return (dst[0] == 1 && dst[3] == 4 && dst[4] == 5 && dst[7] == 8) ? 0 : 3;
}

/* fibers: the main thread becomes a fiber, two fibers of their own stacks pass control around a counter, and the
 * order they ran in is checked */
typedef struct { void *sp; void *data; } fbr_rec;
int syFbrInit(void *work, int n);
fbr_rec *syFbrConvertThreadToFiber(void *data);
fbr_rec *syFbrCreateFiber(void *stack, unsigned size, void (*func)(void *), void *arg);
void syFbrSwitchToFiber(fbr_rec *fbr);

/* what syFbrPreInit stores to: syhw.c's, not linked in here */
int sygIntMode __attribute__((weak)); /* weak: the game build links the tree's own */
void *sygIntStack __attribute__((weak));

static fbr_rec fib_table[4];
static unsigned char fib_stack_a[2048] __attribute__((aligned(8)));
static unsigned char fib_stack_b[2048] __attribute__((aligned(8)));
static fbr_rec *fib_main;
static fbr_rec *fib_a;
static fbr_rec *fib_b;
static int fib_log[8];
static int fib_n;

static void fib_body(void *arg)
{
    int id = (int)(long)arg;
    int round;

    for (round = 0; round < 3; round++) {
        volatile int keep = id * 10 + round;

        fib_log[fib_n++] = id;
        syFbrSwitchToFiber(id == 1 ? fib_b : fib_a);
        if (keep != id * 10 + round) {
            fib_log[7] = -1;
        }
    }
    fib_log[fib_n++] = 100 + id;
    syFbrSwitchToFiber(fib_main);
}

int selftest_fibers(void)
{
    if (syFbrInit(fib_table, 4) != 0) {
        return 1;
    }
    fib_main = syFbrConvertThreadToFiber(0);
    fib_a = syFbrCreateFiber(fib_stack_a, sizeof fib_stack_a, fib_body, (void *)1);
    fib_b = syFbrCreateFiber(fib_stack_b, sizeof fib_stack_b, fib_body, (void *)2);
    if (!fib_main || !fib_a || !fib_b) {
        return 2;
    }
    syFbrSwitchToFiber(fib_a);
    /* a, b, a, b, a, b, then a finished (101) and handed back to main */
    if (fib_n != 7 || fib_log[0] != 1 || fib_log[1] != 2 || fib_log[2] != 1 || fib_log[3] != 2 || fib_log[4] != 1 ||
        fib_log[5] != 2 || fib_log[6] != 101 || fib_log[7] == -1) {
        return 3;
    }
    return 0;
}
