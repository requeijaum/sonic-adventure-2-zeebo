/* The file service of include/zeebo_file.h over BREW's IFileMgr: what gdfs_zeebo.c reads the game's files through.
 * Loose files in the applet's storage, one IFile each. (The SA1 port packs its assets in ZPAK containers to spare the
 * eNAND's small files; the SA2 port can add that behind this same interface.) Written for this port from the BREW
 * file API as the SA1 port's zfile.c uses it. */
#include <AEEStdLib.h>
#include <AEEShell.h>
#include <AEEClassIDs.h>
#include <AEEFile.h>

#include "zeebo_file.h"

static IFileMgr *file_mgr;

/* take the file manager from the shell; 0 on success */
int zfile_init(IShell *shell)
{
    if (file_mgr != NULL) {
        return 0;
    }
    if (ISHELL_CreateInstance(shell, AEECLSID_FILEMGR, (void **)&file_mgr) != SUCCESS) {
        file_mgr = NULL;
        return -1;
    }
    return 0;
}

void zfile_exit(void)
{
    if (file_mgr != NULL) {
        IFILEMGR_Release(file_mgr);
        file_mgr = NULL;
    }
}

/* the name as the package has it, then in lower case: BREW's file system is case sensitive and the disc's names
 * are not, and the package is generated in lower case */
static IFile *open_either(const char *path)
{
    char low[128];
    IFile *f;
    int i;

    f = IFILEMGR_OpenFile(file_mgr, path, _OFM_READ);
    if (f != NULL) {
        return f;
    }
    for (i = 0; path[i] != 0 && i < (int)sizeof low - 1; i++) {
        low[i] = (char)((path[i] >= 'A' && path[i] <= 'Z') ? path[i] + 32 : path[i]);
    }
    low[i] = 0;
    return IFILEMGR_OpenFile(file_mgr, low, _OFM_READ);
}

/* the names that were not there. The disc's files do not appear later, and the event scan asks for a thousand names a pass, each
 * a call into BREW's file manager: a miss is remembered (by a 32-bit hash; a collision would hide a file, so the table keeps the
 * hash of the lower-cased name and a second one) */
#define MISS_SLOTS 8192
static unsigned miss_a[MISS_SLOTS], miss_b[MISS_SLOTS];

static void name_hash(const char *path, unsigned *a, unsigned *b)
{
    unsigned h1 = 2166136261u, h2 = 5381u;

    for (; *path; path++) {
        unsigned c = (unsigned char)((*path >= 'A' && *path <= 'Z') ? *path + 32 : *path);

        h1 = (h1 ^ c) * 16777619u;
        h2 = h2 * 33u + c;
    }
    *a = h1 | 1u;
    *b = h2;
}

void *zeebo_file_open(const char *path, int *size)
{
    IFile *f;
    FileInfo info;
    unsigned a, b, slot;

    if (file_mgr == NULL || path == NULL) {
        return NULL;
    }
    name_hash(path, &a, &b);
    for (slot = a % MISS_SLOTS; miss_a[slot] != 0; slot = (slot + 1) % MISS_SLOTS) {
        if (miss_a[slot] == a && miss_b[slot] == b) {
            return NULL;
        }
    }
    f = open_either(path);
    if (f == NULL) {
        miss_a[slot] = a;
        miss_b[slot] = b;
        return NULL;
    }
    if (IFILE_GetInfo(f, &info) != SUCCESS) {
        IFILE_Release(f);
        return NULL;
    }
    *size = (int)info.dwSize;
    {
        static unsigned opens;

        if ((++opens % 20000) == 1) {
            extern void zeebo_note(const char *what, unsigned value);
            zeebo_note(path, opens);
        }
    }
    return f;
}

int zeebo_file_read(void *file, int offset, void *buf, int bytes)
{
    IFile *f = (IFile *)file;
    int got;

    if (IFILE_Seek(f, _SEEK_START, offset) != SUCCESS) {
        return -1;
    }
    got = (int)IFILE_Read(f, (char *)buf, (uint32)bytes);
    return got;
}

void zeebo_file_close(void *file)
{
    if (file != NULL) {
        IFILE_Release((IFile *)file);
    }
}

/* a small file whole (the config files zeebo_egl.c looks for); its length, 0 or below where there is none */
int zfile_read(const char *path, void *dst, int cap)
{
    int size = 0;
    void *f = zeebo_file_open(path, &size);
    int got;

    if (f == NULL) {
        return -1;
    }
    got = zeebo_file_read(f, 0, dst, size < cap ? size : cap);
    zeebo_file_close(f);
    return got;
}

/* the applet's check of the service: write a file, read it back through the interface. 0 where it all agrees */
int zfile_selftest(void)
{
    static const char name[] = "sa2z_selftest.bin";
    char data[64];
    char back[16];
    IFile *w;
    void *r;
    int size = 0;
    int i;

    if (file_mgr == NULL) {
        return 1;
    }
    for (i = 0; i < 64; i++) {
        data[i] = (char)(i * 3 + 1);
    }
    if (IFILEMGR_Test(file_mgr, name) == SUCCESS) {
        IFILEMGR_Remove(file_mgr, name);
    }
    w = IFILEMGR_OpenFile(file_mgr, name, _OFM_CREATE);
    if (w == NULL) {
        return 2;
    }
    if (IFILE_Write(w, data, 64) != 64) {
        IFILE_Release(w);
        return 3;
    }
    IFILE_Release(w);
    if (zeebo_file_open("no_such_file.bin", &size) != NULL) {
        return 4;
    }
    r = zeebo_file_open("SA2Z_SELFTEST.BIN", &size); /* the upper-case name finds the lower-case file */
    if (r == NULL || size != 64) {
        return 5;
    }
    if (zeebo_file_read(r, 20, back, 16) != 16) {
        zeebo_file_close(r);
        return 6;
    }
    for (i = 0; i < 16; i++) {
        if (back[i] != data[20 + i]) {
            zeebo_file_close(r);
            return 7;
        }
    }
    zeebo_file_close(r);
    IFILEMGR_Remove(file_mgr, name);
    return 0;
}
