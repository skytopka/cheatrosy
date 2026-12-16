#include "spread_read.h"
#include "esp-cache/esp_cache.h"
#include "offsets-load/offsets_load.h"
#include "driver-read/driver_read.h"
#include <cmath>
#include <cstdint>

bool spread_read(spread_snap& out)
{
    out = {};
    std::uintptr_t battle = g_battle.load();
    if (battle < 0x10000)
        return false;
    auto rd = [](std::uintptr_t a, void* d, std::size_t n) -> bool {
        return a >= 0x10000 && driver_read(a, d, n);
    };
    auto rdu = [&](std::uintptr_t a) -> std::uintptr_t {
        std::uintptr_t v = 0;
        if (!rd(a, &v, 8))
            return 0;
        return v;
    };
    std::uintptr_t ents = rdu(battle + off::battle_entities);
    std::uintptr_t player = rdu(ents + off::player);
    std::uintptr_t model = rdu(player + off::player_server);
    std::uintptr_t priv = rdu(model + off::char_private);
    std::uintptr_t rnd = rdu(priv + off::private_random);
    std::uintptr_t seed_obj = rdu(rnd + off::random_seed);
    std::uintptr_t spr = rdu(priv + off::private_spread);
    if (!rd(seed_obj + off::prim_value, &out.seed, 8))
        return false;
    if (!rd(spr + off::spread_radius, &out.spread, 4))
        return false;
    std::uintptr_t state = rdu(spr + off::spread_state);
    float smin = 0.f;
    float smax = 0.f;
    if (rd(state + off::state_min, &smin, 4) && rd(state + off::state_max, &smax, 4)
        && std::isfinite(smin) && std::isfinite(smax) && smax >= smin) {
        out.smin = smin;
        out.smax = smax;
        out.state_ok = 1;
    }
    auto tick_of = [&](std::uintptr_t obj, float& dec) -> bool {
        float d = 0.f;
        float n = 0.f;
        if (obj < 0x10000 || !rd(obj + off::tick_dec, &d, 4) || !rd(obj + off::shot_inc, &n, 4))
            return false;
        if (!(d > 0.00001f && d < 0.05f && n >= 0.f && n < 0.05f))
            return false;
        dec = d;
        return true;
    };
    auto slot = [&](std::uintptr_t obj, int at) -> std::uintptr_t {
        std::uintptr_t p = 0;
        if (!rd(obj + at, &p, 8) || p < 0x10000)
            return 0;
        return p;
    };
    std::uintptr_t hands = rdu(model + off::item_in_hands);
    std::uintptr_t cur = rdu(hands + off::item_wrap);
    std::uintptr_t data = rdu(cur + off::item_data);
    std::uintptr_t item = rdu(data + off::prim_value);
    std::uintptr_t wfn = rdu(item + off::item_weapon_fn);
    std::uintptr_t wgot = slot(wfn, 0x28);
    if (!wgot)
        wgot = slot(wfn, 0x20);
    std::uintptr_t wdesc = slot(wgot, 0x10);
    if (!wdesc)
        wdesc = wgot;
    std::uintptr_t sfn = rdu(wdesc + off::weapon_spread_fn);
    std::uintptr_t sgot = slot(sfn, 0x28);
    if (!sgot)
        sgot = slot(sfn, 0x20);
    std::uintptr_t sdesc = slot(sgot, 0x10);
    if (!sdesc)
        sdesc = sgot;
    std::uintptr_t ws = slot(sdesc, (int)off::spread_value);
    float dec = 0.f;
    if (!tick_of(ws, dec))
        tick_of(sdesc, dec);
    out.tick_dec = dec;
    rd(spr + off::spread_off_x, &out.off_x, 4);
    rd(spr + off::spread_off_y, &out.off_y, 4);
    std::uintptr_t args = rdu(model + off::char_shot_args);
    std::uintptr_t pos = rdu(args + off::shot_args_pos);
    std::uintptr_t dir = rdu(args + off::shot_args_dir);
    if (rd(pos + off::prim_value, out.shot_pos, 12) && rd(dir + off::prim_value, out.shot_dir, 12))
        out.shot = 1;
    std::uintptr_t interp = rdu(model + off::char_shot_interp);
    if (rd(interp + off::interp_pos, out.origin, 12))
        out.origin_ok = 1;
    if (rd(interp + off::interp_look, out.look, 12))
        out.look_ok = 1;
    return true;
}
