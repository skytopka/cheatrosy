#include "driver_query_region.h"
#include "comm-init/comm_init.h"
#include "drv-wait/drv_wait.h"
#include "drv-wait-idle/drv_wait_idle.h"
#include <cstring>

/* Must match egor's readd: address, size, output. The driver treats op 12 as
   "query the region containing address and write RR_REGION to output". */
struct DrvQueryReq {
    unsigned long long address;
    unsigned long long size;
    unsigned long long output;
};

static constexpr std::size_t k_region_bytes = 32;

bool driver_query_region(std::uint64_t addr, void* out)
{
    if (!out)
        return false;
    drv_lock();
    if (!g_drv_up || !drv_wait_idle(1000)) {
        drv_unlock();
        return false;
    }
    void* bounce = drv_bounce_acquire(k_region_bytes);
    auto* req = bounce ? static_cast<DrvQueryReq*>(drv_slot_acquire()) : nullptr;
    if (!bounce || !req) {
        if (bounce)
            drv_bounce_release(bounce, k_region_bytes, true);
        if (req)
            drv_slot_release(req, true);
        drv_unlock();
        return false;
    }
    req->address = addr;
    req->size = 0;
    req->output = reinterpret_cast<unsigned long long>(bounce);
    g_drv_slot = reinterpret_cast<unsigned long long>(req);
    g_comm.slot_ptr = g_drv_slot;
    g_drv_status = 12;
    bool ok = drv_wait(5000);
    if (ok)
        std::memcpy(out, bounce, k_region_bytes);
    drv_slot_release(req, ok);
    drv_bounce_release(bounce, k_region_bytes, ok);
    drv_slot_clear();
    drv_unlock();
    return ok;
}
