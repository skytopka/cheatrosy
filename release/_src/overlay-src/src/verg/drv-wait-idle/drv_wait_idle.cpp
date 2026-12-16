#include "drv_wait_idle.h"
#include "comm-init/comm_init.h"
#include "drv-wait/drv_wait.h"
#include "diag-hitch/diag_hitch.h"

bool drv_wait_idle(unsigned ms)
{
    int s = g_drv_status;
    if (s < 4 || s > 12) {
        g_drv_stuck.store(false);
        return true;
    }
    if (g_drv_stuck.load())
        return false;
    g_diag[dg_idle].fetch_add(1);
    drv_wait(ms);
    s = g_drv_status;
    return s < 4 || s > 12;
}
