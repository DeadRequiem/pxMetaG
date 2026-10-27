// Files read straight from the disc, the CD read task, stage loading, the movie table and streaming
// (fs.c, cdbios.c, position.c, cdstage.c, movietbl.c, stream.c). A sector is a CD address: an ISO 9660 sector + 150.
#ifndef FS_H
#define FS_H

typedef struct {
    char *name;
    int sector;                         // set by position.c
} fs_file;

typedef struct {
    int state;                          // 0 idle, 1 to seek and read, 2 reading, 3 after an error
    int sector;                         // the one expected next
    unsigned long *buffer;              // where the words go, or 0
    int got;                            // words taken from the last sector
    int error_time;                     // vertical blank of the first error since the last good sector, or 0
    int sectors;                        // sectors read
    int total;                          // words asked for
    int remaining;                      // words still to read
    int (*callback)(void *state);       // after each sector: 0 stops, 2 keeps the buffer where it is
} cdbios_state;

// fs.c
extern fs_file fs_files[8];
extern int fs_disc;                     // 0 or 1, the disc in the drive; negative for one not known
int FS_ResetCdFilePosition(void *buf);
void FS_CDInit(void);
void FS_LoadFileRequest(int file, int offset, int size, void *buf);
int FS_LoadFileSync(void);
void MakeFullPath(char *name, char *path);

// cdbios.c
int CDBIOS_Reset(void);
void cdbios_stop(void);
void cdbios_error(void);
void cdbios_sync(unsigned char intr, unsigned char *result);
void cdbios_ready(unsigned char intr, unsigned char *result);
void cdbios_task(void);
void CDBIOS_TaskStart(void);
void CDBIOS_ReadRequest(void *buf, int sector, unsigned int size, void *callback);
int CDBIOS_ReadSync(void);
void CDBIOS_ForceStop(void);
int CDBIOS_TaskState(void);

// position.c
void position_copy_name(unsigned char *dst, unsigned char *src, int n);
int position_read(void *buf, int sector, int size);
fs_file *position_find(char *name, fs_file *files);
int position_scan_dir(unsigned char *p, fs_file *files);
int FS_CdMakePositionTable(unsigned char *p, fs_file *files);

// cdstage.c
typedef struct cdstage_load cdstage_load;
int cdstage_dir_read(cdbios_state *cd);
void FS_CdStageFileInit(void *buf, int sector);
int FS_CdGetStageFileTop(char *name);
int cdstage_read(cdbios_state *cd);
int cdstage_read_head(cdbios_state *cd);
int cdstage_enter_block(cdstage_load *ld);
int cdstage_enter_files(cdstage_load *ld);
int cdstage_hand_on(cdstage_load *ld);
cdstage_load *FS_LoadStageRequest(char *name);
int FS_LoadStageSync(cdstage_load *ld);
void FS_LoadStageComplete(cdstage_load *ld);

// movietbl.c
typedef struct {
    unsigned short id;
    unsigned short frame;               // frames
    int pos;                            // sectors into the file, then made a disc sector
} fs_movie;

typedef struct {
    int n;
    fs_movie movies[8];                 // room for 8; n is not checked
} fs_movie_table;

extern fs_movie_table *fs_movies;
void FS_MovieFileInit(void *buf, int sector);
fs_movie *FS_GetMovieInfo(int id);

// stream.c
extern unsigned long *now_data_top;
extern unsigned long *loaded_header;
int stream_read(cdbios_state *cd);
void stream_request(void);
void FS_StreamTaskStart(int sector);
int FS_StreamTaskState(void);
void FS_StreamTaskInit(void);
int FS_StreamSync(void);
void FS_StreamCD(void);
int FS_StreamGetTop(int which);
int FS_StreamInit(void *buf, int size);
void FS_StreamStop(void);
void FS_StreamOpen(void);
void FS_StreamClose(void);
int FS_StreamIsEnd(void);
unsigned long *FS_StreamGetData(int type);
int stream_data_size(unsigned long *data);
void stream_data_untake(unsigned long *data);
void stream_data_free(unsigned long *data);
void stream_clear_type(unsigned long *data, int type);
void stream_dump(void);
int stream_is_ended(void);
int stream_is_stopped(void);
void stream_clock_start(void);
void stream_clock_follow(void);
int stream_time(void);

#endif
