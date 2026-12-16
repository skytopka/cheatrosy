#include "no_recoil.h"
#include "esp-cache/esp_cache.h"
#include "offsets-load/offsets_load.h"
#include "driver-read/driver_read.h"
#include "driver-write/driver_write.h"
#include <Windows.h>
#include <cstdint>
#include <cstring>
#include <unordered_set>
#include <vector>

extern "C" {
    void     game_scene_debug(std::uint64_t* battle, std::uint64_t* updater, int* scanning);
    std::uint64_t game_resolve_class(const char* name);
}

void no_recoil_start()
{
    static std::atomic<int> once{ 0 };
    if (once.exchange(1))
        return;
    HANDLE th = CreateThread(nullptr, 0, [](void*) -> DWORD {
        /* 72-byte entry matching Focus sub_18007FB90/sub_180145000 (24B vectors in release). */
        struct tbl_entry {
            std::uintptr_t addr;
            std::vector<std::uint8_t> orig;
            std::vector<std::uint8_t> patch;
            std::uintptr_t owner;
            std::uintptr_t owner_klass;
        };
        static_assert(sizeof(tbl_entry) == 72, "tbl_entry layout");

        auto rdu = [](std::uintptr_t a) -> std::uintptr_t {
            std::uintptr_t v = 0;
            if (a < 0x10000 || !driver_read(a, &v, 8))
                return 0;
            return v;
        };
        auto rdi = [](std::uintptr_t a) -> int {
            int v = 0;
            if (a < 0x10000 || !driver_read(a, &v, 4))
                return 0;
            return v;
        };
        auto class_is = [&](std::uintptr_t obj, const char* want) -> bool {
            std::uintptr_t klass = rdu(obj);
            if (klass < 0x10000)
                return false;
            std::uintptr_t np = rdu(klass + 0x10);
            if (np < 0x10000)
                return false;
            char nm[48]{};
            if (!driver_read(np, nm, sizeof(nm) - 1))
                return false;
            nm[sizeof(nm) - 1] = 0;
            return std::strcmp(nm, want) == 0;
        };

        std::vector<tbl_entry> rec_tbl;
        std::vector<tbl_entry> spr_tbl;
        std::unordered_set<std::uintptr_t> seen;

        auto cache_zero = [&](std::vector<tbl_entry>& tbl, std::uintptr_t addr, std::size_t n, std::uintptr_t owner, bool apply_now) {
            if (addr < 0x10000 || n == 0 || n > 4096 || seen.count(addr))
                return;
            std::uintptr_t ok = 0;
            if (owner) {
                ok = rdu(owner);
                if (ok < 0x10000)
                    return;
            }
            tbl_entry e{};
            e.addr = addr;
            e.orig.resize(n);
            if (!driver_read(addr, e.orig.data(), n))
                return;
            e.patch.assign(n, 0);
            e.owner = owner;
            e.owner_klass = ok;
            seen.insert(addr);
            if (apply_now)
                driver_write(addr, e.patch.data(), n);
            tbl.push_back(std::move(e));
        };

        auto prune_dead = [&](std::vector<tbl_entry>& tbl) -> bool {
            bool dropped = false;
            for (std::size_t i = 0; i < tbl.size();) {
                tbl_entry& e = tbl[i];
                bool dead = (e.addr < 0x10000) || (e.owner && rdu(e.owner) != e.owner_klass);
                if (dead) {
                    if (e.addr)
                        seen.erase(e.addr);
                    e = std::move(tbl.back());
                    tbl.pop_back();
                    dropped = true;
                } else {
                    ++i;
                }
            }
            return dropped;
        };

        auto apply_table = [&](std::vector<tbl_entry>& tbl, bool on) {
            std::uintptr_t last_owner = 0;
            bool last_ok = true;
            for (auto& e : tbl) {
                if (e.addr < 0x10000)
                    continue;
                if (e.owner) {
                    if (e.owner != last_owner) {
                        last_owner = e.owner;
                        last_ok = (rdu(e.owner) == e.owner_klass);
                    }
                    if (!last_ok) {
                        seen.erase(e.addr);
                        e.addr = 0;
                        continue;
                    }
                }
                const auto& buf = on ? e.patch : e.orig;
                driver_write(e.addr, buf.data(), buf.size());
            }
        };

        auto add_weapon_spread = [&](std::uintptr_t ws, bool apply_sp) {
            if (!class_is(ws, "WeaponSpread"))
                return;
            std::uintptr_t st_min = off::state_min ? off::state_min : 0x10;
            for (int j = 0x10; j <= 0x38; j += 8) {
                std::uintptr_t st = rdu(ws + (std::uintptr_t)j);
                if (class_is(st, "WeaponStateSpread"))
                    cache_zero(spr_tbl, st + st_min, 8, st, apply_sp);
            }
            std::uintptr_t sinc = off::shot_inc ? off::shot_inc : 0x40;
            cache_zero(spr_tbl, ws + sinc, 4, ws, apply_sp);
        };

        auto add_spread_desc = [&](std::uintptr_t sdesc, bool apply_sp) {
            if (!class_is(sdesc, "WeaponSpreadDescription"))
                return;
            std::uintptr_t ws = rdu(sdesc + (off::spread_value ? off::spread_value : 0x20));
            add_weapon_spread(ws, apply_sp);
        };

        auto gather_all = [&](std::uintptr_t ga, std::uintptr_t beu, bool apply_nr, bool apply_sp) {
            if (class_is(beu, "BattleEntitiesUpdater")) {
                std::uintptr_t content = rdu(beu + 0x68);
                if (class_is(content, "BattleScreenContent")) {
                    std::uintptr_t wvd = rdu(content + 0x1A0);
                    if (!class_is(wvd, "WeaponViewDescriptions")) {
                        wvd = 0;
                        for (std::uintptr_t off_c = 0x170; off_c <= 0x1F8; off_c += 8) {
                            std::uintptr_t cand = rdu(content + off_c);
                            if (class_is(cand, "WeaponViewDescriptions")) {
                                wvd = cand;
                                break;
                            }
                        }
                    }
                    if (wvd) {
                        std::uintptr_t list = rdu(wvd + 0x18);
                        std::uintptr_t arr = rdu(list + (off::list_items ? off::list_items : 0x10));
                        int cnt = rdi(list + (off::list_size ? off::list_size : 0x18));
                        auto visit_wv = [&](std::uintptr_t wv) {
                            std::uintptr_t wf = rdu(wv + 0x178);
                            if (!class_is(wf, "WeaponFireViewDescription"))
                                return;
                            std::uintptr_t rec = rdu(wf + 0x18);
                            if (class_is(rec, "SpriteRecoilViewDescription")) {
                                cache_zero(rec_tbl, rec + 0x18, 16, rec, apply_nr);
                                std::uintptr_t offs = rdu(rec + 0x38);
                                if (offs >= 0x10000) {
                                    std::uintptr_t oarr = rdu(offs + 0x10);
                                    int ocnt = rdi(offs + 0x18);
                                    if (oarr >= 0x10000 && ocnt >= 1 && ocnt <= 510)
                                        cache_zero(rec_tbl, oarr + 0x20, (std::size_t)ocnt * 8, oarr, apply_nr);
                                }
                            }
                            std::uintptr_t camk = rdu(wf + 0x20);
                            if (class_is(camk, "WeaponShotCameraViewDescription")) {
                                cache_zero(rec_tbl, camk + 0x18, 8, camk, apply_nr);
                                cache_zero(rec_tbl, camk + 0x28, 4, camk, apply_nr);
                            }
                            std::uintptr_t spv = rdu(wf + 0x28);
                            if (class_is(spv, "WeaponSpreadViewDescription"))
                                cache_zero(spr_tbl, spv + 0x18, 36, spv, apply_sp);
                        };
                        if (arr >= 0x10000 && cnt > 0 && cnt <= 512) {
                            for (int i = 0; i < cnt; ++i)
                                visit_wv(rdu(arr + 0x20 + (std::uintptr_t)i * 8));
                        } else {
                            std::uintptr_t dict = rdu(wvd + 0x20);
                            std::uintptr_t ents = rdu(dict + (off::dict_entries ? off::dict_entries : 0x18));
                            int dcnt = rdi(dict + 0x20);
                            if (ents >= 0x10000 && dcnt > 0 && dcnt <= 512) {
                                for (int i = 0; i < dcnt; ++i) {
                                    std::uintptr_t ent = ents + 0x20 + (std::uintptr_t)i * 0x18;
                                    if (rdi(ent) >= 0)
                                        visit_wv(rdu(ent + 0x10));
                                }
                            }
                        }
                    }
                }
            }

            std::uintptr_t stat_off = off::il2_statics ? off::il2_statics : 0xB8;
            std::uintptr_t el_off   = off::enum_list   ? off::enum_list   : 0x10;
            std::uintptr_t li_off   = off::list_items  ? off::list_items  : 0x10;
            std::uintptr_t ls_off   = off::list_size   ? off::list_size   : 0x18;

            std::uintptr_t wsd_k = (std::uintptr_t)game_resolve_class("WeaponSpreadDescriptions");
            if (wsd_k >= 0x10000) {
                std::uintptr_t sf = rdu(wsd_k + stat_off);
                if (sf >= 0x10000) {
                    std::uintptr_t eobj = rdu(sf);
                    std::uintptr_t list = rdu(eobj + el_off);
                    std::uintptr_t arr = rdu(list + li_off);
                    int cnt = rdi(list + ls_off);
                    if (arr >= 0x10000 && cnt > 0 && cnt <= 256) {
                        for (int i = 0; i < cnt; ++i)
                            add_spread_desc(rdu(arr + 0x20 + (std::uintptr_t)i * 8), apply_sp);
                    }
                    for (std::uintptr_t s = 0x08; s <= 0xC0; s += 8)
                        add_spread_desc(rdu(sf + s), apply_sp);
                }
            }

            if (ga >= 0x10000 && off::weapon_descs_ti) {
                std::uintptr_t wd_k = rdu(ga + off::weapon_descs_ti);
                std::uintptr_t sf = rdu(wd_k + stat_off);
                if (sf >= 0x10000) {
                    auto visit_wd = [&](std::uintptr_t wdesc) {
                        if (!class_is(wdesc, "WeaponDescription"))
                            return;
                        std::uintptr_t sfn = rdu(wdesc + (off::weapon_spread_fn ? off::weapon_spread_fn : 0x70));
                        std::uintptr_t sgot = rdu(sfn + 0x28);
                        if (sgot < 0x10000)
                            sgot = rdu(sfn + 0x20);
                        std::uintptr_t sdesc = rdu(sgot + 0x10);
                        if (!class_is(sdesc, "WeaponSpreadDescription"))
                            sdesc = sgot;
                        add_spread_desc(sdesc, apply_sp);
                    };
                    std::uintptr_t eobj = rdu(sf);
                    std::uintptr_t list = rdu(eobj + el_off);
                    std::uintptr_t arr = rdu(list + li_off);
                    int cnt = rdi(list + ls_off);
                    if (arr >= 0x10000 && cnt > 0 && cnt <= 256) {
                        for (int i = 0; i < cnt; ++i)
                            visit_wd(rdu(arr + 0x20 + (std::uintptr_t)i * 8));
                    }
                    for (std::uintptr_t s = 0x08; s <= 0x180; s += 8)
                        visit_wd(rdu(sf + s));
                }
            }
        };

        unsigned long prev_pid = 0;
        std::uintptr_t last_beu = 0;
        bool prev_nr = false;
        bool prev_sp = false;
        DWORD last_scan = 0;

        while (g_esp_run.load()) {
            unsigned long pid = g_esp_pid.load();
            if (pid != prev_pid) {
                rec_tbl.clear();
                spr_tbl.clear();
                seen.clear();
                prev_pid = pid;
                last_beu = 0;
                prev_nr = false;
                prev_sp = false;
                last_scan = 0;
            }
            std::uintptr_t ga = g_ga.load();
            bool want_nr = g_nr_on.load() != 0;
            bool want_sp = g_aim_spread.load() != 0;
            if (!pid || !ga) {
                Sleep(20);
                continue;
            }
            if (!want_nr && !want_sp && rec_tbl.empty() && spr_tbl.empty()) {
                Sleep(20);
                continue;
            }

            std::uint64_t beu64 = 0;
            game_scene_debug(nullptr, &beu64, nullptr);
            std::uintptr_t beu = (std::uintptr_t)beu64;

            DWORD now = GetTickCount();
            bool edge = (want_nr != prev_nr) || (want_sp != prev_sp);
            bool need_gather = (want_nr || want_sp) && (
                (beu && beu != last_beu) ||
                (now - last_scan >= 500) ||
                edge
            );

            if (need_gather) {
                prune_dead(rec_tbl);
                prune_dead(spr_tbl);
                gather_all(ga, beu, want_nr, want_sp);
                last_beu = beu;
                last_scan = now;
            }
            if (want_nr != prev_nr) {
                apply_table(rec_tbl, want_nr);
                prev_nr = want_nr;
            }
            if (want_sp != prev_sp) {
                apply_table(spr_tbl, want_sp);
                prev_sp = want_sp;
            }
            Sleep(20);
        }

        if (prev_nr)
            apply_table(rec_tbl, false);
        if (prev_sp)
            apply_table(spr_tbl, false);
        return 0;
    }, nullptr, 0, nullptr);
    if (th)
        CloseHandle(th);
}
