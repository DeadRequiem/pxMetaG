// CD reading: task 10 seeks and reads sectors into a buffer, checks each one's place, and starts again on errors.
// Times are in vertical blanks (mts_get_vbl_count).
#include "sdk.h"
#include "fs.h"
#include "mts_new.h"

// Binary-coded decimal, as the CD gives places.
#define itob(i) (((i) / 10 << 4) + (i) % 10)
#define btoi(b) (((b) >> 4) * 10 + ((b) & 15))

int cdbios_request = -1;                // the state the task takes next, or -1
int cdbios_start = 0;
int cdbios_stop_flag = 0;

cdbios_state cdbios;
char cdbios_stack[1024];

int CDBIOS_Reset(void)
{
    unsigned char mode;
    int i;

    CDBIOS_TaskStart();
    i = 4;
    while (!CdInit()) {
        if (--i < 0) {
            return 0;
        }
    }
    mode = 0xA0;                        // double speed, whole sectors
    while (!CdControl(14, &mode, 0)) {
    }
    mts_wait_vbl(3);
    return 1;
}

void cdbios_stop(void)
{
    CdReadyCallback(0);
    CdSyncCallback(0);
    CdFlush();
    CdControl(9, 0, 0);
    cdbios_request = 0;
}

void cdbios_error(void)
{
    cdbios_state *cd;

    cd = &cdbios;
    if (!cd->error_time) {
        cd->error_time = mts_get_vbl_count();
    }
    cdbios_request = 3;
    CdReadyCallback(0);
    CdSyncCallback(0);
    CdFlush();
}

void cdbios_sync(unsigned char intr, unsigned char *result)
{
}

void cdbios_ready(unsigned char intr, unsigned char *result)
{
    unsigned char head[12];
    cdbios_state *cd;
    int sector, n, ret;

    if (cdbios_stop_flag) {
        goto stop;
    }
    if (intr != 1) {
        goto error;
    }
    CdGetSector(head, 3);
    cd = &cdbios;
    sector = btoi(head[0]) * 4500 + btoi(head[1]) * 75 + btoi(head[2]); // minute, second, sector
    if (sector < cd->sector) {
        return;
    }
    if (sector > cd->sector) {
        printf("CDFS: skip error %d %d %d\n", cd->error_time, sector, cd->sector);
        goto error;
    }
    n = 512;                            // words: a sector's data
    if ((unsigned int)cd->remaining < 513) {
        n = cd->remaining;
    }
    if (cd->buffer) {
        CdGetSector(cd->buffer, n);
    }
    cd->got = n;
    cd->remaining -= n;
    if (cd->callback) {
        ret = cd->callback(cd);
        if (ret == 0) {
            cdbios_stop();
        } else if (ret == 2) {
            n = 0;
        }
    }
    if (cd->buffer) {
        cd->buffer += n;
    }
    cd->sector++;
    cd->sectors++;
    cd->error_time = 0;
    if (cd->remaining > 0) {
        return;
    }
stop:
    cdbios_stop();
    return;
error:
    cdbios_error();
}

static __inline__ void int_to_pos(int i, unsigned char *p)
{
    int t;

    t = i / 75;
    p[2] = itob(i % 75);
    p[0] = itob(t / 60);
    p[1] = itob(t % 60);
}

// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
void cdbios_task(void)
{
    unsigned char pos[8];
    unsigned char result[8];
    unsigned char mode[8];
    cdbios_state *cd;
    int now, last_time, last_sector, tries, sector;

    mts_vbl_open();
    cd = &cdbios;
    last_time = 0;
    last_sector = 0;
    tries = 0;
    for (;;) {
        now = mts_get_vbl_count();
        if (cdbios_stop_flag) {
            cdbios_stop_flag = 0;
            cdbios_stop();
        }
        if (cdbios_request >= 0) {
            cd->state = cdbios_request;
            cdbios_request = -1;
        }
        if (cdbios_start) {
            cd->state = 1;
            cdbios_start = 0;
            cdbios_stop_flag = 0;
            cdbios_request = -1;
        }
        switch (cd->state) {
        case 0:
            break;
        case 1:
            last_sector = cd->sector;
            tries = 0;
            int_to_pos(last_sector, pos);
            CdFlush();
            CdSyncCallback(cdbios_sync);
            CdReadyCallback(cdbios_ready);
            cd->error_time = 0;
            cd->state = 2;
            if (!CdControl(6, pos, result)) {
                last_time = now;
                cdbios_error();
            } else {
                last_time = now;
            }
            break;
        case 2:
            if (last_sector != cd->sector) {
                last_time = now;
                last_sector = cd->sector;
            } else if (now - last_time > 500) {
                cdbios_error();
                printf("[T]");
            }
            break;
        case 3:
            printf(".");
            CdFlush();
            CdReadyCallback(0);
            CdSyncCallback(0);
            if (now - cd->error_time > 800) {
                if (!CdReset(0)) {
                    break;
                }
                mode[0] = 0xA0;
                if (!CdControl(14, mode, 0)) {
                    break;
                }
                mts_wait_vbl(1);
                mts_wait_vbl(3);
                cd->error_time = mts_get_vbl_count();
            }
            CdFlush();
            if (tries % 4 < 3) {
                sector = cd->sector;
            } else {
                sector = cd->sector - 4;
            }
            int_to_pos(sector, pos);
            CdFlush();
            CdSyncCallback(cdbios_sync);
            CdReadyCallback(cdbios_ready);
            if (cdbios_stop_flag) {
                break;
            }
            cd->state = 2;
            if (!CdControl(6, pos, 0)) {
                tries++;
                cd->state = 3;
            } else {
                last_sector = cd->sector;
                last_time = mts_get_vbl_count();
            }
            break;
        default:
            printf("[%d]", cd->state);
            break;
        }
        mts_wait_vbl(1);
    }
}

void CDBIOS_TaskStart(void)
{
    cdbios.state = 0;
    cdbios_request = -1;
    cdbios_stop_flag = 0;
    mts_set_stack(10, cdbios_stack + sizeof(cdbios_stack), sizeof(cdbios_stack));
    mts_sta_tsk(10, cdbios_task, cdbios_stack + sizeof(cdbios_stack));
}

void CDBIOS_ReadRequest(void *buf, int sector, unsigned int size, void *callback)
{
    cdbios.buffer = buf;
    if (!size) {
        size = 0x7FFF0000;              // no limit: the callback or a stop ends the read
    }
    cdbios.total = cdbios.remaining = (size + 3) / 4;
    cdbios.sector = sector;
    cdbios.callback = callback;
    cdbios.sectors = 0;
    cdbios_stop_flag = 0;
    cdbios_start = 1;
}

int CDBIOS_ReadSync(void)
{
    return cdbios.remaining * 4;
}

void CDBIOS_ForceStop(void)
{
    if (cdbios.state) {
        cdbios_stop_flag = 1;
    }
}

int CDBIOS_TaskState(void)
{
    return cdbios.state;
}
