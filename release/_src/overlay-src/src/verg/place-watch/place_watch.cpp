#include "place_watch.h"
#include "offsets-load/offsets_load.h"
#include "driver-read/driver_read.h"

std::atomic<int> g_place_gen{ 0 };

int place_watch(std::uintptr_t battle)
{
    if (battle <= 0xffff)
        return 0;
    std::uintptr_t bent = off::battle_loc ? off::battle_loc : 0x508;
    std::uintptr_t d_off = off::loc_desc ? off::loc_desc : 0x10;
    std::uintptr_t s_off = off::loc_sector ? off::loc_sector : 0x18;
    std::uintptr_t model = 0;
    if (!driver_read(battle + bent, &model, 8) || model <= 0xffff)
        return 0;
    std::uintptr_t loc = 0;
    std::uintptr_t sec = 0;
    driver_read(model + d_off, &loc, 8);
    driver_read(model + s_off, &sec, 8);
    static std::atomic<std::uintptr_t> loc0{ 0 };
    static std::atomic<std::uintptr_t> sec0{ 0 };
    std::uintptr_t pl = loc0.load();
    std::uintptr_t ps = sec0.load();
    int chg = pl && ((loc && loc != pl) || (sec && sec != ps));
    if (loc)
        loc0.store(loc);
    if (sec)
        sec0.store(sec);
    if (chg)
        g_place_gen.fetch_add(1);
    return chg;
}
