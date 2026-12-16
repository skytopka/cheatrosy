#include "driver_read_scatter.h"
#include "comm-init/comm_init.h"
#include "drv-wait/drv_wait.h"
#include "drv-wait-idle/drv_wait_idle.h"
#include <Windows.h>
#include <cstring>
#include <intrin.h>

struct DrvScatter {
    unsigned long long count;
    unsigned long long spans;
    unsigned long long output;
    unsigned long long out_size;
};

bool driver_read_scatter(const drv_span* sp, std::size_t n, void* out, std::size_t out_size, bool hi)
{
    if (!g_drv_up || !sp || !n || !out || !out_size)
        return false;
    if (g_comm.bulk_ok && g_comm.bulk_ptr && out_size <= bulk_out_n) {
        auto* b = reinterpret_cast<bulk_buf*>(g_comm.bulk_ptr);
        auto span_ok = [&](const drv_span& s) {
            if (!s.address || !s.size || s.offset > out_size || s.size > out_size - s.offset)
                return false;
            if (s.address > 0x7FFFFFFFFFFFULL || s.address + s.size < s.address || s.address + s.size > 0x7FFFFFFFFFFFULL)
                return false;
            return true;
        };
        auto wait_done = [&](unsigned long long want) {
            LARGE_INTEGER f, t0, t;
            QueryPerformanceFrequency(&f);
            QueryPerformanceCounter(&t0);
            long long cap = f.QuadPart;
            for (;;) {
                if (b->hdr.done == want) {
                    MemoryBarrier();
                    return b->hdr.status == 0;
                }
                QueryPerformanceCounter(&t);
                if (f.QuadPart && t.QuadPart - t0.QuadPart > cap) {
                    g_drv_stuck.store(true);
                    return false;
                }
                _mm_pause();
            }
        };
        std::size_t at = 0;
        while (at < n) {
            std::size_t chunk = n - at;
            if (chunk > 256)
                chunk = 256;
            drv_lock(hi);
            if (!g_drv_up || !g_comm.bulk_ok) {
                drv_unlock();
                return false;
            }
            if (b->hdr.done != b->hdr.req && !wait_done(b->hdr.req)) {
                drv_unlock();
                return false;
            }
            for (std::size_t i = 0; i < chunk; i++) {
                const drv_span& s = sp[at + i];
                b->span[i].address = s.address;
                b->span[i].size = s.size;
                b->span[i].offset = s.offset;
                /* The driver leaves a failed span untouched. Clear its output
                 * slice while the driver is idle so UM copies deterministic
                 * zeros instead of stale bytes from the previous batch. */
                if (s.offset <= out_size && s.size <= out_size - s.offset)
                    std::memset(b->out + s.offset, 0, s.size);
            }
            b->hdr.count = (unsigned long)chunk;
            b->hdr.out_size = (unsigned long)out_size;
            b->hdr.status = 0;
            unsigned long long want = b->hdr.req + 1;
            MemoryBarrier();
            b->hdr.req = want;
            bool ok = wait_done(want);
            if (ok) {
                auto* dst = static_cast<unsigned char*>(out);
                for (std::size_t i = 0; i < chunk; i++) {
                    const drv_span& s = sp[at + i];
                    if (!span_ok(s))
                        continue;
                    std::memcpy(dst + s.offset, b->out + s.offset, s.size);
                }
            }
            drv_unlock();
            if (!ok)
                return false;
            at += chunk;
        }
        return true;
    }
    constexpr std::size_t k_max = 256;
    /* Off-stack request slot + bounce output: never point the driver at the
       caller's stack/out buffer directly. A failed chunk abandons both. */
    void* bounce = drv_bounce_acquire(out_size);
    const std::size_t spans_bytes = k_max * sizeof(drv_span);
    void* spans_copy = bounce ? drv_bounce_acquire(spans_bytes) : nullptr;
    auto* req = (bounce && spans_copy) ? static_cast<DrvScatter*>(drv_slot_acquire()) : nullptr;
    if (!bounce || !spans_copy || !req) {
        if (bounce)
            drv_bounce_release(bounce, out_size, true);
        if (spans_copy)
            drv_bounce_release(spans_copy, spans_bytes, true);
        if (req)
            drv_slot_release(req, true);
        return false;
    }
    std::size_t at = 0;
    bool ok = true;
    while (at < n) {
        std::size_t chunk = n - at;
        if (chunk > k_max)
            chunk = k_max;
        drv_lock(hi);
        if (!g_drv_up || !drv_wait_idle(1000)) {
            drv_unlock();
            ok = false;
            break;
        }
        /* Feed the driver from stable off-stack copies so a late op never
           reads recycled stack data as spans/out. */
        std::memcpy(spans_copy, sp + at, chunk * sizeof(drv_span));
        req->count = chunk;
        req->spans = reinterpret_cast<unsigned long long>(spans_copy);
        req->output = reinterpret_cast<unsigned long long>(bounce);
        req->out_size = out_size;
        g_drv_slot = reinterpret_cast<unsigned long long>(req);
        g_comm.slot_ptr = g_drv_slot;
        g_drv_status = 8;
        ok = drv_wait(1000);
        drv_slot_clear();
        drv_unlock();
        if (!ok)
            break;
        at += chunk;
    }
    if (ok)
        std::memcpy(out, bounce, out_size);
    drv_slot_release(req, ok);
    drv_bounce_release(bounce, out_size, ok);
    drv_bounce_release(spans_copy, spans_bytes, ok);
    return ok;
}
