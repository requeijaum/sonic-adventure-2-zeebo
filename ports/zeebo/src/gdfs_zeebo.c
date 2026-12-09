/* Zeebo bodies for the GD-ROM file system the game uses (sdk/shinobi/gdfs*.c over the drive driver gdGdc*): the same
 * gdFs calls over zeebo_file.h, one file at a time. This is the SA1 port's choice too (its zgdfs.c): the assets live
 * as files in the applet's storage, not as a disc image. A read completes inside its call, so a handle is never left
 * in GDD_STAT_READ and the server has nothing to run; the contracts are shinobi.h's.
 *
 * What is here is the part the game calls (loader, texture, event loader, sbinit and main): open, close, size, seek,
 * tell, eof, read, request-read, stop, stat, the directory change, init and the error callback. A tray never opens. The
 * table of contents is zeroed. Left out because nothing calls it: directory records, CD audio (gdFsDa*), the DMA
 * transfer calls, gdFsOpenRange. */
#include <sg_xpt.h>
#include <shinobi.h>
#include "zeebo_file.h"

#define HANDLES 8
#define PATH_BYTES 96

struct zfile_handle {
    void *file; /* null: free */
    Sint32 size; /* bytes */
    Sint32 pos; /* the next read's sector */
    Sint32 stat;
    Sint32 err;
    Sint32 transferred; /* bytes the last request moved */
    GDFS_ERRFUNC err_func;
    void *err_obj;
};

static struct zfile_handle handles[HANDLES];
static char cwd[PATH_BYTES];
/* the directory the game changed to ("sonic2"): the audio side builds its file names from it */
const char *zeebo_gdfs_cwd(void)
{
    return cwd;
}

static GDFS_ERRFUNC global_err_func;
static void *global_err_obj;

static struct zfile_handle *live(GDFS gdfs)
{
    struct zfile_handle *h = (struct zfile_handle *)gdfs;

    if (h == NULL || h < handles || h >= handles + HANDLES || h->file == NULL) {
        return NULL;
    }
    return h;
}

static void note_error(struct zfile_handle *h, Sint32 err)
{
    h->err = err;
    h->stat = GDD_STAT_ERR;
    if (h->err_func != NULL) {
        h->err_func(h->err_obj, err);
    } else if (global_err_func != NULL) {
        global_err_func(global_err_obj, err);
    }
}

Sint32 gdFsInit(Sint32 max_open, void *gdfs_work, Sint32 max_dirent, void *dirbuf)
{
    int i;

    (void)max_open;
    (void)gdfs_work;
    (void)max_dirent;
    (void)dirbuf;
    for (i = 0; i < HANDLES; i++) {
        handles[i].file = NULL;
    }
    cwd[0] = 0;
    return GDD_ERR_OK;
}

void gdFsFinish(void)
{
    int i;

    for (i = 0; i < HANDLES; i++) {
        if (handles[i].file != NULL) {
            zeebo_file_close(handles[i].file);
            handles[i].file = NULL;
        }
    }
}

void gdFsExecServer(void)
{
}

Bool gdFsIsTrayOpen(void)
{
    return FALSE;
}

Sint32 gdFsGetToc(Sint32 type, void *buf)
{
    (void)type;
    (void)buf;
    return GDD_ERR_OK;
}

void gdFsEntryErrFuncAll(GDFS_ERRFUNC erfunc, void *obj)
{
    global_err_func = erfunc;
    global_err_obj = obj;
}

void gdFsEntryErrFunc(GDFS gdfs, GDFS_ERRFUNC erfunc, void *obj)
{
    struct zfile_handle *h = live(gdfs);

    if (h != NULL) {
        h->err_func = erfunc;
        h->err_obj = obj;
    }
}

/* directory records are not kept: the file service resolves a path whole. what the game might ask of them gets an answer
 * that says nothing is there */
GDFS_DIRREC gdFsCreateDirhn(void *dirbuf, Sint32 max_dirent)
{
    (void)max_dirent;
    return (GDFS_DIRREC)dirbuf;
}

Sint32 gdFsLoadDir(const char *dirname, GDFS_DIRREC gf_dirrec)
{
    (void)gf_dirrec;
    return gdFsChangeDir(dirname);
}

