#include "world_probe.h"
#include "diag-hitch/diag_hitch.h"
#include <cmath>
#include <cstdio>

void world_probe(world_tab& t, const world_ctx& x)
{
    static const char* kn[wk_n] = {
        "container", "loot", "event", "cash", "safe", "cargo", "grenade", "vehicle",
        "bag", "vloot", "furniture", "bldloot", "storage", "shelf", "laundry", "bcargo"
    };
    int cnt[wk_n] = {};
    int st[wk_n][3] = {};
    for (const went& e : t.e) {
        cnt[e.kind]++;
        st[e.kind][e.stage < 0 ? 0 : e.stage > 2 ? 2 : e.stage]++;
    }
    std::printf("[world] entities %d near %d epoch tick %d\n", (int)t.e.size(), (int)t.nearby.size(), t.tick);
    for (int k = 0; k < wk_n; k++) {
        if (!cnt[k])
            continue;
        std::printf("[world]   %-9s total %5d new %4d located %4d resolved %4d\n", kn[k], cnt[k], st[k][0], st[k][1], st[k][2]);
    }
    static const char* bn[4] = { "<25m", "<60m", "<120m", ">=120m" };
    int tot[wk_n][4] = {};
    int att[wk_n][4] = {};
    int full[wk_n][4] = {};
    for (int ni : t.nearby) {
        const went& e = t.e[ni];
        if (e.stage < 2)
            continue;
        float dx = e.p[0] - x.cam.cam[0];
        float dy = e.p[1] - x.cam.cam[1];
        float dz = e.p[2] - x.cam.cam[2];
        float d = std::sqrt(dx * dx + dy * dy + dz * dz);
        int b = d < 25.f ? 0 : d < 60.f ? 1 : d < 120.f ? 2 : 3;
        tot[e.kind][b]++;
        if (e.nic > 0) {
            att[e.kind][b]++;
            if (e.si >= 0 && t.sums[e.si].count > 0)
                full[e.kind][b]++;
        }
    }
    for (int k = 0; k < wk_n; k++) {
        bool any = false;
        for (int b = 0; b < 4; b++)
            any = any || tot[k][b];
        if (!any || k == wk_loot || k == wk_event || k == wk_cash || k == wk_safe || k == wk_cargo || k == wk_grenade || k == wk_laundry || k == wk_bcargo)
            continue;
        std::printf("[world]   %-9s inventory by range (attached/non-empty/near):", kn[k]);
        for (int b = 0; b < 4; b++)
            std::printf("  %s %d/%d/%d", bn[b], att[k][b], full[k][b], tot[k][b]);
        std::printf("\n");
    }
    int shown = 0;
    for (int ni : t.nearby) {
        const went& e = t.e[ni];
        if (e.si < 0 || e.nic == 0 || shown >= 8)
            continue;
        const wsum& s = t.sums[e.si];
        std::printf("[world]   sample %-9s '%s' owner '%s' items %d total %d:", kn[e.kind], e.title, e.owner, s.count, s.total);
        for (int i = 0; i < s.n && i < 3; i++)
            std::printf("  %s x%d $%d", s.it[i].name, s.it[i].count, s.it[i].unit);
        std::printf("\n");
        shown++;
    }
    std::printf("[world] pass %d us\n", g_diag[dg_world].load());
}
