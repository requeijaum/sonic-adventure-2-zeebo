/* The file service the Zeebo's gdFs stands on (ports/zeebo/src/gdfs_zeebo.c). The applet's platform layer implements it
 * over BREW's IFileMgr; the host test over stdio. A path is the disc's, without a leading slash and without a ";1"
 * version suffix ("SONIC2/STG01.PRS"); the backend finds the file whatever its case. */
#ifndef ZEEBO_FILE_H
#define ZEEBO_FILE_H

/* open the file, store its size in bytes in *size, and return a handle; null where there is no such file */
void *zeebo_file_open(const char *path, int *size);
/* read up to bytes at offset into buf; returns how many it read, 0 at the end, below 0 on an error */
int zeebo_file_read(void *file, int offset, void *buf, int bytes);
void zeebo_file_close(void *file);

#endif
