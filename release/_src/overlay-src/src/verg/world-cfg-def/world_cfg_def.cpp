#include "world_cfg_def.h"
#include <cstring>

world_cfg g_wcfg_ui{};

void world_cfg_def(world_cfg& c)
{
    auto rgb = [](int r, int g, int b) {
        return (unsigned)r | ((unsigned)g << 8) | ((unsigned)b << 16) | 0xff000000u;
    };
    std::memset(&c, 0, sizeof c);
    for (int i = 0; i < wc_cat_n; i++) {
        c.cat_on[i] = 0;
        c.cat_show[i] = (1u << ws_n) - 1;
    }
    /* Owner world ESP defaults: vehicles, bags, loot and bushes/cargos visible immediately. */
    c.cat_on[wc_vehicle] = 1;
    c.cat_on[wc_bag] = 1;
    c.cat_on[wc_vloot] = 1;
    c.cat_on[wc_loot] = 1;
    c.cat_on[wc_cargo] = 1;
    c.cat_on[wc_bcargo] = 1;
    unsigned row_col[9] = {
        rgb(255, 255, 255), rgb(110, 235, 130), rgb(140, 200, 255), rgb(255, 190, 110),
        rgb(200, 160, 255), rgb(255, 230, 130), rgb(180, 180, 180), rgb(120, 220, 160), rgb(255, 120, 120)
    };
    int row_cat[9][3] = {
        { wc_loot, wc_cash, -1 }, { wc_cargo, wc_bcargo, -1 }, { wc_bag, wc_vloot, -1 },
        { wc_container, wc_safe, -1 }, { wc_furn, -1, -1 }, { wc_shelf, -1, -1 },
        { wc_storage, -1, -1 }, { wc_vehicle, -1, -1 }, { wc_event, wc_grenade, -1 }
    };
    for (int r = 0; r < 9; r++)
        for (int k = 0; k < 3; k++)
            if (row_cat[r][k] >= 0)
                c.cat_col[row_cat[r][k]] = row_col[r];
    c.cat_col[wc_laundry] = row_col[7];
    for (int i = 0; i < wg_n; i++) {
        wc_group& g = c.g[i];
        wc_el* el[8] = { &g.title, &g.name, &g.count, &g.price, &g.total, &g.owner, &g.ammo, &g.dist };
        for (wc_el* e : el) {
            e->on = 1;
            e->col = rgb(255, 255, 255);
            e->mode = 0;
        }
        g.dist.on = 0;
        g.owner.mode = 2;
        g.dot = 1;
        g.tags = 1;
        g.contents = 1;
        g.hide_taken = 1;
        g.types = (1u << wtg_n) - 1;
        g.who = 7;
        g.states = 31;
        g.own = 7;
    }
    c.dist = 200;
    c.labels = 100;
    c.lines = 8;
    c.font = 0;
    c.size = 12;
    c.outline = 2;
    c.plate_col = (unsigned)rgb(0, 0, 0) & 0x00ffffffu | (120u << 24);
    c.spacing = 1;
    c.alpha = 100;
    c.fade_a = 100;
    c.fade_b = 200;
    c.declutter = 0;
    c.tail = 1;
    c.rare_col[0] = rgb(160, 160, 160);
    c.rare_col[1] = rgb(255, 255, 255);
    c.rare_col[2] = rgb(80, 220, 80);
    c.rare_col[3] = rgb(64, 140, 255);
    c.rare_col[4] = rgb(180, 80, 255);
    c.rare_col[5] = rgb(255, 150, 30);
    c.rare_col[6] = rgb(255, 60, 60);
    c.role_col[0] = rgb(64, 140, 255);
    c.role_col[1] = rgb(255, 150, 30);
    c.role_col[2] = rgb(255, 255, 255);
    c.tag_col[0] = rgb(255, 80, 80);
    c.tag_col[1] = rgb(255, 170, 50);
    c.tag_col[2] = rgb(150, 150, 150);
    c.tag_col[3] = rgb(90, 220, 90);
    c.tag_col[4] = rgb(255, 220, 80);
    c.tag_col[5] = rgb(130, 130, 130);
    c.tag_col[6] = rgb(120, 200, 255);
    c.tag_col[7] = rgb(200, 160, 255);
    c.tier_a = 100;
    c.tier_b = 1000;
    c.tier_col[0] = rgb(170, 170, 170);
    c.tier_col[1] = rgb(255, 255, 255);
    c.tier_col[2] = rgb(255, 210, 60);
}
