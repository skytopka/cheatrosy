#include "driver_connect.h"
#include "comm-init/comm_init.h"
#include <Windows.h>

bool driver_connect(unsigned ms)
{
    if (g_drv_up)
        return true;
    ULONGLONG t0 = GetTickCount64();
    while (GetTickCount64() - t0 < ms) {
        if (g_drv_status == 0) {
            g_drv_up = true;
            return true;
        }
        if (g_drv_done_event)
            WaitForSingleObject(static_cast<HANDLE>(g_drv_done_event), 10);
        else
            Sleep(10);
    }
    return false;
}
