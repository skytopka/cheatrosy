#include "driver_read.h"
#include "comm-init/comm_init.h"
#include "drv-wait/drv_wait.h"
#include "drv-wait-idle/drv_wait_idle.h"
#include <Windows.h>
#include <cstring>

struct DrvRead {
    unsigned long long address;
    unsigned long long size;
    unsigned long long output;
};

/* Caller holds drv_lock() and has checked g_drv_up + drv_wait_idle().
   Requests live in a quarantined off-stack slot and the driver writes into
   a bounce buffer; caller dst is only touched after the op reports success. */
static bool read_locked(std::uintptr_t addr, void* dst, std::size_t n, unsigned wait_ms)
{
    constexpr std::size_t k_max = 0x100000;
    std::size_t bounce_sz = n < k_max ? n : k_max;
    void* bounce = drv_bounce_acquire(bounce_sz);
    if (!bounce)
        return false;
    auto* req = static_cast<DrvRead*>(drv_slot_acquire());
    if (!req) {
        drv_bounce_release(bounce, bounce_sz, true);
        return false;
    }
    auto* out = static_cast<unsigned char*>(dst);
    std::size_t off = 0;
    bool ok = true;
    while (off < n) {
        std::size_t chunk = n - off;
        if (chunk > k_max)
            chunk = k_max;
        req->address = addr + off;
        req->size = chunk;
        req->output = reinterpret_cast<unsigned long long>(bounce);
        g_drv_slot = reinterpret_cast<unsigned long long>(req);
        g_comm.slot_ptr = g_drv_slot;
        g_drv_status = 4;
        ok = drv_wait(wait_ms);
        if (!ok)
            break;
        std::memcpy(out + off, bounce, chunk);
        off += chunk;
    }
    drv_slot_release(req, ok);
    drv_bounce_release(bounce, bounce_sz, ok);
    drv_slot_clear();
    return ok;
}

bool driver_read(std::uintptr_t addr, void* dst, std::size_t n)
{
    LARGE_INTEGER t0{};
    QueryPerformanceCounter(&t0);
    auto mark = [&]() {
        LARGE_INTEGER t1{};
        LARGE_INTEGER freq{};
        QueryPerformanceCounter(&t1);
        QueryPerformanceFrequency(&freq);
        g_drv_wait_us = static_cast<int>(((t1.QuadPart - t0.QuadPart) * 1000000ll) / freq.QuadPart);
    };
    drv_lock();
    if (!g_drv_up || !dst || !n || !drv_wait_idle(1000)) {
        mark();
        drv_unlock();
        return false;
    }
    bool ok = read_locked(addr, dst, n, 5000);
    mark();
    drv_unlock();
    return ok;
}

bool driver_read_ms(std::uintptr_t addr, void* dst, std::size_t n, unsigned wait_ms)
{
    LARGE_INTEGER t0{};
    QueryPerformanceCounter(&t0);
    auto mark = [&]() {
        LARGE_INTEGER t1{};
        LARGE_INTEGER freq{};
        QueryPerformanceCounter(&t1);
        QueryPerformanceFrequency(&freq);
        g_drv_wait_us = static_cast<int>(((t1.QuadPart - t0.QuadPart) * 1000000ll) / freq.QuadPart);
    };
    if (!drv_try_lock_ms(wait_ms)) {
        mark();
        return false;
    }
    if (!g_drv_up || !dst || !n || !drv_wait_idle(1000)) {
        mark();
        drv_unlock();
        return false;
    }
    bool ok = read_locked(addr, dst, n, 1000);
    mark();
    drv_unlock();
    return ok;
}
