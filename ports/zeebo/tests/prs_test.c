/* prs_decompress (ports/zeebo/src/prs_zeebo.c) against the tree's validating decoder
 * (engine/dc/prs_checked.c) on PRS files: same size, same bytes. A null destination to
 * prs_decompress_checked measures the decoded size first.
 *
 *   cc -O2 -w -DNONMATCHING -idirafter sdk/include -idirafter src -idirafter . -Dprs_decompress=zeebo_prs_decompress \
 *      -c -o /tmp/z.o ports/zeebo/src/prs_zeebo.c
 *   cc -O2 -w -DNONMATCHING -idirafter sdk/include -idirafter src -idirafter . -c -o /tmp/c.o engine/dc/prs_checked.c
 *   cc -O2 -w -DNONMATCHING -idirafter sdk/include -idirafter src -idirafter . -o /tmp/prs_test ports/zeebo/tests/prs_test.c /tmp/z.o /tmp/c.o
 *   /tmp/prs_test orig/SONIC2/*.PRS
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "system/prs.h"

Sint32 zeebo_prs_decompress(const void *from, void *to);

int main(int argc, char **argv)
{
    int bad = 0;
    int n = 0;
    long total = 0;
    int i;

    for (i = 1; i < argc; i++) {
        FILE *f = fopen(argv[i], "rb");
        long sz;
        unsigned char *in;
        unsigned char *a;
        unsigned char *b;
        Uint32 size = 0;

        if (!f) {
            continue;
        }
        fseek(f, 0, SEEK_END);
        sz = ftell(f);
        rewind(f);
        in = calloc(sz + 8, 1);
        if (fread(in, 1, sz, f) != (size_t)sz) {
            return 2;
        }
        fclose(f);
        if (!prs_decompress_checked(in, (Uint32)sz, NULL, 0x10000000, NULL, &size)) {
            printf("%s: checked decoder refuses it\n", argv[i]);
            bad++;
            free(in);
            continue;
        }
        a = calloc(size + 64, 1);
        b = calloc(size + 64, 1);
        if (!prs_decompress_checked(in, (Uint32)sz, a, size + 64, NULL, NULL) ||
            zeebo_prs_decompress(in, b) != (Sint32)size || memcmp(a, b, size)) {
            printf("%s: MISMATCH (checked size %u)\n", argv[i], size);
            bad++;
        }
        n++;
        total += size;
        free(in);
        free(a);
        free(b);
    }
    printf("files %d, bytes decoded %ld, mismatches %d\n", n, total, bad);
    return bad != 0;
}
