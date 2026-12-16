/* sng: C bridge so rr_mem.c (C) can call verg's C++ driver_* modules.
   One-way thin wrappers, no logic. */

#include "comm-init/comm_init.h"
#include "driver-read/driver_read.h"
#include "driver-write/driver_write.h"
#include "driver-connect/driver_connect.h"
#include "driver-disconnect/driver_disconnect.h"
#include "driver-set-target/driver_set_target.h"
#include "driver-get-base/driver_get_base.h"
#include "driver-get-peb/driver_get_peb.h"
#include "driver-hide/driver_hide.h"
#include "driver-query-region/driver_query_region.h"
#include "driver-alloc/driver_alloc.h"
#include "driver-read-scatter/driver_read_scatter.h"

#include <cstdint>
#include <cstddef>

extern "C" {

void     sng_comm_init(void)                { comm_init(); }

/* sng diag: expose the DrvComm fields so rr_mem.c can log them for bind debug. */
unsigned long       sng_comm_client_pid(void) { return g_comm.client_pid; }
unsigned long long  sng_comm_status_ptr(void) { return (unsigned long long)g_comm.status_ptr; }
unsigned long long  sng_comm_bulk_ptr(void)   { return (unsigned long long)g_comm.bulk_ptr; }
unsigned long       sng_comm_bulk_size(void)  { return g_comm.bulk_size; }
int                 sng_comm_status(void)     { return g_drv_status; }
unsigned long long  sng_comm_addr(void)       { return (unsigned long long)(void*)&g_comm; }
int      sng_drv_connect(unsigned ms)       { return driver_connect(ms) ? 1 : 0; }
void     sng_drv_disconnect(void)           { driver_disconnect(); }
int      sng_drv_set_target(unsigned long pid) { return driver_set_target(pid) ? 1 : 0; }
unsigned long long sng_drv_get_base(void)   { return (unsigned long long)driver_get_base(); }
unsigned long long sng_drv_get_peb(void)    { return (unsigned long long)driver_get_peb(); }
int      sng_drv_hide_self(int hide)        { return driver_hide_self(hide) ? 1 : 0; }
int      sng_drv_query_region(unsigned long long addr, void* out)
{
    return driver_query_region((std::uint64_t)addr, out) ? 1 : 0;
}

int sng_drv_read(unsigned long long addr, void* dst, unsigned long long n)
{
    return driver_read((std::uintptr_t)addr, dst, (std::size_t)n) ? 1 : 0;
}

int sng_drv_write(unsigned long long addr, const void* src, unsigned long long n)
{
    return driver_write((std::uintptr_t)addr, src, (std::size_t)n) ? 1 : 0;
}

int sng_drv_alloc(unsigned long long* out, unsigned long long n)
{
    std::uintptr_t r = 0;
    bool ok = driver_alloc(r, (std::size_t)n);
    if (out) *out = (unsigned long long)r;
    return ok ? 1 : 0;
}

/* sng: scatter-read bridge. Collapses N reads into one driver round-trip via
   egor's MDL-pinned 1MB bulk buffer. rr_mem.c::rr_read_batch calls this. */
struct sng_span { unsigned long long address; unsigned size; unsigned offset; };

int sng_drv_read_scatter(const struct sng_span* sp, unsigned long n,
                         void* out, unsigned long out_size)
{
    if (!sp || !out || !n) return 0;
    /* drv_span layout matches sng_span (ULL addr + u32 size + u32 offset). */
    return driver_read_scatter(reinterpret_cast<const drv_span*>(sp),
                               (std::size_t)n, out, (std::size_t)out_size, false) ? 1 : 0;
}

/* Up/live flags — accessed via comm_init.h globals. */
int sng_drv_up(void) { return g_drv_up ? 1 : 0; }
int sng_drv_stuck(void) { return g_drv_stuck.load() ? 1 : 0; }

} /* extern "C" */
