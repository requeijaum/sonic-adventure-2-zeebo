/* gdfs_zeebo.c over a stdio file service, against the contracts in shinobi.h.
 *   (compile gdfs_zeebo.c with the flags tests/sh4/oracle.py gives the host side, then:)
*   cc -O1 -w -include unistd.h -o /tmp/gdfs_test ports/zeebo/tests/gdfs_test.c /tmp/g.o && /tmp/gdfs_test */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef int Sint32;
typedef int Bool;
typedef struct GDS_FS_HANDLE *GDFS;
Sint32 gdFsInit(Sint32, void *, Sint32, void *);
GDFS gdFsOpen(const char *, void *);
void gdFsClose(GDFS);
int gdFsGetFileSize(GDFS, Sint32 *);
Sint32 gdFsSeek(GDFS, Sint32, Sint32);
Sint32 gdFsTell(GDFS);
Sint32 gdFsCheckEof(GDFS, Bool *);
Sint32 gdFsRead(GDFS, Sint32, void *);
Sint32 gdFsGetStat(GDFS);
Sint32 gdFsChangeDir(const char *);
Sint32 gdFsStopRd(GDFS);
Sint32 gdFsWaitCompleteReq(GDFS);

static char root[256];

void *zeebo_file_open(const char *path, int *size)
{
    char full[512];
    FILE *f;

    {
        char up[400];
        int i;
        for (i = 0; path[i] && i < 399; i++) up[i] = (char)toupper((unsigned char)path[i]);
        up[i] = 0;
        snprintf(full, sizeof full, "%s/%s", root, up);   /* the service finds the file whatever its case */
    }
    f = fopen(full, "rb");
    if (!f) return 0;
    fseek(f, 0, SEEK_END);
    *size = (int)ftell(f);
    return f;
}
int zeebo_file_read(void *f, int off, void *buf, int bytes)
{
    fseek(f, off, SEEK_SET);
    return (int)fread(buf, 1, bytes, f);
}
void zeebo_file_close(void *f) { fclose(f); }

static int fails;
#define CHECK(c) do { if (!(c)) { if (fails < 10) printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)

int main(void)
{
    char cmd[400];
    unsigned char *buf = aligned_alloc(32, 8192);
    GDFS f;
    Sint32 size;
    Bool eof;
    int i;

    snprintf(root, sizeof root, "%s/gdfs_test_%d", getenv("TMPDIR") ? getenv("TMPDIR") : "/tmp", (int)getpid());
    snprintf(cmd, sizeof cmd, "mkdir -p %s/SONIC2 && head -c 5000 /dev/urandom > %s/SONIC2/A.BIN && head -c 4096 /dev/urandom > %s/SONIC2/B.BIN", root, root, root);
    system(cmd);
    CHECK(gdFsInit(8, 0, 0, 0) == 0);
    CHECK(gdFsOpen("A.BIN", 0) == 0);       /* not at the root */
    CHECK(gdFsChangeDir("SONIC2") == 0);
    f = gdFsOpen("a.bin;1", 0);              /* the case and the version are free */
    CHECK(f != 0);
    CHECK(gdFsGetFileSize(f, &size) && size == 5000);
    CHECK(gdFsGetStat(f) == 0);
    CHECK(gdFsRead(f, 1, buf) == 0 && gdFsTell(f) == 1 && gdFsGetStat(f) == 1);
    CHECK(gdFsCheckEof(f, &eof) == 0 && !eof);
    memset(buf, 0xEE, 8192);
    CHECK(gdFsRead(f, 9, buf) == 0 && gdFsTell(f) == 3);    /* cut to the 2 sectors left */
    for (i = 5000 - 2048; i < 4096; i++) CHECK(buf[i] == 0);  /* zero past the end */
    CHECK(gdFsCheckEof(f, &eof) == 0 && eof);
    CHECK(gdFsRead(f, 1, buf) == 0 && gdFsTell(f) == 3);
    CHECK(gdFsSeek(f, 0, 0) == 0 && gdFsTell(f) == 0);
    CHECK(gdFsSeek(f, 4, 0) == -17);        /* GDD_ERR_OFS: past the end (3 sectors) */
    CHECK(gdFsSeek(f, -1, 2) == 0 && gdFsTell(f) == 2);
    CHECK(gdFsSeek(f, 1, 7) == -16);        /* GDD_ERR_SEEK */
    CHECK(gdFsStopRd(f) == 0 && gdFsGetStat(f) == 0);
    gdFsClose(f);
    CHECK(gdFsTell(f) == 0 && gdFsGetStat(f) == -10);        /* a closed handle */
    CHECK(gdFsChangeDir("..") == 0 && gdFsOpen("B.BIN", 0) == 0);
    CHECK(gdFsChangeDir("/SONIC2") == 0 && (f = gdFsOpen("B.BIN", 0)) != 0);
    gdFsClose(f);
    CHECK(gdFsChangeDir("SONIC2/..") == 0);
    printf("%s (%d failures)\n", fails ? "FAILED" : "gdfs ok", fails);
    snprintf(cmd, sizeof cmd, "rm -rf %s", root);
    system(cmd);
    return fails != 0;
}
