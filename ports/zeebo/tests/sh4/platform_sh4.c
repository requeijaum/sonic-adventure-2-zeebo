#include "scif.h"
#include "oracle.h"

void emit(const char *tag, unsigned value)
{
    scif_puts(tag);
    scif_putc(' ');
    scif_hex(value);
    scif_putc('\n');
}

void test_main(void)
{
    scif_init();
    oracle_run();
    scif_puts("DONE\n");
}
