#include "esp_resolver.h"
#include "esp-cache/esp_cache.h"
#include "dict-find/dict_find.h"
#include "offsets-load/offsets_load.h"
#include "driver-read/driver_read.h"
#include "diag-hitch/diag_hitch.h"
#include <Windows.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

int esp_resolver(esp_state& s, unsigned long pid)
{
    constexpr std::size_t scan_step = 32 * 1024 * 1024;

    auto rd = [](std::uintptr_t a, void* d, std::size_t n) {
        return a > 0xffff && driver_read(a, d, n);
    };
    auto rdu = [&](std::uintptr_t a) {
        std::uintptr_t v = 0;
        rd(a, &v, sizeof v);
        return v;
    };
    auto rdi = [&](std::uintptr_t a) {
        int v = 0;
        rd(a, &v, sizeof v);
        return v;
    };
    auto finite3 = [](const float* p) {
        for (int i = 0; i < 3; i++)
            if (!std::isfinite(p[i]) || p[i] > 100000.f || p[i] < -100000.f)
                return false;
        return true;
    };
    auto good = [&](std::uintptr_t obj) {
        std::uintptr_t cam = rdu(obj + off::battle_camera);
        std::uintptr_t ents = rdu(obj + off::battle_entities);
        if (!cam || !ents)
            return false;
        float p[3]{}, f[3]{};
        if (!rd(cam + off::cam_pos, p, sizeof p) || !rd(cam + off::cam_fwd, f, sizeof f))
            return false;
        if (!finite3(p) || !finite3(f))
            return false;
        float len = f[0] * f[0] + f[1] * f[1] + f[2] * f[2];
        if (!(len > 0.25f && len < 4.f))
            return false;
        g_cam_obj.store(cam);
        return true;
    };
    auto scan = [&](unsigned long spid) {
        if (s.sc.sec.empty()) {
            std::uintptr_t nsec = rdu(s.ga + off::gc_nsects);
            if (!nsec || nsec > off::gc_max_sects)
                return -1;
            std::vector<std::uintptr_t> raw(nsec * 2);
            if (!rd(s.ga + off::gc_sects, raw.data(), raw.size() * sizeof(std::uintptr_t)))
                return -1;
            for (std::size_t i = 0; i < nsec; i++) {
                std::uintptr_t a = raw[i * 2];
                std::uintptr_t b = raw[i * 2 + 1];
                if (a && b && a + b > a)
                    s.sc.sec.push_back({ a, a + b });
            }
            if (s.sc.sec.empty())
                return -1;
            std::sort(s.sc.sec.begin(), s.sc.sec.end());
            std::size_t m = 0;
            for (std::size_t i = 1; i < s.sc.sec.size(); i++) {
                if (s.sc.sec[i].first > s.sc.sec[m].second)
                    s.sc.sec[++m] = s.sc.sec[i];
                else if (s.sc.sec[i].second > s.sc.sec[m].second)
                    s.sc.sec[m].second = s.sc.sec[i].second;
            }
            s.sc.sec.resize(m + 1);
            s.sc.next = s.sc.sec[0].first;
        }
        HANDLE hp = OpenProcess(PROCESS_QUERY_INFORMATION, FALSE, spid);
        if (!hp)
            return -1;
        int res = 0;
        std::size_t left = scan_step;
        while (left) {
            if (s.sc.done >= s.sc.size) {
                if (s.sc.next >= s.sc.sec[s.sc.idx].second) {
                    if (++s.sc.idx >= s.sc.sec.size()) {
                        res = -1;
                        break;
                    }
                    s.sc.next = s.sc.sec[s.sc.idx].first;
                }
                std::uintptr_t sec_end = s.sc.sec[s.sc.idx].second;
                MEMORY_BASIC_INFORMATION mbi{};
                s.sc.base = 0;
                s.sc.size = 0;
                s.sc.done = 0;
                if (VirtualQueryEx(hp, (void*)s.sc.next, &mbi, sizeof mbi) != sizeof mbi) {
                    s.sc.next = sec_end;
                    continue;
                }
                std::uintptr_t rb = (std::uintptr_t)mbi.BaseAddress;
                std::uintptr_t re = rb + mbi.RegionSize;
                if (rb < s.sc.next)
                    rb = s.sc.next;
                if (re > sec_end)
                    re = sec_end;
                bool readok = mbi.State == MEM_COMMIT
                    && !(mbi.Protect & PAGE_GUARD)
                    && (mbi.Protect & (PAGE_READONLY | PAGE_READWRITE | PAGE_WRITECOPY | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY));
                if (readok && re - rb >= 8) {
                    s.sc.base = rb;
                    s.sc.size = re - rb;
                }
                s.sc.next = re;
                continue;
            }
            std::size_t n = s.sc.size - s.sc.done;
            if (n > s.sbuf.size() * 8)
                n = s.sbuf.size() * 8;
            if (rd(s.sc.base + s.sc.done, s.sbuf.data(), n)) {
                for (std::size_t i = 0; i < n / 8; i++) {
                    std::uint64_t w = s.sbuf[i];
                    bool isb = !s.battle && w == s.klass;
                    bool isu = !s.updater && s.upk && w == s.upk;
                    if (!isb && !isu)
                        continue;
                    std::uintptr_t obj = s.sc.base + s.sc.done + i * 8;
                    if (isb) {
                        if (!good(obj))
                            continue;
                        s.battle = obj;
                        for (const auto& u : s.ups) {
                            if (u.second == obj)
                                s.updater = u.first;
                        }
                    } else {
                        std::uintptr_t link = rdu(obj + off::updater_battle);
                        if (s.battle && link == s.battle)
                            s.updater = obj;
                        else if (!s.battle && link)
                            s.ups.push_back({ obj, link });
                    }
                    if (s.battle && (s.updater || !s.upk)) {
                        res = 1;
                        break;
                    }
                }
            }
            if (res)
                break;
            s.sc.done += n;
            left = n >= left ? 0 : left - n;
        }
        CloseHandle(hp);
        return res;
    };

    std::uint64_t now = GetTickCount64();
    int scan_r = 1;
    if (!s.battle || (!s.updater && s.upk && now >= s.upd_t)) {
        std::uintptr_t b0 = s.battle;
        std::uintptr_t u0 = s.updater;
        scan_r = scan(pid);
        g_diag[dg_scans].fetch_add(1);
        if (scan_r) {
            s.sc = {};
            s.ups.clear();
        }
        if (scan_r < 0 && s.battle)
            s.upd_t = now + 5000;
        if (s.battle != b0 || s.updater != u0)
            s.ok = 0;
    }
    if (!s.battle)
        return scan_r < 0 ? -1 : 0;

    now = GetTickCount64();
    bool want = !s.ok || s.resolve_due == 0 || now >= s.resolve_due;
    if (!want || now < s.resolve_retry)
        return 1;

    int deferred = 0;
    auto resolve = [&]() {
        s.ok = 0;
        deferred = 0;
        int set_n = 0;
        LARGE_INTEGER sb0{}, sbf{};
        QueryPerformanceCounter(&sb0);
        QueryPerformanceFrequency(&sbf);
        auto table = [&](std::uintptr_t dict, unsigned char* hdr, std::vector<unsigned char>& eb) {
            dhdr h{};
            if (!rd(dict + off::dict_entries, &h, sizeof h) || !h.entries)
                return -1;
            std::memcpy(hdr, &h, sizeof h);
            int n = h.count < 0 ? 0 : h.count > 256 ? 256 : h.count;
            eb.resize(n * off::entry_size);
            if (n && !rd(h.entries + off::arr_data, eb.data(), eb.size()))
                return -1;
            return n;
        };
        std::vector<int> par;
        auto set = [&](std::uintptr_t view, esp_set& hs) {
            hs = {};
            std::uintptr_t hn = rdu(rdu(view + off::head_pos) + off::cached_ptr);
            esp_th ht{};
            if (!hn || !rd(hn + off::tr_hier, &ht, sizeof ht) || !ht.hier || ht.idx < 0 || ht.idx > 16384)
                return;
            int cnt = rdi(rdu(ht.hier + off::hier_cnt));
            struct { std::uintptr_t list, parents; } hp{};
            if (cnt <= ht.idx || cnt > 16384 || !rd(ht.hier + off::hier_list, &hp, sizeof hp) || !hp.list || !hp.parents)
                return;
            par.resize(cnt);
            if (!rd(hp.parents, par.data(), par.size() * sizeof(int)))
                return;
            std::vector<std::vector<int>> ch(cnt);
            std::vector<int> dep(cnt, -1);
            for (int i = 0; i < cnt; i++) {
                int d = 0;
                int p = par[i];
                while (p >= 0 && p < cnt && d < 64) {
                    p = par[p];
                    d++;
                }
                if (p >= 0)
                    continue;
                dep[i] = d;
                if (par[i] >= 0)
                    ch[par[i]].push_back(i);
            }
            std::vector<int> ord;
            for (int i = 0; i < cnt; i++) {
                if (dep[i] >= 0)
                    ord.push_back(i);
            }
            std::sort(ord.begin(), ord.end(), [&](int a, int b) { return dep[a] > dep[b]; });
            std::vector<int> sz(cnt, 1);
            std::vector<int> hh(cnt, 1);
            for (int i : ord) {
                int p = par[i];
                if (p < 0)
                    continue;
                sz[p] += sz[i];
                if (hh[p] < hh[i] + 1)
                    hh[p] = hh[i] + 1;
            }
            auto big = [&](int x, int a, int b) {
                int best = -1;
                for (int k : ch[x]) {
                    if (k == a || k == b)
                        continue;
                    if (best < 0 || hh[k] > hh[best] || (hh[k] == hh[best] && sz[k] > sz[best]))
                        best = k;
                }
                return best;
            };
            int bi[20];
            for (int& v : bi)
                v = -1;
            if (dep[ht.idx] < 0)
                return;
            int h = ht.idx;
            int n = -1, c = -1, sp = -1, hip = -1;
            int arm[2] = { -1, -1 };
            int leg[2] = { -1, -1 };
            bool found = false;
            for (int d = 0; d < 12 && h >= 0 && !found; d++) {
                n = par[h];
                c = n >= 0 ? par[n] : -1;
                sp = c >= 0 ? par[c] : -1;
                hip = sp >= 0 ? par[sp] : -1;
                if (hip >= 0) {
                    arm[0] = big(c, n, -1);
                    arm[1] = big(c, n, arm[0]);
                    leg[0] = big(hip, sp, -1);
                    leg[1] = big(hip, sp, leg[0]);
                    found = arm[1] >= 0 && leg[1] >= 0 && hh[arm[1]] >= 4 && hh[leg[1]] >= 3;
                }
                if (!found)
                    h = par[h];
            }
            if (!found)
                return;
            bi[1] = hip;
            bi[2] = sp;
            bi[3] = c;
            bi[4] = n;
            bi[5] = h;
            for (int side = 0; side < 2; side++) {
                int sh = arm[side];
                int up = big(sh, -1, -1);
                int lo = up < 0 ? -1 : big(up, -1, -1);
                int hd = lo < 0 ? -1 : big(lo, -1, -1);
                int lu = leg[side];
                int ll = big(lu, -1, -1);
                int lf = ll < 0 ? -1 : big(ll, -1, -1);
                bi[6 + side] = sh;
                bi[8 + side] = up;
                bi[10 + side] = lo;
                bi[12 + side] = hd;
                bi[14 + side] = lu;
                bi[16 + side] = ll;
                bi[18 + side] = lf;
            }
            esp_th rt{};
            std::uintptr_t rn = rdu(rdu(rdu(view + off::movement_view) + off::move_transform) + off::cached_ptr);
            if (rn && rd(rn + off::tr_hier, &rt, sizeof rt) && rt.hier == ht.hier && rt.idx >= 0 && rt.idx < cnt)
                bi[0] = rt.idx;

            std::vector<unsigned char> mark(cnt);
            unsigned mask = 0;
            for (int i = 0; i < 20; i++) {
                if (bi[i] < 0 || dep[bi[i]] < 0)
                    continue;
                int cur = bi[i];
                for (;;) {
                    mark[cur] = 1;
                    int p = par[cur];
                    if (p < 0)
                        break;
                    cur = p;
                }
                mask |= 1u << i;
            }
            if (!mask)
                return;
            std::vector<int> slot(cnt, -1);
            int nn = 0;
            for (int idx = 0; idx < cnt; idx++) {
                if (!mark[idx])
                    continue;
                if (nn == 256)
                    return;
                slot[idx] = nn;
                hs.node[nn++] = idx;
            }
            for (int j = 0; j < nn; j++) {
                int p = par[hs.node[j]];
                hs.par[j] = p < 0 ? -1 : slot[p];
            }
            int cb = -1;
            for (int i = 0; i < 20; i++) {
                if (!((mask >> i) & 1))
                    continue;
                hs.bn[i] = slot[bi[i]];
                if (cb < 0 || bi[i] > bi[cb])
                    cb = i;
            }
            std::uintptr_t pp = rdu(ht.hier + off::hier_ptrs);
            std::uintptr_t cn = pp && rdu(pp + 8 * (std::uintptr_t)ht.idx) == hn ? rdu(pp + 8 * (std::uintptr_t)bi[cb]) : 0;
            hs.hier = ht.hier;
            hs.list = hp.list;
            hs.cnat = cn ? cn : hn;
            hs.cidx = cn ? bi[cb] : ht.idx;
            hs.cn = nn;
            hs.mask = mask;
        };
        auto utf8 = [](const wchar_t* w, int len, char* out) {
            int n = 0;
            while (len > 0 && !(n = WideCharToMultiByte(CP_UTF8, 0, w, len, out, 39, nullptr, nullptr)))
                len--;
            out[n] = 0;
        };
        auto nick = [&](std::uintptr_t str, char* out) {
            out[0] = 0;
            int len = rdi(str + off::str_len);
            if (len <= 0)
                return;
            if (len > 32)
                len = 32;
            wchar_t w[32];
            if (!rd(str + off::str_chars, w, len * sizeof(wchar_t)))
                return;
            utf8(w, len, out);
        };

        s.ents = rdu(s.battle + off::battle_entities);
        s.cam = rdu(s.battle + off::battle_camera);
        if (s.cam)
            g_cam_obj.store(s.cam);
        if (!s.ents || !s.cam)
            return false;
        s.dict = rdu(rdu(s.ents + off::world_entities) + off::battle_characters);
        std::vector<unsigned char> eb;
        int cnt = s.dict ? table(s.dict, s.d_hdr, eb) : -1;
        if (cnt < 0)
            return false;
        std::uintptr_t selfm = rdu(rdu(s.ents + off::player) + off::player_server);
        int sid = selfm ? rdi(selfm + off::char_id) : 0;
        if (sid > 0) {
            s.self = sid;
            g_self_id.store(sid);
        }

        std::vector<esp_cent> ne;
        ne.reserve(48);
        s.self_model = 0;
        int live = 0;
        for (int i = 0; i < cnt; i++) {
            const unsigned char* en = eb.data() + (std::size_t)i * off::entry_size;
            int hash;
            std::uintptr_t model;
            std::memcpy(&hash, en, 4);
            std::memcpy(&model, en + off::entry_value, 8);
            if (hash < 0 || !model)
                continue;
            live++;
            if (ne.size() >= 48)
                continue;
            int j = 0;
            while (j < s.n && s.e[j].model != model)
                j++;
            if (j < s.n) {
                if (s.self > 0 && s.e[j].id == s.self) {
                    s.self_model = model;
                    continue;
                }
                esp_cent updated = s.e[j];
                std::uintptr_t repl = rdu(model + off::replicated);
                if (repl) {
                    std::uintptr_t np = rdu(repl + off::repl_pos);
                    if (np) updated.prim = np;
                }
                ne.push_back(updated);
                continue;
            }
            if (off::replicated < off::char_id)
                continue;
            std::vector<unsigned char> mb(off::replicated + 8 - off::char_id);
            if (mb.size() < 16 || !rd(model + off::char_id, mb.data(), mb.size()))
                continue;
            esp_cent c{};
            c.model = model;
            std::uintptr_t cfg, repl;
            std::memcpy(&c.id, mb.data(), 4);
            std::memcpy(&cfg, mb.data() + (off::char_cfg - off::char_id), 8);
            std::memcpy(&repl, mb.data() + (off::replicated - off::char_id), 8);
            if (c.id == s.self) {
                s.self_model = model;
                continue;
            }
            c.prim = rdu(repl + off::repl_pos);
            if (!c.prim)
                continue;
            c.tall = 1.75f;
            float stand = 0.f;
            std::uintptr_t phys = rdu(cfg + off::cfg_physics);
            if (phys && rd(phys + off::stand_len, &stand, sizeof stand) && stand > 0.5f && stand < 2.6f)
                c.tall = stand + 0.4f;
            ne.push_back(c);
        }

        std::uintptr_t fov_at = 0;
        std::uintptr_t cm_klass = rdu(s.ga + off::cmcore_ti);
        std::uintptr_t cm_inst = cm_klass ? rdu(rdu(cm_klass + off::il2_statics) + off::cmcore_inst) : 0;
        std::uintptr_t cm_list = cm_inst ? rdu(cm_inst + off::cmcore_brains) : 0;
        std::uintptr_t cm_arr = cm_list ? rdu(cm_list + off::list_items) : 0;
        int cm_n = cm_list ? rdi(cm_list + off::list_size) : 0;
        for (int i = 0; !fov_at && i < cm_n && i < 4; i++) {
            std::uintptr_t brain = rdu(cm_arr + off::arr_data + 8 * (std::uintptr_t)i);
            std::uintptr_t cam = brain ? rdu(rdu(brain + off::brain_cam) + off::cached_ptr) : 0;
            float f = 0.f;
            if (cam && rd(cam + off::cam_fov, &f, sizeof f) && f >= 5.f && f <= 170.f)
                fov_at = cam + off::cam_fov;
        }
        g_cam_fov_obj.store(fov_at);
        s.views = s.updater ? rdu(s.updater + off::view_updaters) : 0;
        std::vector<unsigned char> vb;
        int vcnt = s.views ? table(s.views, s.v_hdr, vb) : -1;
        if (vcnt < 0) {
            s.views = 0;
            vcnt = 0;
        }
        s.sdict = rdu(rdu(s.battle + off::slots) + off::slot_ents);
        std::vector<unsigned char> sb;
        int scnt = s.sdict ? table(s.sdict, s.n_hdr, sb) : -1;
        if (scnt < 0) {
            s.sdict = 0;
            scnt = 0;
        }
        std::uintptr_t models = rdu(s.ents + off::ents_models);
        int ec = (int)ne.size();
        std::uintptr_t cp[3][48]{};
        for (int q = 0; q < ec; q++) {
            cp[0][q] = ne[q].model;
            cp[1][q] = ne[q].model;
            for (int i = 0; i < vcnt; i++) {
                const unsigned char* en = vb.data() + (std::size_t)i * off::entry_size;
                int hash, key;
                std::memcpy(&hash, en, 4);
                std::memcpy(&key, en + off::entry_key, 4);
                if (hash < 0 || key != ne[q].id)
                    continue;
                std::memcpy(&cp[2][q], en + off::entry_value, 8);
                break;
            }
        }
        const std::uintptr_t co[3][5] = {
            { off::char_data, off::data_common, off::common_role, off::prim_value, off::ident_id },
            { off::item_in_hands, off::item_wrap, off::item_data, off::prim_value, off::ident_id },
            { off::view_content, off::content_value }
        };
        const int cl[3] = { 5, 5, 2 };
        std::uintptr_t tb[3][48];
        for (int st = 0; st < 5; st++) {
            s.sp.clear();
            std::memset(tb, 0, sizeof tb);
            for (int k = 0; k < 3; k++) {
                if (st >= cl[k])
                    continue;
                for (int q = 0; q < ec; q++) {
                    if (cp[k][q] > 0xffff)
                        s.sp.push_back({ cp[k][q] + co[k][st], 8, (std::uint32_t)((k * 48 + q) * 8) });
                }
            }
            if (!s.sp.empty() && !driver_read_scatter(s.sp.data(), s.sp.size(), tb, sizeof tb))
                return false;
            for (int k = 0; k < 3; k++) {
                if (st >= cl[k])
                    continue;
                for (int q = 0; q < ec; q++)
                    cp[k][q] = tb[k][q];
            }
        }
        int sl[2][48]{};
        s.sp.clear();
        for (int k = 0; k < 2; k++) {
            for (int q = 0; q < ec; q++) {
                if (cp[k][q] > 0xffff)
                    s.sp.push_back({ cp[k][q] + off::str_len, 4, (std::uint32_t)((k * 48 + q) * 4) });
            }
        }
        if (!s.sp.empty() && !driver_read_scatter(s.sp.data(), s.sp.size(), sl, sizeof sl))
            return false;
        wchar_t sw[2][48][32]{};
        s.sp.clear();
        for (int k = 0; k < 2; k++) {
            for (int q = 0; q < ec; q++) {
                if (sl[k][q] > 32)
                    sl[k][q] = 32;
                if (sl[k][q] > 0 && cp[k][q] > 0xffff)
                    s.sp.push_back({ cp[k][q] + off::str_chars, (std::uint32_t)(sl[k][q] * 2), (std::uint32_t)((k * 48 + q) * 64) });
            }
        }
        if (!s.sp.empty() && !driver_read_scatter(s.sp.data(), s.sp.size(), sw, sizeof sw))
            return false;
        for (int q = 0; q < ec; q++) {
            esp_cent& c = ne[q];
            std::uintptr_t entm = 0;
            if (models && dict_find(models, c.id, entm) && entm) {
                std::uintptr_t client = rdu(entm + off::entity_client);
                if (client) {
                    std::uintptr_t sm = rdu(client + off::client_set_move);
                    if (sm) c.set_move = sm;
                }
            }
            c.item[0] = 0;
            c.role = 3;
            char rid[40];
            rid[0] = 0;
            if (sl[0][q] > 0)
                utf8(sw[0][q], sl[0][q], rid);
            if (!std::strcmp(rid, "cop"))
                c.role = 1;
            else if (!std::strcmp(rid, "robber"))
                c.role = 2;
            if (sl[1][q] > 0)
                utf8(sw[1][q], sl[1][q], c.item);
            for (int i = 0; !c.name[0] && i < scnt; i++) {
                const unsigned char* en = sb.data() + (std::size_t)i * off::entry_size;
                int hash, key;
                std::uintptr_t slot;
                std::memcpy(&hash, en, 4);
                std::memcpy(&key, en + off::entry_key, 4);
                if (hash < 0 || key != c.id)
                    continue;
                std::memcpy(&slot, en + off::entry_value, 8);
                nick(rdu(rdu(slot + off::slot_nick) + off::prim_value), c.name);
                break;
            }
            std::uintptr_t view = cp[2][q];
            if (view == c.view && (c.hs.mask || !view))
                continue;
            if (view == c.view && !c.hs.mask && c.tries >= esp_tries_max) {
                if (((c.tries++) % 10) != 0)
                    continue;
            }
            if (view && set_n) {
                LARGE_INTEGER tq{};
                QueryPerformanceCounter(&tq);
                if ((tq.QuadPart - sb0.QuadPart) * 1000 > 24 * sbf.QuadPart) {
                    deferred = 1;
                    continue;
                }
            }
            if (view != c.view)
                c.tries = 0;
            c.view = view;
            c.hs = {};
            std::memset(c.hmask, 0, sizeof c.hmask);
            c.lmask = 0;
            c.stale = 0;
            if (!view)
                continue;
            set(view, c.hs);
            set_n++;
            if (!c.hs.mask)
                c.tries++;
        }

        if (s.self_model) {
            std::uintptr_t p = s.self_model;
            const std::uintptr_t hop[5] = { off::char_data, off::data_common, off::common_role, off::prim_value, off::ident_id };
            for (int i = 0; i < 5 && p; i++)
                p = rdu(p + hop[i]);
            char rid[40];
            nick(p, rid);
            int role = 3;
            if (!std::strcmp(rid, "cop"))
                role = 1;
            else if (!std::strcmp(rid, "robber"))
                role = 2;
            g_esp_self_role.store(role);
        }
        if (s.self > 0) {
            char got[40]{};
            for (int i = 0; i < scnt; i++) {
                const unsigned char* en = sb.data() + (std::size_t)i * off::entry_size;
                int hash, key;
                std::uintptr_t slot;
                std::memcpy(&hash, en, 4);
                std::memcpy(&key, en + off::entry_key, 4);
                if (hash < 0 || key != s.self)
                    continue;
                std::memcpy(&slot, en + off::entry_value, 8);
                nick(rdu(rdu(slot + off::slot_nick) + off::prim_value), got);
                break;
            }
            if (got[0]) {
                int dst = 1 - g_self_nick_i.load(std::memory_order_relaxed);
                std::memcpy(g_self_nick[dst], got, 40);
                g_self_nick_i.store(dst, std::memory_order_release);
            }
        }
        s.n = (int)ne.size();
        for (int i = 0; i < s.n; i++)
            s.e[i] = ne[i];
        s.raw = live;
        s.ok = 1;
        return true;
    };

    LARGE_INTEGER freq, t0, t1;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&t0);
    bool ok = resolve();
    QueryPerformanceCounter(&t1);
    if (freq.QuadPart) {
        int us = (int)(((t1.QuadPart - t0.QuadPart) * 1000000ll) / freq.QuadPart);
        g_resolve_us.store(us);
        if (us > g_diag[dg_resolve].load())
            g_diag[dg_resolve].store(us);
    }
    if (!ok) {
        if (s.battle && !good(s.battle)) {
            s.battle = 0;
            s.updater = 0;
            s.ok = 0;
            s.sc = {};
        }
        s.resolve_retry = now + 400;
        return 1;
    }
    s.resolve_due = now + (deferred ? 30 : 400);
    s.resolve_retry = 0;
    return 2;
}