Sint32 gdFsSetDir(GDFS_DIRREC gf_dirrec)
{
    (void)gf_dirrec;
    return GDD_ERR_OK;
}

Sint32 gdFsGetDirInfo(const char *name, GDFS_DIRINFO *dirinfo)
{
    (void)name;
    (void)dirinfo;
    return GDD_ERR_NOTFOUND;
}

/* a range of the disc by sector has no file here */
GDFS gdFsOpenRange(Sint32 stsct, Sint32 nsct)
{
    (void)stsct;
    (void)nsct;
    return NULL;
}

/* the current directory: "X" goes into it, ".." out, "/X" from the root; the file service decides whether it exists */
Sint32 gdFsChangeDir(const char *dirname)
{
    int len;

    if (dirname == NULL) {
        return GDD_ERR_NOTFOUND;
    }
    if (dirname[0] == '/') {
        cwd[0] = 0;
        dirname++;
    }
    while (*dirname != 0) {
        char part[PATH_BYTES];
        int n = 0;

        while (dirname[n] != 0 && dirname[n] != '/' && n < PATH_BYTES - 1) {
            part[n] = dirname[n];
            n++;
        }
        part[n] = 0;
        dirname += n;
        if (*dirname == '/') {
            dirname++;
        }
        if (n == 0 || (n == 1 && part[0] == '.')) {
            continue;
        }
        len = 0;
        while (cwd[len] != 0) {
            len++;
        }
        if (n == 2 && part[0] == '.' && part[1] == '.') {
            while (len > 0 && cwd[len - 1] != '/') {
                len--;
            }
            if (len > 0) {
                len--;
            }
            cwd[len] = 0;
        } else {
            if (len + n + 2 >= PATH_BYTES) {
                return GDD_ERR_DIROVER;
            }
            if (len > 0) {
                cwd[len++] = '/';
            }
            for (n = 0; part[n] != 0; n++) {
                cwd[len++] = part[n];
            }
            cwd[len] = 0;
        }
    }
    return GDD_ERR_OK;
}

GDFS gdFsOpen(const char *fname, GDFS_DIRREC gf_dirrec)
{
    char path[PATH_BYTES];
    struct zfile_handle *h = NULL;
    int len = 0;
    int i;
    int size;
    void *file;

    (void)gf_dirrec;
    if (fname == NULL) {
        return NULL;
    }
    for (i = 0; i < HANDLES; i++) {
        if (handles[i].file == NULL) {
            h = &handles[i];
            break;
        }
    }
    if (h == NULL) {
        return NULL;
    }
    while (cwd[len] != 0 && len < PATH_BYTES - 2) {
        path[len] = cwd[len];
        len++;
    }
    if (len > 0) {
        path[len++] = '/';
    }
    for (i = 0; fname[i] != 0 && fname[i] != ';' && len < PATH_BYTES - 1; i++) {
        path[len++] = fname[i];
    }
    path[len] = 0;
    file = zeebo_file_open(path, &size);
    if (file == NULL) {
        return NULL;
    }
    h->file = file;
    h->size = size;
    h->pos = 0;
    h->stat = GDD_STAT_IDLE;
    h->err = GDD_ERR_OK;
    h->transferred = 0;
    h->err_func = NULL;
    h->err_obj = NULL;
    return (GDFS)h;
}

void gdFsClose(GDFS gdfs)
{
    struct zfile_handle *h = live(gdfs);

    if (h != NULL) {
        zeebo_file_close(h->file);
        h->file = NULL;
    }
}

Bool gdFsGetFileSize(GDFS gdfs, Sint32 *fsize)
{
    struct zfile_handle *h = live(gdfs);

    if (h == NULL || fsize == NULL) {
        return FALSE;
    }
    *fsize = h->size;
    return TRUE;
}

Bool gdFsGetFileSctSize(GDFS gdfs, Sint32 *fsctsize)
{
    struct zfile_handle *h = live(gdfs);

    if (h == NULL || fsctsize == NULL) {
        return FALSE;
    }
    *fsctsize = gdFsCalcSctSize(h->size);
    return TRUE;
}

