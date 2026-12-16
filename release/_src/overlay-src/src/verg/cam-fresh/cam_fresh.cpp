#include "cam_fresh.h"
#include "esp-cache/esp_cache.h"
#include "offsets-load/offsets_load.h"
#include "driver-read/driver_read.h"
#include "esp-cam-put/esp_cam_put.h"
#include "esp-cam-get/esp_cam_get.h"
#include <Windows.h>
#include <cmath>
#include <cstring>

bool cam_fresh(esp_cam_sample& out)
{
    static float fov = 60.f;
    esp_cam_sample prev{};
    if (esp_cam_get(prev) && prev.fov >= 5.f && prev.fov <= 170.f)
        fov = prev.fov;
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
    std::uintptr_t obj = g_cam_obj.load();
    if (obj) {
        unsigned char blob[0x50]{};
        if (driver_read_ms(obj + off::cam_pos, blob, sizeof blob, 0)) {
            esp_cam_sample s{};
            std::memcpy(s.cam, blob, sizeof s.cam);
            std::memcpy(s.fwd, blob + (off::cam_fwd - off::cam_pos), sizeof s.fwd);
            std::memcpy(s.right, blob + (off::cam_right - off::cam_pos), sizeof s.right);
            std::memcpy(s.up, blob + (off::cam_up - off::cam_pos), sizeof s.up);
            if (finite3(s.cam) && finite3(s.fwd) && finite3(s.right) && finite3(s.up)
                && unit3(s.fwd) && unit3(s.right) && unit3(s.up)) {
                std::uintptr_t fo = g_cam_fov_obj.load();
                float f = 0.f;
                if (fo && driver_read_ms(fo, &f, sizeof f, 0) && std::isfinite(f) && f >= 5.f && f <= 170.f)
                    fov = f;
                s.fov = fov;
                LARGE_INTEGER qpc{};
                QueryPerformanceCounter(&qpc);
                s.qpc = qpc.QuadPart;
                esp_cam_put(s);
                out = s;
                return true;
            }
        }
    }
    return esp_cam_get(out);
}
