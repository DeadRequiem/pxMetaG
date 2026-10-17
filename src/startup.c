// Boot: main() starts the scheduler with the start-up task, which inits each subsystem once and then runs the actor loop.
// The init itself lives in each subsystem: card_start, gv_start, dgd_init, GCL_StartDaemon, HZD_StartDaemon, gamed_start.
#include "sdk.h"
#include "gmchara.h"
#include "actor.h"
#include "gvd.h"
#include "startup.h"
#include "dgd.h"
#include "gcl.h"
#include "card.h"
#include "hzd.h"
#include "gamed.h"
#include "fs.h"
#include "mts_new.h"
#include "item.h"

void func_8008EB2C(void);
void SdMain(void);
int sd_task_active(void);
void func_8008F044(void);
void *func_8005D628(int name, int maps, unsigned char *args, int x);
void *func_800721F8(int name, int maps, unsigned char *args, int x);

char main_task_stack[2048];
char sd_task_stack[2048];
extern char *D_800ADA7C;

chara_entry chara_table[] = {
    {0x21CA, func_8005D628},
    {0x8767, item_new},
    {0xB997, func_800721F8},
    {0, 0},
};

char *disc_exe_names[] = {"SLUS_005.94", "SLUS_007.76", 0};

char *card_file_prefix = "BASLUS-00594";

void init_fs(void);

void main_task(void)
{
    RECT rect;

    ResetGraph(0);
    SetGraphDebug(0);
    CdInit();
    SetDispMask(0);
    rect.x = 0;
    rect.y = 0;
    rect.w = 1024;
    rect.h = 511;
    ClearImage(&rect, 0, 0, 0);
    DrawSync(0);
    SetDispMask(1);
    InitGeom();
    func_8008C040();
    func_8008BD4C();
    printf("mem:");
    card_start();
    printf("pad:");
    func_8008EB2C();
    printf("gv:");
    gv_start();
    printf("fs:");
    init_fs();
    printf("dg:");
    dgd_init();
    printf("gcl:");
    GCL_StartDaemon();
    printf("hzd:");
    HZD_StartDaemon();
    printf("sound:");
    func_8008E0DC(5, sd_task_stack + sizeof(sd_task_stack), sizeof(sd_task_stack));
    mts_sta_tsk(5, SdMain, sd_task_stack + sizeof(sd_task_stack));
    while (!sd_task_active()) {
        func_8008C088(1);
    }
    printf("gm:");
    gamed_start();
    printf("start\n");
    for (;;) {
        actor_run_levels();
    }
}

int main(void)
{
    func_8008D558(3, main_task, main_task_stack + sizeof(main_task_stack), sizeof(main_task_stack));
}

void init_fs(void)
{
    SetMem(2);
    FS_CDInit();
    func_8008F044();
}

void on_stage_loaded(void)
{
}

int startup_unused_zero(void)
{
    return 0;
}

void startup_unused(void)
{
}

void DsReadyCallback(int status)
{
    printf("DsReadyCallback %x\n", status);
}

void DsDataCallback(int status)
{
    printf("DsDataCallback %x\n", status);
}

int PCinit(void)
{
    return -1;
}

int PCopen(char *name, int flags, int perms)
{
    return 0;
}

int PCread(int fd, char *buf, int len)
{
    return 0;
}

int PCclose(int fd)
{
    return 0;
}

void hangup_report(void)
{
    printf("HANGUP: %s\n", D_800ADA7C);
}
