#pragma once
#include <atomic>
#include <cstddef>
#include <cstdint>

struct DrvComm {
    volatile std::uintptr_t status_ptr;
    volatile std::uintptr_t slot_ptr;
    volatile unsigned long client_pid;
    unsigned long pad0;
    volatile std::uintptr_t bulk_ptr;
    unsigned long bulk_size;
    volatile long bulk_ok;
};

struct bulk_hdr {
    volatile unsigned long long req;
    volatile unsigned long long done;
    unsigned long count;
    unsigned long out_size;
    long status;
    unsigned long pad;
};

struct bulk_span {
    unsigned long long address;
    unsigned long size;
    unsigned long offset;
};

constexpr unsigned bulk_span_n = 1024;
constexpr unsigned bulk_out_n = 0x100000;

struct bulk_buf {
    bulk_hdr hdr;
    bulk_span span[bulk_span_n];
    unsigned char out[bulk_out_n];
};

extern volatile int g_drv_status;
extern volatile std::uintptr_t g_drv_slot;
extern void* g_drv_done_event;
extern bool g_drv_up;
extern DrvComm g_comm;

void comm_init();
void drv_lock(bool hi = false);
void drv_unlock();
bool drv_try_lock_ms(unsigned ms);
extern std::atomic<int> g_drv_wait_us;
extern std::atomic<bool> g_drv_stuck;

/* Off-stack request slots (64 B, 64-byte aligned, serialized by drv_lock).
   The driver reads g_comm.slot_ptr at the start of each op; a timed-out op
   may still complete later, so slots are rotated and a slot whose request
   was still pending on release stays quarantined instead of being reused. */
void* drv_slot_acquire();
void drv_slot_release(void* p, bool ok);
/* Drop the published slot pointer once an op has finished/timed out. */
void drv_slot_clear();

/* Off-stack output bounce buffer. Only copied into the caller's destination
   after the op reports success; a failed/timed-out buffer is abandoned so a
   late kernel-side write can never touch caller stack or a reused buffer. */
void* drv_bounce_acquire(std::size_t n);
void drv_bounce_release(void* p, std::size_t n, bool ok);
