#include "drv_wait.h"
#include "comm-init/comm_init.h"
#include "diag-hitch/diag_hitch.h"
#include <Windows.h>

bool drv_wait(unsigned ms)
{
    static int s_blind = 0;
    LARGE_INTEGER f, t0, t;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&t0);
    const long long spin = f.QuadPart * 2000 / 1000000; /* 2 ms; avoid the
        15.6 ms WaitForSingleObject(1) timer quantum for hot driver replies */
    const long long cap = f.QuadPart * ms / 1000;
    for (;;) {
        int s = g_drv_status;
        if (s == 1) {
            QueryPerformanceCounter(&t);
            int us = (int)((t.QuadPart - t0.QuadPart) * 1000000 / f.QuadPart);
            if (us > g_diag[dg_resp].load())
                g_diag[dg_resp].store(us);
            return true;
        }
        /* 4..12 are all pending ops (9 = Alloc, 10 = VEIL, 11 = GetPeb,
           12 = QueryRegion); only 1 means completed. */
        if (s < 4 || s > 12)
            return false;
        QueryPerformanceCounter(&t);
        long long el = t.QuadPart - t0.QuadPart;
        if (el > cap) {
            g_drv_stuck.store(true);
            return false;
        }
        if (el < spin) {
            YieldProcessor();
            continue;
        }
        if (!g_drv_done_event || s_blind > 2) {
            SwitchToThread();
            continue;
        }
        if (WaitForSingleObject(static_cast<HANDLE>(g_drv_done_event), 1) == WAIT_TIMEOUT) {
            int s2 = g_drv_status;
            if (s2 < 4 || s2 > 12)
                s_blind++;
        }
    }
}
