#include "esp_camera.h"
#include "esp-cache/esp_cache.h"
#include "offsets-load/offsets_load.h"
#include "driver-read-scatter/driver_read_scatter.h"
#include "esp-snap-put/esp_snap_put.h"
#include "esp-cam-put/esp_cam_put.h"
#include "diag-hitch/diag_hitch.h"
#include <Windows.h>
#include <cmath>
#include <cstdint>
#include <cstring>

#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x00000002
#endif

std::atomic<int> g_cam_hz{ 0 };

void esp_camera_start()
{
    static std::atomic<int> once{ 0 };
    if (once.exchange(1))
        return;

    LPTHREAD_START_ROUTINE proc = [](void*) -> DWORD {
        ULONGLONG hz_t = 0;
        int hz_n = 0;
        float fov = 60.f;
        long long last_put = 0;
        LARGE_INTEGER qf{};
        QueryPerformanceFrequency(&qf);
        HANDLE timer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
        if (!timer)
            timer = CreateWaitableTimerW(nullptr, FALSE, nullptr);
        auto finite3 = [](const float* p) {
            for (int i = 0; i < 3; i++)
                if (!std::isfinite(p[i]) || p[i] > 100000.f || p[i] < -100000.f)
                    return false;
            return true;
        };
        auto unit3 = [](const float* p) {
            float len = p[0] * p[0] + p[1] * p[1] + p[2] * p[2];
            return len >= 0.25f && len <= 4.f;
        };
        while (g_esp_run.load()) {
            LARGE_INTEGER t0{};
            QueryPerformanceCounter(&t0);
            std::uintptr_t obj = g_cam_obj.load();
            if (!obj) {
                Sleep(2);
                continue;
            }
            std::uintptr_t fo = g_cam_fov_obj.load();
            constexpr std::size_t n = 0x50;
            unsigned char blob[n + 4]{};
            drv_span sp[2] = { { obj + off::cam_pos, (std::uint32_t)n, 0 }, { fo, 4, (std::uint32_t)n } };
            if (driver_read_scatter(sp, fo ? 2 : 1, blob, sizeof blob, true)) {
                esp_cam_sample s{};
                std::memcpy(s.cam, blob, sizeof s.cam);
                std::memcpy(s.fwd, blob + (off::cam_fwd - off::cam_pos), sizeof s.fwd);
                std::memcpy(s.right, blob + (off::cam_right - off::cam_pos), sizeof s.right);
                std::memcpy(s.up, blob + (off::cam_up - off::cam_pos), sizeof s.up);
                if (finite3(s.cam) && finite3(s.fwd) && finite3(s.right) && finite3(s.up)
                    && unit3(s.fwd) && unit3(s.right) && unit3(s.up)) {
                    float f = 0.f;
                    std::memcpy(&f, blob + n, sizeof f);
                    if (std::isfinite(f) && f >= 5.f && f <= 170.f)
                        fov = f;
                    s.fov = fov;
                    LARGE_INTEGER qpc{};
                    QueryPerformanceCounter(&qpc);
                    s.qpc = qpc.QuadPart;
                    esp_cam_put(s);
                    if (last_put) {
                        int gap = (int)((qpc.QuadPart - last_put) * 1000 / qf.QuadPart);
                        if (gap > g_diag[dg_cam_gap].load())
                            g_diag[dg_cam_gap].store(gap);
                    }
                    last_put = qpc.QuadPart;
                    ULONGLONG t = GetTickCount64();
                    if (!hz_t)
                        hz_t = t;
                    hz_n++;
                    if (t - hz_t >= 1000) {
                        g_cam_hz.store(hz_n);
                        hz_n = 0;
                        hz_t = t;
                    }
                }
            }
            LARGE_INTEGER t1{};
            QueryPerformanceCounter(&t1);
            long long remain = 1000 - (t1.QuadPart - t0.QuadPart) * 1000000 / qf.QuadPart;
            if (remain > 0) {
                LARGE_INTEGER due{};
                due.QuadPart = -(remain * 10);
                if (timer && SetWaitableTimer(timer, &due, 0, nullptr, nullptr, FALSE))
                    WaitForSingleObject(timer, 20);
                else
                    Sleep(1);
            }
        }
        if (timer)
            CloseHandle(timer);
        return 0;
    };
    HANDLE th = CreateThread(nullptr, 0, proc, nullptr, 0, nullptr);
    if (th)
        CloseHandle(th);
}
