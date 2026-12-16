#include "comm_init.h"
#include "shared/drv_channel_section.h"
#include <Windows.h>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <mutex>

static_assert(offsetof(DrvComm, bulk_ptr) == 24, "bulk");
static_assert(offsetof(DrvComm, bulk_ok) == 36, "ok");
static_assert(offsetof(bulk_buf, span) == 32, "span");
static_assert(offsetof(bulk_buf, out) == 32 + 1024 * 16, "out");

volatile int g_drv_status = 3;
volatile std::uintptr_t g_drv_slot = 0;
void* g_drv_done_event = nullptr;
bool g_drv_up = false;
std::atomic<int> g_drv_wait_us{0};

std::atomic<bool> g_drv_stuck{ false };

static std::timed_mutex mu;
static std::atomic<int> s_hi{0};

/* ---- Off-stack driver request slots ---- */
static constexpr int k_slot_n = 32;
static constexpr std::size_t k_slot_size = 64;
alignas(64) static unsigned char s_slots[k_slot_n][k_slot_size];
static bool s_slot_used[k_slot_n];
static int s_slot_next = 0;
static SRWLOCK s_slot_lock = SRWLOCK_INIT;

void* drv_slot_acquire()
{
    AcquireSRWLockExclusive(&s_slot_lock);
    void* r = nullptr;
    for (int i = 0; i < k_slot_n; i++) {
        int idx = (s_slot_next + i) % k_slot_n;
        if (!s_slot_used[idx]) {
            s_slot_used[idx] = true;
            r = s_slots[idx];
            s_slot_next = (idx + 1) % k_slot_n;
            break;
        }
    }
    ReleaseSRWLockExclusive(&s_slot_lock);
    if (r)
        std::memset(r, 0, k_slot_size);
    return r;
}

void drv_slot_release(void* p, bool ok)
{
    if (!p)
        return;
    /* Leave the slot quarantined if the driver may still be working on it;
       drv_wait_idle() refuses new ops while g_drv_stuck and the status is
       pending, so this only accumulates across timeouts. */
    int st = g_drv_status;
    bool pending = st >= 4 && st <= 12;
    if (!ok && pending)
        return;
    AcquireSRWLockExclusive(&s_slot_lock);
    for (int i = 0; i < k_slot_n; i++) {
        if (p == s_slots[i]) {
            s_slot_used[i] = false;
            break;
        }
    }
    ReleaseSRWLockExclusive(&s_slot_lock);
}

void drv_slot_clear()
{
    g_drv_slot = 0;
    g_comm.slot_ptr = 0;
}

/* ---- Off-stack output bounce buffers ---- */
struct bounce_entry {
    void* p;
    std::size_t sz;
};
static constexpr int k_bounce_cache_n = 16;
static bounce_entry s_bounce_cache[k_bounce_cache_n];
static int s_bounce_cache_n_used = 0;
static SRWLOCK s_bounce_lock = SRWLOCK_INIT;

static std::size_t bounce_round(std::size_t n)
{
    if (!n)
        n = 1;
    const std::size_t page = 0x1000;
    if (n > static_cast<std::size_t>(-1) - (page - 1))
        return 0;
    return (n + (page - 1)) & ~(page - 1);
}

void* drv_bounce_acquire(std::size_t n)
{
    std::size_t need = bounce_round(n);
    if (!need)
        return nullptr;
    AcquireSRWLockExclusive(&s_bounce_lock);
    int best = -1;
    for (int i = 0; i < s_bounce_cache_n_used; i++) {
        if (s_bounce_cache[i].sz >= need &&
            (best < 0 || s_bounce_cache[i].sz < s_bounce_cache[best].sz))
            best = i;
    }
    if (best >= 0) {
        void* p = s_bounce_cache[best].p;
        s_bounce_cache[best] = s_bounce_cache[--s_bounce_cache_n_used];
        ReleaseSRWLockExclusive(&s_bounce_lock);
        return p;
    }
    ReleaseSRWLockExclusive(&s_bounce_lock);
    return VirtualAlloc(nullptr, need, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
}

void drv_bounce_release(void* p, std::size_t n, bool ok)
{
    if (!p)
        return;
    if (!ok) {
        /* Abandoned: a late write from a timed-out op may still land here.
           Intentionally leaked (rare, bounded by driver stalls). */
        return;
    }
    std::size_t sz = bounce_round(n);
    if (!sz) {
        VirtualFree(p, 0, MEM_RELEASE);
        return;
    }
    AcquireSRWLockExclusive(&s_bounce_lock);
    if (s_bounce_cache_n_used < k_bounce_cache_n) {
        s_bounce_cache[s_bounce_cache_n_used].p = p;
        s_bounce_cache[s_bounce_cache_n_used].sz = sz;
        s_bounce_cache_n_used++;
        ReleaseSRWLockExclusive(&s_bounce_lock);
        return;
    }
    ReleaseSRWLockExclusive(&s_bounce_lock);
    VirtualFree(p, 0, MEM_RELEASE);
}

#pragma section(DRV_CHANNEL_SECTION_NAME, read, write)
#pragma comment(linker, "/SECTION:" DRV_CHANNEL_SECTION_NAME ",RW")
__declspec(allocate(DRV_CHANNEL_SECTION_NAME)) DrvComm g_comm{};

void comm_init()
{
    if (g_drv_done_event) {
        CloseHandle(static_cast<HANDLE>(g_drv_done_event));
        g_drv_done_event = nullptr;
    }
    static bulk_buf* bulk = nullptr;
    if (!bulk) {
        bulk = static_cast<bulk_buf*>(VirtualAlloc(nullptr, sizeof(bulk_buf), MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
        if (bulk) {
            std::memset(bulk, 0, sizeof(bulk_buf));
            VirtualLock(bulk, sizeof(bulk_buf));
        }
    }
    g_drv_slot = 0;
    g_drv_up = false;
    g_drv_stuck.store(false);
    {
        /* New session: recycle every request slot. Stale writes from a
           previous session are contained inside these aligned buffers. */
        AcquireSRWLockExclusive(&s_slot_lock);
        for (int i = 0; i < k_slot_n; i++)
            s_slot_used[i] = false;
        ReleaseSRWLockExclusive(&s_slot_lock);
    }
    g_comm.status_ptr = reinterpret_cast<std::uintptr_t>(&g_drv_status);
    g_comm.slot_ptr = 0;
    g_comm.client_pid = GetCurrentProcessId();
    g_comm.bulk_ptr = reinterpret_cast<std::uintptr_t>(bulk);
    g_comm.bulk_size = bulk ? (unsigned long)sizeof(bulk_buf) : 0;
    g_comm.bulk_ok = 0;
    g_drv_status = 3;
    /* sng: removed `Global\egor_drv_<pid>` named event — driver no longer pulses.
       drv_wait falls back to YieldProcessor/SwitchToThread spin path. */
    g_drv_done_event = nullptr;
}

void drv_lock(bool hi)
{
    if (hi) {
        s_hi.fetch_add(1, std::memory_order_acq_rel);
        mu.lock();
        s_hi.fetch_sub(1, std::memory_order_acq_rel);
        return;
    }
    while (s_hi.load(std::memory_order_acquire))
        SwitchToThread();
    mu.lock();
}

void drv_unlock()
{
    mu.unlock();
}

bool drv_try_lock_ms(unsigned ms)
{
    s_hi.fetch_add(1, std::memory_order_acq_rel);
    bool ok = mu.try_lock_for(std::chrono::milliseconds(ms));
    s_hi.fetch_sub(1, std::memory_order_acq_rel);
    return ok;
}
