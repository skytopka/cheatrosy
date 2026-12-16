#include "driver_write.h"
#include "comm-init/comm_init.h"
#include "drv-wait/drv_wait.h"
#include "drv-wait-idle/drv_wait_idle.h"
#include <Windows.h>
#include <cstring>

struct DrvWrite {
    unsigned long long address;
    unsigned long long size;
    unsigned long long input;
};

bool driver_write(std::uintptr_t addr, const void* src, std::size_t n)
{
    drv_lock(true);
    if (!g_drv_up || !src || !n || !drv_wait_idle(1000)) {
        drv_unlock();
        return false;
    }
    /* Copy the payload to a stable off-stack buffer so a late driver read
       never picks up recycled caller stack bytes. */
    void* in = drv_bounce_acquire(n);
    auto* req = in ? static_cast<DrvWrite*>(drv_slot_acquire()) : nullptr;
    if (!in || !req) {
        if (in)
            drv_bounce_release(in, n, true);
        if (req)
            drv_slot_release(req, true);
        drv_unlock();
        return false;
    }
    std::memcpy(in, src, n);
    req->address = addr;
    req->size = n;
    req->input = reinterpret_cast<unsigned long long>(in);
    g_drv_slot = reinterpret_cast<unsigned long long>(req);
    g_comm.slot_ptr = g_drv_slot;
    g_drv_status = 7;
    bool ok = drv_wait(1000);
    drv_slot_release(req, ok);
    drv_bounce_release(in, n, ok);
    drv_slot_clear();
    drv_unlock();
    return ok;
}
