// The files read straight from the disc: found at start-up, then read by file and offset.
#include "sdk.h"
#include "fs.h"
#include "mts_new.h"

fs_file fs_files[8] = {
    { "STAGE.DIR", 0 },
    { "RADIO.DAT", 0 },
    { "FACE.DAT", 0 },
    { "ZMOVIE.STR", 0 },
    { "VOX.DAT", 0 },
    { "DEMO.DAT", 0 },
    { "BRF.DAT", 0 },
    { 0, 0 },
};

int FS_ResetCdFilePosition(void *buf)
{
    int disk;

    disk = FS_CdMakePositionTable(buf, fs_files);
    printf("Position end\n");
    if (disk >= 0) {
        printf("DISK %d\n", disk);
        FS_CdStageFileInit(buf, fs_files[0].sector);
        FS_MovieFileInit(buf, fs_files[3].sector);
    } else {
        printf("illegal DISK\n");
    }
    return disk;
}

void FS_CDInit(void)
{
    CDBIOS_Reset();
    fs_disc = FS_ResetCdFilePosition((void *)0x80117000); // the general heap's memory, nothing allocated in it yet
    FS_StreamCD();
    FS_StreamTaskInit();
    mts_wait_vbl(2);
}

void FS_LoadFileRequest(int file, int offset, int size, void *buf)
{
    CDBIOS_ReadRequest(buf, fs_files[file].sector + offset, size, 0);
}

int FS_LoadFileSync(void)
{
    return CDBIOS_ReadSync();
}

// Empty in this build; demothrd.c calls it with a demo file's name and a buffer for its path.
void MakeFullPath(char *name, char *path)
{
}
