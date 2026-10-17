// Finds fs_files' sectors: the ISO 9660 volume descriptor, the path table, then the MGS directory,
// where the disc's own executable tells which disc it is.
#include "sdk.h"
#include "fs.h"
#include "mts_new.h"

extern char *disc_exe_names[];

#define LE32(p) ((p)[0] | (p)[1] << 8 | (p)[2] << 16 | (p)[3] << 24)

void position_copy_name(unsigned char *dst, unsigned char *src, int n)
{
    for (; n > 0; n--) {
        *dst++ = *src++;
        if (*src == 0 || *src == ';') {
            break;
        }
    }
    *dst = 0;
}

int position_read(void *buf, int sector, int size)
{
    CDBIOS_ReadRequest(buf, sector + 150, size, 0); // ISO sector to CD address
    while (CDBIOS_ReadSync() > 0) {
        func_8008C088(1);
    }
    return 1;
}

fs_file *position_find(char *name, fs_file *files)
{
    for (; files->name; files++) {
        if (!strcmp(name, files->name)) {
            return files;
        }
    }
    return 0;
}

int position_scan_dir(unsigned char *dir, fs_file *files)
{
    unsigned char name[32];
    unsigned char *p, *xa;
    fs_file *f;
    char **names;
    int disk, len, i;

    disk = -1;
    for (p = dir; p[0]; p += p[0]) {
        len = p[32];
        if (len == 1) {                 // the . and .. records
            continue;
        }
        position_copy_name(name, p + 33, len);
        if (p[25] & 2) {                // a directory
            continue;
        }
        f = position_find((char *)name, files);

        // A ZMOVIE.STR stored as a plain Form 1 file (XA attributes' high byte 0x0D, as every other file has) gets 0;
        // the real one is Form 2, interleaved (0x25).
        if (f) {
            if (name[0] == 'Z' && (xa = (unsigned char *)(len + (int)p) + 35, xa -= len & 1, xa[3] == 13)) {
                f->sector = 0;
            } else {
                f->sector = LE32(p + 2) + 150;
            }
        } else {
            names = disc_exe_names;
            for (i = 0; *names; i++, names++) {
                if (!strcmp((char *)name, *names)) {
                    disk = i;
                }
            }
        }

        // f is 0 for files not in the table: f->sector reads address 4 (docs/open-items.md).
        printf("FILE %s : top %d size %d set %d\n", name, LE32(p + 2), LE32(p + 10), f->sector);
    }
    return disk;
}

// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
int FS_CdMakePositionTable(unsigned char *p, fs_file *files)
{
    unsigned char name[16];
    unsigned char *dir;
    int size, len, step, sector, disk;

    position_read(p, 16, 2048);
    if (strncmp((char *)p + 8, "PLAYSTATION", 11)) {
        return -1;
    }
    disk = -1;
    size = *(int *)(p + 132);           // the path table's size
    position_read(p, *(int *)(p + 140), size); // the path table (little-endian)
    dir = p + (size + 3) / sizeof(int) * sizeof(int);
    for (; size > 0; size -= step, p += step) {
        len = p[0];
        step = len + 8;
        position_copy_name(name, p + 8, len);
        sector = LE32(p + 2);
        if (!strcmp((char *)name, "MGS")) {
            printf("MGS read_sector %d\n", sector);
            position_read(dir, sector, 2048); // only the directory's first sector
            disk = position_scan_dir(dir, files);
        }
        if (step & 1) {
            step = len + 9;
        }
    }
    return disk;
}
