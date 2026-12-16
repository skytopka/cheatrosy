#include "driver_disconnect.h"
#include "comm-init/comm_init.h"
#include <Windows.h>

void driver_disconnect()
{
    if (!g_drv_up)
        return;
    g_drv_status = 3;
    Sleep(300);
    g_drv_up = false;
}
