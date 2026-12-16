#include "cfg_io.h"
#include "esp-cache/esp_cache.h"
#include "gui/state/state.h"
#include "world-cfg/world_cfg.h"
#include <Windows.h>
#include <cstdio>
#include <cstring>
#include <string>

cfg_aim g_cfg_sa{ 0, 2, 0, 0, 0, 150, 1, 0xffffffffu, 7, 0, 0, 15, 0, 200000, 0, 100, 0, 200, 500, 1, 1, 0, 0, 0, 0, 1000, 0, 0xffffffffu, 1 };
cfg_aim g_cfg_ab{ 0, 0, 0, 0, 0, 150, 1, 0xffffffffu, 7, 0, 0, 15, 0, 200000, 0, 100, 0, 200, 500, 1, 1, 0, 0, 0, 0, 1000, 0, 0xffffffffu, 1 };
cfg_tb g_cfg_tb{ 0, 0, 0, 7, 1u, 15, 120, 85, 300, 100, 1, 1, 1, 1, 0 };
cfg_esp g_cfg_esp{ 0, 0, 1, 0, 1, 0, 1, 0, 0, 3, 0, 1, 0xffffffffu, 0x59ffffffu, 0xffffffffu, 0xffffffffu, 0xffffffffu, 0xffffffffu, 0xffffffffu, 0xffffffffu, { 1, 1, 1 }, { 0xffff8c40u, 0xff1e96ffu, 0xffffffffu }, { 0xffff8c40u, 0xff1e96ffu, 0xffffffffu }, { 63, 63, 63 }, 0, 0, 0xff8cff66u, 0, 0, 0xff0000ffu, 0xffffa000u, 1, 0xffffffffu };
cfg_hud g_cfg_hud{ VK_DELETE, 0, 0, -1, -1, 1, 8, 48, 15 };
std::atomic<int> g_cfg_rev{ 0 };