Sint32 gdFsSeek(GDFS gdfs, Sint32 sctno, Sint32 type)
{
    struct zfile_handle *h = live(gdfs);
    Sint32 total;
    Sint32 target;

    if (h == NULL) {
        return GDD_ERR_ILLHNDL;
    }
    total = gdFsCalcSctSize(h->size);
    switch (type) {
    case GDD_SEEK_SET:
        target = sctno;
        break;
    case GDD_SEEK_CUR:
        target = h->pos + sctno;
        break;
    case GDD_SEEK_END:
        target = total + sctno;
        break;
    default:
        return GDD_ERR_SEEK;
    }
    if (target < 0 || target > total) {
        return GDD_ERR_OFS;
    }
    h->pos = target;
    return GDD_ERR_OK;
}

Sint32 gdFsTell(GDFS gdfs)
{
    struct zfile_handle *h = live(gdfs);

    return h != NULL ? h->pos : 0;
}

Sint32 gdFsCheckEof(GDFS gdfs, Bool *iseof)
{
    struct zfile_handle *h = live(gdfs);

    if (h == NULL) {
        return GDD_ERR_ILLHNDL;
    }
    *iseof = h->pos >= gdFsCalcSctSize(h->size);
    return GDD_ERR_OK;
}

/* the sectors of the request, cut to what the file has left, into buf; the last sector past the file's end is zero */
static Sint32 transfer(struct zfile_handle *h, Sint32 nsct, void *buf)
{
    Sint32 left = gdFsCalcSctSize(h->size) - h->pos;
    Sint32 bytes;
    Sint32 got;

    if (nsct > left) {
        nsct = left;
    }
    h->transferred = 0;
    h->stat = GDD_STAT_COMPLETE;
    if (nsct <= 0) {
        return 0;
    }
    bytes = nsct * GDD_FS_SCTSIZE;
    got = zeebo_file_read(h->file, h->pos * GDD_FS_SCTSIZE, buf, bytes);
    if (got < 0) {
        note_error(h, GDD_ERR_READ);
        return GDD_ERR_READ;
    }
    while (got < bytes) {
        ((Uint8 *)buf)[got++] = 0;
    }
    h->pos += nsct;
    h->transferred = bytes;
    return nsct;
}

Sint32 gdFsReqRd32(GDFS gdfs, Sint32 nsct, void *buf)
{
    struct zfile_handle *h = live(gdfs);

    if (h == NULL) {
        return GDD_ERR_ILLHNDL;
    }
    /* no 32-byte alignment asked: the module's data does not load at a multiple of 32 (see zeebo_prelude.h) */
    return transfer(h, nsct, buf);
}

Sint32 gdFsRead(GDFS gdfs, Sint32 nsct, void *buf)
{
    struct zfile_handle *h = live(gdfs);
    Sint32 got;

    if (h == NULL) {
        return GDD_ERR_ILLHNDL;
    }
    got = transfer(h, nsct, buf);
    return got < 0 ? got : GDD_ERR_OK;
}

Sint32 gdFsGetNumRd(GDFS gdfs)
{
    struct zfile_handle *h = live(gdfs);

    return h != NULL ? h->transferred : 0;
}

Sint32 gdFsStopRd(GDFS gdfs)
{
    struct zfile_handle *h = live(gdfs);

    if (h == NULL) {
        return GDD_ERR_ILLHNDL;
    }
    h->stat = GDD_STAT_IDLE;
    return GDD_ERR_OK;
}

Sint32 gdFsGetStat(GDFS gdfs)
{
    struct zfile_handle *h = live(gdfs);

    return h != NULL ? h->stat : GDD_ERR_ILLHNDL;
}

Sint32 gdFsGetErrStat(GDFS gdfs)
{
    struct zfile_handle *h = live(gdfs);

    return h != NULL ? h->err : 0;
}

/* a request is done when its call returns, so the wait is the state: complete or idle is OK */
Sint32 gdFsWaitCompleteReq(GDFS gdfs)
{
    struct zfile_handle *h = live(gdfs);

    if (h == NULL) {
        return GDD_ERR_ILLHNDL;
    }
    if (h->stat == GDD_STAT_COMPLETE) {
        return GDD_ERR_OK;
    }
    return h->stat == GDD_STAT_IDLE ? GDD_ERR_ILLREQ : h->err;
}
