#include "unpack_slot.h"
#include "esp-cache/esp_cache.h"
#include "offsets-load/offsets_load.h"
#include "driver-read/driver_read.h"

bool unpack_slot(std::uintptr_t ga, int raw, int& index, int& payload, int* dur)
{
    static int shift = -1;
    static int mask_i = 0;
    static int shift_p = 0;
    static int mask_p = 0;
    static int shift_d = 0;
    static int mask_d = 0;
    static int ep = -1;
    int now = g_world_epoch.load(std::memory_order_relaxed);
    if (now != ep) {
        ep = now;
        shift = -1;
    }
    index = -1;
    payload = 0;
    if (dur)
        *dur = 0;
    if (!ga)
        return false;
    if (shift < 0) {
        std::uintptr_t k = 0;
        std::uintptr_t st = 0;
        int w[9]{};
        if (!driver_read(ga + off::slot_ti, &k, 8) || !k)
            return false;
        if (!driver_read(k + off::il2_statics, &st, 8) || !st)
            return false;
        if (!driver_read(st, w, sizeof w) || !w[8])
            return false;
        shift = w[5];
        mask_i = w[8];
        shift_p = w[4];
        mask_p = w[7];
        shift_d = w[3];
        mask_d = w[6];
    }
    if (dur)
        *dur = (raw >> shift_d) & mask_d;
    int item = (raw >> shift) & mask_i;
    if (item <= 0)
        return true;
    index = item - 1;
    payload = (raw >> shift_p) & mask_p;
    return true;
}