int cfg_io(int op, const char* name, char* buf, int cap)
{
    char exe[MAX_PATH];
    GetModuleFileNameA(nullptr, exe, MAX_PATH);
    std::string dir = exe;
    auto slash = dir.find_last_of("\\/");
    dir = (slash == std::string::npos ? std::string() : dir.substr(0, slash + 1)) + "configs\\";
    CreateDirectoryA(dir.c_str(), nullptr);
    auto clean = [](const char* in, char* out, int n) {
        int w = 0;
        if (!in)
            return 0;
        for (int i = 0; in[i] && w < n - 1; i++) {
            char c = in[i];
            if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == ' ' || c == '_' || c == '-')
                out[w++] = c;
        }
        while (w > 0 && out[w - 1] == ' ')
            w--;
        out[w] = 0;
        return w;
    };
    auto path_of = [&](const char* nm, char* out) {
        char safe[40];
        if (!clean(nm, safe, 40))
            return 0;
        std::snprintf(out, MAX_PATH, "%s%s.cfg", dir.c_str(), safe);
        return 1;
    };
    if (op == 0) {
        if (buf && cap > 0)
            buf[0] = 0;
        int n = 0;
        std::string pat = dir + "*.cfg";
        WIN32_FIND_DATAA fd;
        HANDLE h = FindFirstFileA(pat.c_str(), &fd);
        if (h == INVALID_HANDLE_VALUE)
            return 0;
        do {
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
                continue;
            char item[40];
            int m = 0;
            for (int i = 0; fd.cFileName[i] && m < 39; i++) {
                if (fd.cFileName[i] == '.' && std::strcmp(fd.cFileName + i, ".cfg") == 0)
                    break;
                item[m++] = fd.cFileName[i];
            }
            item[m] = 0;
            if (!m)
                continue;
            if (buf && cap > 0) {
                int used = (int)std::strlen(buf);
                if (used + m + 2 < cap) {
                    if (used)
                        buf[used++] = '\n';
                    std::memcpy(buf + used, item, m + 1);
                }
            }
            n++;
        } while (FindNextFileA(h, &fd));
        FindClose(h);
        return n;
    }
    char path[MAX_PATH];
    if (!path_of(name, path))
        return 0;
    if (op == 3)
        return DeleteFileA(path) ? 1 : 0;
    auto put = [](std::string& o, const char* k, long long v) {
        char line[96];
        std::snprintf(line, sizeof line, "%s=%lld\n", k, v);
        o += line;
    };
    auto put_el = [&](std::string& o, const char* base, const wc_el& e) {
        char k[64];
        std::snprintf(k, sizeof k, "%s.on", base);
        put(o, k, e.on);
        std::snprintf(k, sizeof k, "%s.col", base);
        put(o, k, e.col);
        std::snprintf(k, sizeof k, "%s.mode", base);
        put(o, k, e.mode);
    };
    if (op == 1) {
        std::string o;
        auto aim = [&](const char* p, const cfg_aim& c) {
            char k[48];
            std::snprintf(k, sizeof k, "%s.on", p); put(o, k, c.on);
            std::snprintf(k, sizeof k, "%s.key", p); put(o, k, c.key);
            std::snprintf(k, sizeof k, "%s.recoil", p); put(o, k, c.recoil);
            std::snprintf(k, sizeof k, "%s.spread", p); put(o, k, c.spread);
            std::snprintf(k, sizeof k, "%s.fov", p); put(o, k, c.fov_on);
            std::snprintf(k, sizeof k, "%s.fov_r", p); put(o, k, c.fov_r);
            std::snprintf(k, sizeof k, "%s.fov_style", p); put(o, k, c.fov_style);
            std::snprintf(k, sizeof k, "%s.fov_col", p); put(o, k, c.fov_col);
            std::snprintf(k, sizeof k, "%s.who", p); put(o, k, c.who);
            std::snprintf(k, sizeof k, "%s.bone", p); put(o, k, c.bone);
            std::snprintf(k, sizeof k, "%s.bone_mode", p); put(o, k, c.bone_mode);
            std::snprintf(k, sizeof k, "%s.pool", p); put(o, k, c.pool);
            std::snprintf(k, sizeof k, "%s.rand", p); put(o, k, c.rand_bone);
            std::snprintf(k, sizeof k, "%s.rand_us", p); put(o, k, c.rand_us);
            std::snprintf(k, sizeof k, "%s.hit", p); put(o, k, c.hit_on);
            std::snprintf(k, sizeof k, "%s.hit_pct", p); put(o, k, c.hit_pct);
            std::snprintf(k, sizeof k, "%s.method", p); put(o, k, c.method);
            std::snprintf(k, sizeof k, "%s.smooth", p); put(o, k, c.smooth);
            std::snprintf(k, sizeof k, "%s.speed", p); put(o, k, c.speed);
            std::snprintf(k, sizeof k, "%s.pred_x", p); put(o, k, c.pred_x);
            std::snprintf(k, sizeof k, "%s.pred_y", p); put(o, k, c.pred_y);
            std::snprintf(k, sizeof k, "%s.pred", p); put(o, k, c.pred);
            std::snprintf(k, sizeof k, "%s.sticky", p); put(o, k, c.sticky);
            std::snprintf(k, sizeof k, "%s.skip_ko", p); put(o, k, c.skip_ko);
            std::snprintf(k, sizeof k, "%s.closest", p); put(o, k, c.closest);
            std::snprintf(k, sizeof k, "%s.dist", p); put(o, k, c.dist);
            std::snprintf(k, sizeof k, "%s.tracer", p); put(o, k, c.tracer);
            std::snprintf(k, sizeof k, "%s.tr_col", p); put(o, k, c.tracer_col);
            std::snprintf(k, sizeof k, "%s.skip_team", p); put(o, k, c.skip_team);
        };
        aim("sa", g_cfg_sa);
        aim("ab", g_cfg_ab);
        put(o, "tb.on", g_cfg_tb.on);
        put(o, "tb.mode", g_cfg_tb.mode);
        put(o, "tb.key", g_cfg_tb.key);
        put(o, "tb.who", g_cfg_tb.who);
        put(o, "tb.bones", g_cfg_tb.bones);
        put(o, "tb.delay_ms", g_cfg_tb.delay_ms);
        put(o, "tb.cd_ms", g_cfg_tb.cd_ms);
        put(o, "tb.scale", g_cfg_tb.scale);
        put(o, "tb.dist", g_cfg_tb.dist);
        put(o, "tb.hit_pct", g_cfg_tb.hit_pct);
        put(o, "tb.skip_team", g_cfg_tb.skip_team);
        put(o, "tb.skip_friends", g_cfg_tb.skip_friends);
        put(o, "tb.skip_ko", g_cfg_tb.skip_ko);
        put(o, "tb.skip_veh", g_cfg_tb.skip_veh);
        put(o, "tb.req_ads", g_cfg_tb.req_ads);
        g_cfg_hud.menu_key = g_menu_key;
        g_cfg_hud.theme = style_i;
        g_cfg_hud.radar = g_scr_radar.load();
        g_cfg_hud.radar_x = (int)g_radar_x;
        g_cfg_hud.radar_y = (int)g_radar_y;
        g_cfg_hud.kb = g_kb_on;
        g_cfg_hud.kb_x = (int)g_kb_x;
        g_cfg_hud.kb_y = (int)g_kb_y;
        g_cfg_hud.kb_show = g_kb_show;
        put(o, "ui.menu_key", g_cfg_hud.menu_key);
        put(o, "ui.theme", g_cfg_hud.theme);
        put(o, "ui.radar", g_cfg_hud.radar);
        put(o, "ui.radar_x", g_cfg_hud.radar_x);
        put(o, "ui.radar_y", g_cfg_hud.radar_y);
        put(o, "ui.kb", g_cfg_hud.kb);
        put(o, "ui.kb_x", g_cfg_hud.kb_x);
        put(o, "ui.kb_y", g_cfg_hud.kb_y);
        put(o, "ui.kb_show", g_cfg_hud.kb_show);
        put(o, "esp.box", g_cfg_esp.box);
        put(o, "esp.fill", g_cfg_esp.fill);
        put(o, "esp.skel", g_cfg_esp.skel);
        put(o, "esp.head", g_cfg_esp.head);
        put(o, "esp.name", g_cfg_esp.name);
        put(o, "esp.cat", g_cfg_esp.cat);
        put(o, "esp.item", g_cfg_esp.item);
        put(o, "esp.dbg", g_cfg_esp.sources);
        put(o, "esp.box_type", g_cfg_esp.box_type);
        put(o, "esp.item_mode", g_cfg_esp.item_mode);
        put(o, "esp.skip", g_cfg_esp.skip_fac);
        put(o, "esp.flags", g_cfg_esp.flags);
        put(o, "esp.box_col", g_cfg_esp.box_col);
        put(o, "esp.fill_col", g_cfg_esp.fill_col);
        put(o, "esp.skel_col", g_cfg_esp.skel_col);
        put(o, "esp.head_col", g_cfg_esp.head_col);
        put(o, "esp.name_col", g_cfg_esp.name_col);
        put(o, "esp.item_col", g_cfg_esp.item_col);
        put(o, "esp.flag_col", g_cfg_esp.flag_col);
        put(o, "esp.flag_mask", g_cfg_esp.flag_mask);
        put(o, "esp.friend", g_cfg_esp.friend_on);
        put(o, "esp.friend_mode", g_cfg_esp.friend_mode);
        put(o, "esp.friend_col", g_cfg_esp.friend_col);
        put(o, "esp.chams", g_cfg_esp.chams);
        put(o, "esp.cham_wall", g_cfg_esp.cham_wall);
        put(o, "esp.cham_col", g_cfg_esp.cham_col);
        put(o, "esp.cham_wall_col", g_cfg_esp.cham_wall_col);
        put(o, "esp.dist", g_cfg_esp.dist);
        put(o, "esp.dist_col", g_cfg_esp.dist_col);
        for (int i = 0; i < 3; i++) {
            char k[48];
            std::snprintf(k, sizeof k, "esp.fac.on.%d", i); put(o, k, g_cfg_esp.fac_on[i]);
            std::snprintf(k, sizeof k, "esp.fac.box.%d", i); put(o, k, g_cfg_esp.fac_box[i]);
            std::snprintf(k, sizeof k, "esp.fac.name.%d", i); put(o, k, g_cfg_esp.fac_name[i]);
            std::snprintf(k, sizeof k, "esp.fac.el.%d", i); put(o, k, g_cfg_esp.fac_el[i]);
        }
        world_cfg& w = g_wcfg_ui;
        put(o, "w.ver", w.ver);
        put(o, "w.dist", w.dist);
        put(o, "w.labels", w.labels);
        put(o, "w.lines", w.lines);
        put(o, "w.font", w.font);
        put(o, "w.size", w.size);
        put(o, "w.outline", w.outline);
        put(o, "w.plate", w.plate);
        put(o, "w.plate_col", w.plate_col);
        put(o, "w.align", w.align);
        put(o, "w.spacing", w.spacing);
        put(o, "w.yoff", w.yoff);
        put(o, "w.alpha", w.alpha);
        put(o, "w.fade", w.fade);
        put(o, "w.fade_a", w.fade_a);
        put(o, "w.fade_b", w.fade_b);
        put(o, "w.declutter", w.declutter);
        put(o, "w.sort", w.sort);
        put(o, "w.tail", w.tail);
        put(o, "w.compact", w.compact);
        put(o, "w.fmt", w.fmt);
        put(o, "w.tier_a", w.tier_a);
        put(o, "w.tier_b", w.tier_b);
        for (int i = 0; i < wc_cat_n; i++) {
            char k[48];
            std::snprintf(k, sizeof k, "w.cat.on.%d", i); put(o, k, w.cat_on[i]);
            std::snprintf(k, sizeof k, "w.cat.dist.%d", i); put(o, k, w.cat_dist[i]);
            std::snprintf(k, sizeof k, "w.cat.col.%d", i); put(o, k, w.cat_col[i]);
            std::snprintf(k, sizeof k, "w.cat.show.%d", i); put(o, k, w.cat_show[i]);
        }
        const char* eln[] = { "title", "name", "count", "price", "total", "owner", "ammo", "dist" };
        for (int g = 0; g < wg_n; g++) {
            wc_group& gr = w.g[g];
            wc_el* el[] = { &gr.title, &gr.name, &gr.count, &gr.price, &gr.total, &gr.owner, &gr.ammo, &gr.dist };
            for (int e = 0; e < 8; e++) {
                char base[48];
                std::snprintf(base, sizeof base, "w.g.%d.%s", g, eln[e]);
                put_el(o, base, *el[e]);
            }
            char k[48];
            std::snprintf(k, sizeof k, "w.g.%d.dot", g); put(o, k, gr.dot);
            std::snprintf(k, sizeof k, "w.g.%d.tags", g); put(o, k, gr.tags);
            std::snprintf(k, sizeof k, "w.g.%d.min_rare", g); put(o, k, gr.min_rare);
            std::snprintf(k, sizeof k, "w.g.%d.min_price", g); put(o, k, gr.min_price);
            std::snprintf(k, sizeof k, "w.g.%d.min_total", g); put(o, k, gr.min_total);
            std::snprintf(k, sizeof k, "w.g.%d.contents", g); put(o, k, gr.contents);
            std::snprintf(k, sizeof k, "w.g.%d.hide_empty", g); put(o, k, gr.hide_empty);
            std::snprintf(k, sizeof k, "w.g.%d.hide_taken", g); put(o, k, gr.hide_taken);
            std::snprintf(k, sizeof k, "w.g.%d.types", g); put(o, k, gr.types);
            std::snprintf(k, sizeof k, "w.g.%d.who", g); put(o, k, gr.who);
            std::snprintf(k, sizeof k, "w.g.%d.states", g); put(o, k, gr.states);
            std::snprintf(k, sizeof k, "w.g.%d.own", g); put(o, k, gr.own);
        }
        for (int i = 0; i < 7; i++) { char k[32]; std::snprintf(k, sizeof k, "w.rare.%d", i); put(o, k, w.rare_col[i]); }
        for (int i = 0; i < 3; i++) { char k[32]; std::snprintf(k, sizeof k, "w.role.%d", i); put(o, k, w.role_col[i]); }
        for (int i = 0; i < 8; i++) { char k[32]; std::snprintf(k, sizeof k, "w.tag.%d", i); put(o, k, w.tag_col[i]); }
        for (int i = 0; i < 3; i++) { char k[32]; std::snprintf(k, sizeof k, "w.tier.%d", i); put(o, k, w.tier_col[i]); }
        FILE* f = nullptr;
        if (fopen_s(&f, path, "wb") || !f)
            return 0;
        std::fwrite(o.data(), 1, o.size(), f);
        std::fclose(f);
        return 1;
    }
    FILE* f = nullptr;
    if (fopen_s(&f, path, "rb") || !f)
        return 0;
    std::string body;
    char tmp[256];
    while (std::fgets(tmp, sizeof tmp, f))
        body += tmp;
    std::fclose(f);
    auto set_aim = [](cfg_aim& c, const char* key, long long v) {
        const char* s = std::strchr(key, '.');
        if (!s)
            return;
        s++;
        if (!std::strcmp(s, "on")) c.on = (int)v;
        else if (!std::strcmp(s, "key")) c.key = (int)v;
        else if (!std::strcmp(s, "recoil")) c.recoil = (int)v;
        else if (!std::strcmp(s, "spread")) c.spread = (int)v;
        else if (!std::strcmp(s, "fov")) c.fov_on = (int)v;
        else if (!std::strcmp(s, "fov_r")) c.fov_r = (int)v;
        else if (!std::strcmp(s, "fov_style")) c.fov_style = (int)v;
        else if (!std::strcmp(s, "fov_col")) c.fov_col = (unsigned)v;
        else if (!std::strcmp(s, "who")) c.who = (int)v;
        else if (!std::strcmp(s, "bone")) c.bone = (int)v;
        else if (!std::strcmp(s, "bone_mode")) c.bone_mode = (int)v;
        else if (!std::strcmp(s, "pool")) c.pool = (int)v;
        else if (!std::strcmp(s, "rand")) c.rand_bone = (int)v;
        else if (!std::strcmp(s, "rand_us")) c.rand_us = (int)v;
        else if (!std::strcmp(s, "hit")) c.hit_on = (int)v;
        else if (!std::strcmp(s, "hit_pct")) c.hit_pct = (int)v;
        else if (!std::strcmp(s, "method")) c.method = (int)v;
        else if (!std::strcmp(s, "smooth")) c.smooth = (int)v;
        else if (!std::strcmp(s, "speed")) c.speed = (int)v;
        else if (!std::strcmp(s, "pred_x")) c.pred_x = (int)v;
        else if (!std::strcmp(s, "pred_y")) c.pred_y = (int)v;
        else if (!std::strcmp(s, "pred")) c.pred = (int)v;
        else if (!std::strcmp(s, "sticky")) c.sticky = (int)v;
        else if (!std::strcmp(s, "skip_ko")) c.skip_ko = (int)v;
        else if (!std::strcmp(s, "closest")) c.closest = (int)v;
        else if (!std::strcmp(s, "dist")) c.dist = (int)v;
        else if (!std::strcmp(s, "tracer")) c.tracer = (int)v;
        else if (!std::strcmp(s, "tr_col")) c.tracer_col = (unsigned)v;
        else if (!std::strcmp(s, "skip_team")) c.skip_team = (int)v;
    };
    const char* eln[] = { "title", "name", "count", "price", "total", "owner", "ammo", "dist" };
    for (size_t at = 0; at < body.size();) {
        size_t nl = body.find('\n', at);
        if (nl == std::string::npos)
            nl = body.size();
        std::string line = body.substr(at, nl - at);
        at = nl + 1;
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        auto eq = line.find('=');
        if (eq == std::string::npos || eq == 0)
            continue;
        std::string key = line.substr(0, eq);
        long long val = std::strtoll(line.c_str() + eq + 1, nullptr, 10);
        if (key.rfind("sa.", 0) == 0)
            set_aim(g_cfg_sa, key.c_str(), val);
        else if (key.rfind("ab.", 0) == 0)
            set_aim(g_cfg_ab, key.c_str(), val);
        else if (key == "tb.on") g_cfg_tb.on = (int)val;
        else if (key == "tb.mode") g_cfg_tb.mode = (int)val;
        else if (key == "tb.key") g_cfg_tb.key = (int)val;
        else if (key == "tb.who") g_cfg_tb.who = (int)val;
        else if (key == "tb.bones") g_cfg_tb.bones = (unsigned)val;
        else if (key == "tb.delay_ms") g_cfg_tb.delay_ms = (int)val;
        else if (key == "tb.cd_ms") g_cfg_tb.cd_ms = (int)val;
        else if (key == "tb.scale") g_cfg_tb.scale = (int)val;
        else if (key == "tb.dist") g_cfg_tb.dist = (int)val;
        else if (key == "tb.hit_pct") g_cfg_tb.hit_pct = (int)val;
        else if (key == "tb.skip_team") g_cfg_tb.skip_team = (int)val;
        else if (key == "tb.skip_friends") g_cfg_tb.skip_friends = (int)val;
        else if (key == "tb.skip_ko") g_cfg_tb.skip_ko = (int)val;
        else if (key == "tb.skip_veh") g_cfg_tb.skip_veh = (int)val;
        else if (key == "tb.req_ads") g_cfg_tb.req_ads = (int)val;
        else if (key == "esp.box") g_cfg_esp.box = (int)val;
        else if (key == "ui.menu_key") g_cfg_hud.menu_key = (int)val;
        else if (key == "ui.theme") g_cfg_hud.theme = (int)val;
        else if (key == "ui.radar") g_cfg_hud.radar = (int)val;
        else if (key == "ui.radar_x") g_cfg_hud.radar_x = (int)val;
        else if (key == "ui.radar_y") g_cfg_hud.radar_y = (int)val;
        else if (key == "ui.kb") g_cfg_hud.kb = (int)val;
        else if (key == "ui.kb_x") g_cfg_hud.kb_x = (int)val;
        else if (key == "ui.kb_y") g_cfg_hud.kb_y = (int)val;
        else if (key == "ui.kb_show") g_cfg_hud.kb_show = (int)val;
        else if (key == "esp.fill") g_cfg_esp.fill = (int)val;
        else if (key == "esp.skel") g_cfg_esp.skel = (int)val;
        else if (key == "esp.head") g_cfg_esp.head = (int)val;
        else if (key == "esp.name") g_cfg_esp.name = (int)val;
        else if (key == "esp.cat") g_cfg_esp.cat = (int)val;
        else if (key == "esp.item") g_cfg_esp.item = (int)val;
        else if (key == "esp.dbg") g_cfg_esp.sources = (int)val;
        else if (key == "esp.box_type") g_cfg_esp.box_type = (int)val;
        else if (key == "esp.item_mode") g_cfg_esp.item_mode = (int)val;
        else if (key == "esp.skip") g_cfg_esp.skip_fac = (int)val;
        else if (key == "esp.flags") g_cfg_esp.flags = (int)val;
        else if (key == "esp.box_col") g_cfg_esp.box_col = (unsigned)val;
        else if (key == "esp.fill_col") g_cfg_esp.fill_col = (unsigned)val;
        else if (key == "esp.skel_col") g_cfg_esp.skel_col = (unsigned)val;
        else if (key == "esp.head_col") g_cfg_esp.head_col = (unsigned)val;
        else if (key == "esp.name_col") g_cfg_esp.name_col = (unsigned)val;
        else if (key == "esp.item_col") g_cfg_esp.item_col = (unsigned)val;
        else if (key == "esp.flag_col") g_cfg_esp.flag_col = (unsigned)val;
        else if (key == "esp.flag_mask") g_cfg_esp.flag_mask = (unsigned)val;
        else if (key == "esp.friend") g_cfg_esp.friend_on = (int)val;
        else if (key == "esp.friend_mode") g_cfg_esp.friend_mode = (int)val;
        else if (key == "esp.friend_col") g_cfg_esp.friend_col = (unsigned)val;
        else if (key == "esp.chams") g_cfg_esp.chams = (int)val;
        else if (key == "esp.cham_wall") g_cfg_esp.cham_wall = (int)val;
        else if (key == "esp.cham_col") g_cfg_esp.cham_col = (unsigned)val;
        else if (key == "esp.cham_wall_col") g_cfg_esp.cham_wall_col = (unsigned)val;
        else if (key == "esp.dist") g_cfg_esp.dist = (int)val;
        else if (key == "esp.dist_col") g_cfg_esp.dist_col = (unsigned)val;
        else {
            int a = 0, b = 0;
            char word[32];
            world_cfg& w = g_wcfg_ui;
            if (std::sscanf(key.c_str(), "esp.fac.on.%d", &a) == 1 && a >= 0 && a < 3) g_cfg_esp.fac_on[a] = (int)val;
            else if (std::sscanf(key.c_str(), "esp.fac.box.%d", &a) == 1 && a >= 0 && a < 3) g_cfg_esp.fac_box[a] = (unsigned)val;
            else if (std::sscanf(key.c_str(), "esp.fac.name.%d", &a) == 1 && a >= 0 && a < 3) g_cfg_esp.fac_name[a] = (unsigned)val;
            else if (std::sscanf(key.c_str(), "esp.fac.el.%d", &a) == 1 && a >= 0 && a < 3) g_cfg_esp.fac_el[a] = (unsigned)val;
            else if (key == "w.ver") w.ver = (unsigned)val;
            else if (key == "w.dist") w.dist = (int)val;
            else if (key == "w.labels") w.labels = (int)val;
            else if (key == "w.lines") w.lines = (int)val;
            else if (key == "w.font") w.font = (int)val;
            else if (key == "w.size") w.size = (int)val;
            else if (key == "w.outline") w.outline = (int)val;
            else if (key == "w.plate") w.plate = (int)val;
            else if (key == "w.plate_col") w.plate_col = (unsigned)val;
            else if (key == "w.align") w.align = (int)val;
            else if (key == "w.spacing") w.spacing = (int)val;
            else if (key == "w.yoff") w.yoff = (int)val;
            else if (key == "w.alpha") w.alpha = (int)val;
            else if (key == "w.fade") w.fade = (int)val;
            else if (key == "w.fade_a") w.fade_a = (int)val;
            else if (key == "w.fade_b") w.fade_b = (int)val;
            else if (key == "w.declutter") w.declutter = (int)val;
            else if (key == "w.sort") w.sort = (int)val;
            else if (key == "w.tail") w.tail = (int)val;
            else if (key == "w.compact") w.compact = (int)val;
            else if (key == "w.fmt") w.fmt = (int)val;
            else if (key == "w.tier_a") w.tier_a = (int)val;
            else if (key == "w.tier_b") w.tier_b = (int)val;
            else if (std::sscanf(key.c_str(), "w.cat.on.%d", &a) == 1 && a >= 0 && a < wc_cat_n) w.cat_on[a] = (int)val;
            else if (std::sscanf(key.c_str(), "w.cat.dist.%d", &a) == 1 && a >= 0 && a < wc_cat_n) w.cat_dist[a] = (int)val;
            else if (std::sscanf(key.c_str(), "w.cat.col.%d", &a) == 1 && a >= 0 && a < wc_cat_n) w.cat_col[a] = (unsigned)val;
            else if (std::sscanf(key.c_str(), "w.cat.show.%d", &a) == 1 && a >= 0 && a < wc_cat_n) w.cat_show[a] = (unsigned)val;
            else if (std::sscanf(key.c_str(), "w.rare.%d", &a) == 1 && a >= 0 && a < 7) w.rare_col[a] = (unsigned)val;
            else if (std::sscanf(key.c_str(), "w.role.%d", &a) == 1 && a >= 0 && a < 3) w.role_col[a] = (unsigned)val;
            else if (std::sscanf(key.c_str(), "w.tag.%d", &a) == 1 && a >= 0 && a < 8) w.tag_col[a] = (unsigned)val;
            else if (std::sscanf(key.c_str(), "w.tier.%d", &a) == 1 && a >= 0 && a < 3) w.tier_col[a] = (unsigned)val;
            else if (std::sscanf(key.c_str(), "w.g.%d.%31[^.].%31s", &a, word, word) == 3 && a >= 0 && a < wg_n) {
                char el[32], field[32];
                if (std::sscanf(key.c_str(), "w.g.%d.%31[^.].%31s", &a, el, field) == 3) {
                    wc_group& gr = w.g[a];
                    wc_el* slot = nullptr;
                    if (!std::strcmp(el, "title")) slot = &gr.title;
                    else if (!std::strcmp(el, "name")) slot = &gr.name;
                    else if (!std::strcmp(el, "count")) slot = &gr.count;
                    else if (!std::strcmp(el, "price")) slot = &gr.price;
                    else if (!std::strcmp(el, "total")) slot = &gr.total;
                    else if (!std::strcmp(el, "owner")) slot = &gr.owner;
                    else if (!std::strcmp(el, "ammo")) slot = &gr.ammo;
                    else if (!std::strcmp(el, "dist")) slot = &gr.dist;
                    if (slot) {
                        if (!std::strcmp(field, "on")) slot->on = (int)val;
                        else if (!std::strcmp(field, "col")) slot->col = (unsigned)val;
                        else if (!std::strcmp(field, "mode")) slot->mode = (int)val;
                    }
                }
            } else if (std::sscanf(key.c_str(), "w.g.%d.%31s", &a, word) == 2 && a >= 0 && a < wg_n) {
                wc_group& gr = w.g[a];
                if (!std::strcmp(word, "dot")) gr.dot = (int)val;
                else if (!std::strcmp(word, "tags")) gr.tags = (int)val;
                else if (!std::strcmp(word, "min_rare")) gr.min_rare = (int)val;
                else if (!std::strcmp(word, "min_price")) gr.min_price = (int)val;
                else if (!std::strcmp(word, "min_total")) gr.min_total = (int)val;
                else if (!std::strcmp(word, "contents")) gr.contents = (int)val;
                else if (!std::strcmp(word, "hide_empty")) gr.hide_empty = (int)val;
                else if (!std::strcmp(word, "hide_taken")) gr.hide_taken = (int)val;
                else if (!std::strcmp(word, "types")) gr.types = (unsigned)val;
                else if (!std::strcmp(word, "who")) gr.who = (unsigned)val;
                else if (!std::strcmp(word, "states")) gr.states = (unsigned)val;
                else if (!std::strcmp(word, "own")) gr.own = (unsigned)val;
            }
            (void)b;
            (void)eln;
        }
    }
    cfg_aim* use = g_cfg_ab.on ? &g_cfg_ab : &g_cfg_sa;
    g_aim_on.store((g_cfg_sa.on || g_cfg_ab.on) ? 1 : 0);
    g_aim_key.store(use->key);
    g_aim_type.store(g_cfg_ab.on ? 0 : 1);
    g_aim_on_sa.store(g_cfg_sa.on ? 1 : 0);
    g_aim_on_ab.store(g_cfg_ab.on ? 1 : 0);
    g_aim_key_sa.store(g_cfg_sa.key);
    g_aim_key_ab.store(g_cfg_ab.key);
    g_aim_dist.store(use->dist);
    g_aim_tracer.store(use->tracer ? 1 : 0);
    g_aim_tracer_col.store(use->tracer_col);
    g_aim_skip_team.store(use->skip_team ? 1 : 0);
    g_aim_pred_x.store(use->pred);
    g_aim_fov.store(use->fov_on);
    g_aim_fov_r.store(use->fov_r);
    g_aim_fov_style.store(use->fov_style);
    g_aim_fov_col.store(use->fov_col);
    g_aim_mask.store(use->who);
    g_aim_bone.store(use->bone);
    g_aim_bone_mode.store(use->bone_mode);
    g_aim_bone_mask.store((unsigned)use->pool);
    g_aim_rand_bone.store(use->rand_bone);
    g_aim_rand_us.store(use->rand_us);
    g_aim_hit_on.store(use->hit_on);
    g_aim_sticky.store(use->sticky);
    g_menu_key = g_cfg_hud.menu_key ? g_cfg_hud.menu_key : VK_DELETE;
    style_i = g_cfg_hud.theme;
    if (style_i < 0 || style_i > 8)
        style_i = 0;
    ui_set(style_i);
    g_scr_radar.store(g_cfg_hud.radar);
    g_radar_x = (float)g_cfg_hud.radar_x;
    g_radar_y = (float)g_cfg_hud.radar_y;
    g_kb_on = g_cfg_hud.kb;
    g_kb_x = (float)g_cfg_hud.kb_x;
    g_kb_y = (float)g_cfg_hud.kb_y;
    g_kb_show = g_cfg_hud.kb_show;
    g_aim_closest.store(g_cfg_sa.closest);
    g_aim_skip_ko.store(g_cfg_sa.skip_ko);
    g_aim_skip_ko_ab.store(g_cfg_ab.skip_ko);
    g_aim_hit_pct.store(use->hit_pct);
    g_aim_spread.store(use->spread);
    g_nr_on.store(use->recoil);
    g_tb_on.store(g_cfg_tb.on ? 1 : 0);
    g_tb_mode.store(g_cfg_tb.mode);
    g_tb_key.store(g_cfg_tb.key);
    g_tb_who.store(g_cfg_tb.who);
    g_tb_bones.store(g_cfg_tb.bones);
    g_tb_delay_ms.store(g_cfg_tb.delay_ms);
    g_tb_cd_ms.store(g_cfg_tb.cd_ms);
    g_tb_scale.store(g_cfg_tb.scale);
    g_tb_dist.store(g_cfg_tb.dist);
    g_tb_hit_pct.store(g_cfg_tb.hit_pct);
    g_tb_skip_team.store(g_cfg_tb.skip_team);
    g_tb_skip_friends.store(g_cfg_tb.skip_friends);
    g_tb_skip_ko.store(g_cfg_tb.skip_ko);
    g_tb_skip_veh.store(g_cfg_tb.skip_veh);
    g_tb_req_ads.store(g_cfg_tb.req_ads);
    g_esp_box.store(g_cfg_esp.box);
    g_esp_box_type.store(g_cfg_esp.box_type);
    g_esp_fill.store(g_cfg_esp.fill);
    g_esp_skel.store(g_cfg_esp.skel);
    g_esp_name.store(g_cfg_esp.name);
    g_esp_cat.store(g_cfg_esp.cat);
    g_esp_head.store(g_cfg_esp.head);
    g_esp_dbg.store(g_cfg_esp.sources);
    g_esp_item.store(g_cfg_esp.item);
    g_esp_item_mode.store(g_cfg_esp.item_mode);
    g_esp_box_col.store(g_cfg_esp.box_col);
    g_esp_fill_col.store(g_cfg_esp.fill_col);
    g_esp_skel_col.store(g_cfg_esp.skel_col);
    g_esp_head_col.store(g_cfg_esp.head_col);
    g_esp_name_col.store(g_cfg_esp.name_col);
    g_esp_item_col.store(g_cfg_esp.item_col);
    g_esp_skip_fac.store(g_cfg_esp.skip_fac);
    g_esp_friend.store(g_cfg_esp.friend_on);
    g_esp_friend_mode.store(g_cfg_esp.friend_mode);
    if (g_cfg_esp.friend_col)
        g_esp_friend_col.store(g_cfg_esp.friend_col);
    g_esp_flag_mask.store(g_cfg_esp.flags ? g_cfg_esp.flag_mask : 0);
    g_esp_flag_col.store(g_cfg_esp.flag_col);
    g_cham_on.store(g_cfg_esp.chams ? 1 : 0);
    g_cham_wall.store(g_cfg_esp.cham_wall ? 1 : 0);
    if (g_cfg_esp.cham_col)
        g_cham_col.store(g_cfg_esp.cham_col);
    if (g_cfg_esp.cham_wall_col)
        g_cham_wall_col.store(g_cfg_esp.cham_wall_col);
    g_esp_dist.store(g_cfg_esp.dist ? 1 : 0);
    if (g_cfg_esp.dist_col)
        g_esp_dist_col.store(g_cfg_esp.dist_col);
    for (int i = 0; i < 3; i++) {
        g_esp_fac_on[i].store(g_cfg_esp.fac_on[i]);
        g_esp_fac_box[i].store(g_cfg_esp.fac_box[i]);
        g_esp_fac_name[i].store(g_cfg_esp.fac_name[i]);
        g_esp_fac_el[i].store(g_cfg_esp.fac_el[i]);
    }
    g_cfg_rev.fetch_add(1);
    return 1;
}
