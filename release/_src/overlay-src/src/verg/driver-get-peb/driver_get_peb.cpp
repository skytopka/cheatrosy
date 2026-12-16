#include "driver_get_peb.h"
#include "comm-init/comm_init.h"
#include "drv-wait/drv_wait.h"
#include "drv-wait-idle/drv_wait_idle.h"

/* Phase 2 op 11: returns the target process PEB from PsGetProcessPeb().
   rr_mem.c walks PEB->Ldr for UnityPlayer.dll and other modules. */
std::uintptr_t driver_get_peb()
{
    drv_lock();
    if (!g_drv_up || !drv_wait_idle(1000)) {
        drv_unlock();
        return 0;
    }
    auto* slot = static_cast<unsigned long long*>(drv_slot_acquire());
    if (!slot) {
        drv_unlock();
        return 0;
    }
    *slot = 0;
    g_drv_slot = reinterpret_cast<unsigned long long>(slot);
    g_comm.slot_ptr = g_drv_slot;
    g_drv_status = 11;
    bool ok = drv_wait(5000);
    unsigned long long peb = ok ? *slot : 0;
    drv_slot_release(slot, ok);
    drv_slot_clear();
    drv_unlock();
    return static_cast<std::uintptr_t>(peb);
}
