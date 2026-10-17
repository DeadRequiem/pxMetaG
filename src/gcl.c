// Script system start-up, and the loader of script files (g): only the current scenario's file is loaded.
#include "sdk.h"
#include "cache.h"
#include "gcl.h"

int gcl_scenario;                       // cache id of the current scenario's script file

int gcl_load_file(void *data, int id)
{
    if (id == gcl_scenario) {
        GCL_LoadScript((unsigned char *)data);
    }
    return 1;
}

void GCL_ChangeSenerioCode(int scenario)
{
    if (scenario == 1) {
        gcl_scenario = 0x6A242;         // cache_name_id("demo", 'g')
    } else {
        gcl_scenario = 0x6EA54;         // cache_name_id("scenerio", 'g')
    }
}

void GCL_StartDaemon(void)
{
    GCL_ParseInit();
    GCL_InitVar();
    GCL_InitBasicCommands();
    cache_set_loader('g', gcl_load_file);
    GCL_ChangeSenerioCode(0);
}

void GCL_ResetSystem(void)
{
}
