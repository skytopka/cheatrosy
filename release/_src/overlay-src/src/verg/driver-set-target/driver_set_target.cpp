#include "driver_set_target.h"
#include "comm-init/comm_init.h"
#include "drv-wait/drv_wait.h"
#include "drv-wait-idle/drv_wait_idle.h"

bool driver_set_target(unsigned long pid)
{
    if (!pid)
        return false;
    drv_lock();
    if (!g_drv_up || !drv_wait_idle(1000)) {
        drv_unlock();
        return false;
    }
    auto* slot = static_cast<unsigned long long*>(drv_slot_acquire());
    if (!slot) {
        drv_unlock();
        return false;
    }
    *slot = pid;
    g_drv_slot = reinterpret_cast<unsigned long long>(slot);
    g_comm.slot_ptr = g_drv_slot;
    g_drv_status = 6;
    bool ok = drv_wait(5000);
    drv_slot_release(slot, ok);
    drv_slot_clear();
    drv_unlock();
    return ok;
}
