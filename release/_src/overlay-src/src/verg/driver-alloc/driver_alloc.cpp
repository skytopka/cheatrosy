#include "driver_alloc.h"
#include "comm-init/comm_init.h"
#include "drv-wait/drv_wait.h"
#include "drv-wait-idle/drv_wait_idle.h"

struct DrvAlloc {
    unsigned long long address;
    unsigned long long size;
    unsigned long long input;
};

bool driver_alloc(std::uintptr_t& out, std::size_t n)
{
    drv_lock(true);
    if (!g_drv_up || !n || !drv_wait_idle(1000)) {
        drv_unlock();
        return false;
    }
    /* Op 9 writes the 24-byte result back into the request slot, so the slot
       must be off-stack and quarantined on failure. */
    auto* req = static_cast<DrvAlloc*>(drv_slot_acquire());
    if (!req) {
        drv_unlock();
        return false;
    }
    req->size = n;
    g_drv_slot = reinterpret_cast<unsigned long long>(req);
    g_comm.slot_ptr = g_drv_slot;
    g_drv_status = 9;
    bool ok = drv_wait(1000);
    unsigned long long addr = req->address;
    drv_slot_release(req, ok);
    drv_slot_clear();
    drv_unlock();
    if (!ok || !addr)
        return false;
    out = static_cast<std::uintptr_t>(addr);
    return true;
}
